/*
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * cs35l41.c: Cirrus Logic CS35L41 mono speaker amplifier of the Xiaomi Mi 9 (I2C 0x40 on gpio51/52, reset
 * gpio89 NORTH, fed by Quaternary MI2S SD0, 48 kHz 16-bit). Same entry points as max98927.c.
 * Register sequence and trim layout follow Cirrus' Linux driver (sound/soc/codecs/cs35l41, David Rhodes).
 *
 * The amplifier's own speaker protection DSP is NOT loaded. So the boost converter stays off (the output stage
 * runs from the battery rail, about 4 V) and the level is kept low; do not raise either without the DSP.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "adspd.h"

#define AMP		0x40u
#define RESET_GPIO	89u		/* NORTH, active low */
#define GAIN_DB		13u		/* analogue, Android uses 17 with the protection DSP */
#define DIG_DB_DEFAULT	(-3)
#define LEVEL_FILE	"/var/local/glosnik-db"	/* optional: digital level, -40..0 dB */

#define FATAL_ERRS	(0x80000000u | 0x20000u | 0x100u | 0x80u | 0x40u)	/* amp short, over temp, boost short/uvp/ovp */

static const struct { uint32_t reg; uint8_t shift, size; } trims[] = {
	{ 0x2030, 0, 4 }, { 0x2030, 7, 1 }, { 0x208c, 24, 6 }, { 0x2090, 14, 4 },
	{ 0x2090, 10, 4 }, { 0x300c, 11, 4 }, { 0x394c, 23, 2 }, { 0x3950, 0, 7 },
	{ 0x3950, 8, 7 }, { 0x3950, 16, 8 }, { 0x3950, 24, 8 }, { 0x3954, 0, 7 },
	{ 0x3954, 8, 7 }, { 0x3954, 16, 8 }, { 0x3954, 24, 8 }, { 0x3958, 0, 7 },
	{ 0x3958, 8, 7 }, { 0x3958, 16, 8 }, { 0x3958, 24, 8 }, { 0x395c, 0, 7 },
	{ 0x395c, 8, 7 }, { 0x395c, 16, 8 }, { 0x395c, 24, 8 }, { 0x416c, 0, 8 },
	{ 0x4160, 0, 7 }, { 0x416c, 8, 8 }, { 0x4160, 16, 10 }, { 0x416c, 16, 12 },
	{ 0x416c, 28, 1 }, { 0x4170, 0, 6 }, { 0x4170, 6, 1 }, { 0x4170, 8, 6 },
	{ 0x4170, 14, 1 }, { 0x4170, 16, 9 }, { 0x4360, 0, 5 }, { 0x4360, 6, 9 },
	{ 0x4448, 0, 8 }, { 0x4448, 8, 8 }, { 0x4448, 16, 8 }, { 0x4448, 24, 8 },
	{ 0x444c, 0, 3 }, { 0x6e30, 0, 5 }, { 0x6e30, 8, 5 }, { 0x6e30, 16, 5 },
	{ 0x6e30, 24, 5 }, { 0x6e34, 0, 5 }, { 0x6e34, 8, 5 }, { 0x6e34, 16, 5 },
	{ 0x6e34, 24, 5 }, { 0x6e38, 0, 5 }, { 0x6e38, 8, 5 }, { 0x6e38, 16, 5 },
	{ 0x6e38, 24, 5 }, { 0x6e3c, 0, 5 }, { 0x6e3c, 8, 5 }, { 0x6e3c, 16, 5 },
	{ 0x6e3c, 24, 5 }, { 0x6e40, 0, 5 }, { 0x6e40, 8, 5 }, { 0x6e40, 16, 5 },
	{ 0x6e40, 24, 5 }, { 0x6e44, 0, 5 }, { 0x6e48, 0, 10 }, { 0x6e48, 10, 10 },
	{ 0x6e48, 20, 10 }, { 0x6e4c, 0, 10 }, { 0x6e4c, 10, 10 }, { 0x6e4c, 20, 10 },
	{ 0x6e50, 0, 10 }, { 0x6e50, 10, 10 }, { 0x6e50, 20, 10 }, { 0x6e54, 0, 10 },
	{ 0x6e54, 10, 10 }, { 0x6e54, 20, 10 }, { 0x6e58, 0, 10 }, { 0x6e58, 10, 10 },
	{ 0x6e58, 20, 10 }, { 0x6e5c, 0, 10 }, { 0x6e5c, 10, 10 }, { 0x6e5c, 20, 10 },
	{ 0x6e60, 0, 10 }, { 0x6e60, 10, 10 }, { 0x6e60, 20, 10 }, { 0x6e64, 0, 10 },
	{ 0x7418, 7, 5 }, { 0x741c, 0, 5 }, { 0x741c, 11, 4 }, { 0x741c, 19, 4 },
	{ 0x7434, 17, 1 }, { 0x7434, 18, 7 }, { 0x7068, 0, 9 }, { 0x410c, 7, 1 },
	{ 0x400c, 0, 7 }, { 0x4000, 11, 1 }, { 0x17040, 0, 8 }, { 0x17040, 8, 8 },
	{ 0x17040, 16, 8 }, { 0x17040, 24, 8 }, { 0x17044, 0, 24 },
};

static bool on;
static int level = DIG_DB_DEFAULT;

static uint32_t
rd(uint32_t reg)
{
	uint32_t v = 0;

	for (int i = 0; i < 3; i++) {
		if (spk_i2c_read32(AMP, reg, &v) == 0) {
			return v;
		}
	}
	adsp_log("cs35l41: read 0x%05x failed", reg);
	return 0;
}

static int
wr(uint32_t reg, uint32_t v)
{
	for (int i = 0; i < 3; i++) {
		if (spk_i2c_write32(AMP, reg, v) == 0) {
			return 0;
		}
	}
	adsp_log("cs35l41: write 0x%05x failed", reg);
	return -1;
}

static void
upd(uint32_t reg, uint32_t mask, uint32_t v)
{
	uint32_t old = rd(reg), new = (old & ~mask) | (v & mask);

	if (new != old) {
		(void)wr(reg, new);
	}
}

static void
key(uint32_t a, uint32_t b)
{
	(void)wr(0x40, a);
	(void)wr(0x40, b);
}

static void
volume(int db)			/* 0.125 dB steps in bits 13:3, ramp in 2:0 */
{
	uint32_t v = db <= -100 ? 0x400u : (uint32_t)(db * 8) & 0x7ffu;

	(void)wr(0x6000, v << 3 | (db <= -100 ? 0u : 4u));
}

/* Factory trims: a bit stream in the OTP from bit 16 of word 2 on */
static int
unpack_trims(void)
{
	uint32_t otp[33] = { 0 }, id = rd(0x10);
	unsigned bit = 2 * 32 + 16;

	if (id != 1 && id != 2 && id != 6) {
		adsp_log("cs35l41: unknown OTP layout %u", id);
		return -1;
	}
	for (unsigned i = 0; i < 32; i++) {
		if (spk_i2c_read32(AMP, 0x400 + 4 * i, &otp[i]) != 0 && spk_i2c_read32(AMP, 0x400 + 4 * i, &otp[i]) != 0) {
			adsp_log("cs35l41: OTP word %u unreadable", i);
			return -1;
		}
	}
	key(0x55, 0xaa);
	for (unsigned i = 0; i < sizeof(trims) / sizeof(trims[0]); i++) {
		uint64_t w = otp[bit / 32] | (uint64_t)otp[bit / 32 + 1] << 32;
		uint32_t mask = (uint32_t)((1ull << trims[i].size) - 1), v = (uint32_t)(w >> (bit % 32)) & mask;

		bit += trims[i].size;
		if (id == 1 && trims[i].reg == 0x4000) {	/* layout 1 has a spare bit there */
			continue;
		}
		if (trims[i].reg < 0x17040) {			/* 0x17040/44: lot and wafer numbers, informative */
			upd(trims[i].reg, mask << trims[i].shift, v << trims[i].shift);
		}
	}
	key(0xcc, 0x33);
	return 0;
}

static int
probe(void)
{
	uint32_t id, rev, st = 0;

	tlmm_gpio_drive(TLMM_NORTH_PA, RESET_GPIO, 0);
	usleep(5000);
	tlmm_gpio_drive(TLMM_NORTH_PA, RESET_GPIO, 1);
	usleep(5000);
	if (spk_i2c_probe7(AMP) != 0) {
		adsp_log("cs35l41@0x40: no answer on I2C");
		return -1;
	}
	for (int i = 0; i < 50 && !(st & 2u); i++) {
		usleep(1000);
		st = rd(0x1001c);
	}
	id = rd(0x0);
	rev = rd(0x4);
	adsp_log("cs35l41@0x40: id 0x%x rev 0x%x otp %u boot %s", id, rev, rd(0x10), st & 2u ? "done" : "NOT done");
	if (!(st & 2u) || (rd(0x10018) & 0x80000000u) || id != ((rev & 1u) ? 0x35b40u : 0x35a40u)) {
		return -1;
	}
	g_status.amp_left_rev = (uint8_t)rev;
	return 0;
}

int
cs35l41_probe_only(void)
{
	return probe();
}

/* Live analogue gain, only while the amplifier is off (the daemon uses the same bus when it switches it) */
int
cs35l41_gain(unsigned db)
{
	if (db > 16 || rd(0x0) != 0x35a40u || (rd(0x2014) & 1u)) {
		adsp_log("cs35l41: gain not changed (0..16 dB, amplifier present and off)");
		return -1;
	}
	upd(0x6c04, 0x1fu << 5, db << 5);
	adsp_log("cs35l41: gain now %u dB", (rd(0x6c04) >> 5) & 0x1fu);
	return 0;
}

int
max98927_init_stereo(void)
{
	FILE *f = fopen(LEVEL_FILE, "r");
	char b[16] = "";

	on = false;
	g_status.amp_enabled = g_status.amp_left_ok = g_status.amp_right_ok = false;
	if (f != NULL) {
		if (fgets(b, sizeof(b), f) != NULL && atoi(b) <= 0 && atoi(b) >= -40) {
			level = atoi(b);
		}
		fclose(f);
	}
	if (probe() != 0) {
		return -1;
	}
	if ((rd(0x4) & 0xff) == 0xb0) {		/* B0 errata */
		key(0x5555, 0xaaaa);
		(void)wr(0x381c, 0x51);
		key(0xcccc, 0x3333);
	}
	if (unpack_trims() != 0) {
		return -1;
	}
	upd(0x2014, 1u, 0);			/* GLOBAL_EN off */
	upd(0x2018, 0x31u, 0x10u);		/* amp off; boost off, battery rail passed through */
	upd(0x201c, 0x10u, 0);			/* class H off: it drives the boost */
	volume(-100);
	upd(0x6c04, 0x1fu << 5, GAIN_DB << 5);
	upd(0x4220, 3u, 3u);			/* temperature warning threshold, as Android */
	upd(0x4808, 0xffff0777u, 16u << 24 | 16u << 16 | 2u << 8);	/* I2S slave, 16-bit slots */
	upd(0x4840, 0x3fu, 16u);
	upd(0x4820, 0x3f3fu, 1u << 8);		/* RX1 = left, RX2 = right */
	upd(0x2c0c, 0x1fu, 3u);			/* 48 kHz */
	upd(0x2c04, 0x800u, 0x800u);		/* PLL from BCLK 1.536 MHz */
	upd(0x2c04, 0x7e0u, 0x1bu << 5);
	upd(0x2c04, 0x10u, 0);
	upd(0x2c04, 0x7u, 0);
	upd(0x2c04, 0x800u, 0);
	upd(0x2c04, 0x10u, 0x10u);
	upd(0x4800, 0x30000u, 0x30000u);
	(void)wr(0x4c00, 0x08);			/* amplifier input = I2S left; adsp_q6.c mixes to mono */
	(void)wr(0x10010, 0xffffffffu);
	g_status.amp_left_ok = true;
	adsp_log("cs35l41: ready, gain %u dB, level %d dB, boost off", GAIN_DB, level);
	return 0;
}

int
max98927_set_enable(bool enable)
{
	uint32_t st;

	if (!g_status.amp_left_ok || on == enable) {
		return 0;
	}
	if (enable) {
		(void)wr(0x10010, 0xffffffffu);
		upd(0x2018, 1u, 1u);
		key(0x55, 0xaa);
		(void)wr(0x2084, 0x002f1aa0);
		key(0xcc, 0x33);
		upd(0x2014, 1u, 1u);
		usleep(1500);
		st = rd(0x10010);
		if (st & FATAL_ERRS) {
			adsp_log("cs35l41: ERROR 0x%08x at power-up, speaker stays off", st);
			upd(0x2014, 1u, 0);
			upd(0x2018, 1u, 0);
			g_status.amp_left_ok = false;
			adsp_status_write();
			return -1;
		}
		volume(level);
	} else {
		st = rd(0x10010);
		volume(-100);
		usleep(5000);
		upd(0x2014, 1u, 0);
		usleep(1500);
		key(0x55, 0xaa);
		(void)wr(0x2084, 0x002f1aa3);
		key(0xcc, 0x33);
		upd(0x2018, 1u, 0);
	}
	on = g_status.amp_enabled = enable;
	adsp_log("cs35l41: %s (status 0x%08x)", enable ? "ON" : "off", st);
	adsp_status_write();
	return 0;
}

int
max98927_set_voice_mode(bool voice_call, bool speakerphone)
{
	(void)voice_call;
	(void)speakerphone;
	return 0;
}
