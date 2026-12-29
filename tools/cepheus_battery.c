/*
 * Xiaomi Mi 9: the real battery for iOS. The PM8150B's fuel gauge (FG gen4, SID 2, peripherals 0x40 and 0x41) and charger
 * (0x10, 0x13) are read over the SPMI observer, reads only, and given to the SweetBattery power source, which showed a
 * made-up 100 % on a cable before. The percentage is computed as Android's fg_get_msoc() does it.
 *
 * phone/tools/cepheus-battery.c uses the same observer channels from user space, so an answer only counts when our own
 * command still stands in the channel after the data was read, and when two such answers agree. Whatever does not pass
 * is not reported: the last good state stays. cepbat=0: off, 100 % as before.
 *
 * With a real battery iOS may put the system to sleep when no cable is in, which this port cannot do: use noidle=1.
 * The temperature comes from the PMIC's ADC (0x4288, whole degrees C: 41 under load, Android said 37.2 minutes later).
 * What the gauge has learned about the battery's age lies in its SRAM, which cannot be read without writes: give Android's
 * bms/charge_full (mAh) and cycle_count as cepfcc= and cepcyc=; without them the design capacity and 0 are reported.
 */
struct rmx1931_battery_state {          /* bsd/dev/rmx1931_battery.h */
	bool valid, present, external_connected, charge_capable, charging, full;
	unsigned soc, voltage_mv, pack_voltage_mv;
	int current_ma;
	unsigned rem_mah, fcc_mah, design_mah;
	int temp_deci_c;
	unsigned cycle_count;
};
void SweetBatteryReport(const struct rmx1931_battery_state *state);
bool sweet_spmi_bus_acquire(void);
void sweet_spmi_bus_release(bool intrs);
vm_offset_t ml_io_map(vm_offset_t pa, vm_size_t size);
void IOSleep(unsigned ms);

#define BAT_DESIGN_MAH  3300u
enum { BAT_SOC, BAT_INFO, BAT_CHG, BAT_USB, BAT_ADC, BAT_N };
static uint32_t bat_fcc, bat_cycles;
static volatile uint32_t *bat_obs[BAT_N];       /* the observer channel of each peripheral */

/* Two bytes from reg on, or -1 */
static int
bat_read2(unsigned p, unsigned reg)
{
	volatile uint32_t *c = bat_obs[p];
	uint32_t cmd = (1u << 27) | (reg << 4) | 1u;
	int r = -1;
	bool intrs = sweet_spmi_bus_acquire();

	c[0] = cmd;
	__asm__ volatile ("dsb sy");
	for (uint64_t end = mach_absolute_time() + 19200 / 2; mach_absolute_time() < end;) {      /* 0.5 ms; it takes some 10 us */
		uint32_t st = c[2], d;
		__asm__ volatile ("dmb sy");
		if (st & 1) {
			d = c[6];
			__asm__ volatile ("dmb sy");
			if (!(st & 0xe) && c[0] == cmd) {
				r = (int)(d & 0xffff);
			}
			break;
		}
	}
	sweet_spmi_bus_release(intrs);
	return r;
}

static int
bat_sure(unsigned p, unsigned reg)
{
	for (unsigned t = 0; t < 10; t++) {
		int a = bat_read2(p, reg);
		if (a >= 0 && a == bat_read2(p, reg)) {
			return a;
		}
	}
	return -1;
}

static bool
bat_poll(struct rmx1931_battery_state *s)
{
	int soc = bat_sure(BAT_SOC, 0x09), ready = bat_sure(BAT_SOC, 0x10), chg = bat_sure(BAT_CHG, 0x06), usb = bat_sure(BAT_USB, 0x10);
	int v = -1, i = -1, raw = soc & 0xff;
	bool ok = false;

	for (unsigned t = 0; t < 30 && !ok; t++) {      /* the gauge renews value and copy one after the other */
		v = bat_read2(BAT_INFO, 0xa0); i = bat_read2(BAT_INFO, 0xa2);
		ok = v >= 0 && i >= 0 && v == bat_read2(BAT_INFO, 0xa6) && i == bat_read2(BAT_INFO, 0xa8);
	}
	if (!ok || soc < 0 || ready < 0 || chg < 0 || usb < 0 || raw != soc >> 8 || !(ready & 2)) {
		return false;
	}
	unsigned mv = (unsigned)((uint64_t)(unsigned)v * 122070 / 1000000);
	/* iOS shuts down at an empty battery: do not believe one the voltage contradicts */
	if (mv < 2800 || mv > 4600 || (raw < 4 && mv > 3900)) {
		return false;
	}
	__builtin_memset(s, 0, sizeof(*s));
	s->valid = s->present = true;
	s->external_connected = s->charge_capable = (usb & 0x10) != 0;
	s->charging = s->external_connected && (chg & 7) >= 1 && (chg & 7) <= 4;
	s->full = s->external_connected && (chg & 7) == 5;
	s->soc = raw == 255 ? 100 : raw == 0 ? 0 : (unsigned)((raw - 1) * 98 + 126) / 253 + 1;
	s->voltage_mv = s->pack_voltage_mv = mv;
	s->current_ma = -(int)((int64_t)(int16_t)i * 488281 / 1000000);         /* the gauge counts discharge as positive */
	s->design_mah = BAT_DESIGN_MAH;
	s->fcc_mah = bat_fcc >= 500 && bat_fcc <= BAT_DESIGN_MAH ? bat_fcc : BAT_DESIGN_MAH;
	s->rem_mah = s->fcc_mah * s->soc / 100;
	s->cycle_count = bat_cycles;
	int temp = bat_sure(BAT_ADC, 0x88);
	s->temp_deci_c = temp >= 1 && temp <= 70 ? temp * 10 : 250;
	return true;
}

static void
bat_thread(__unused void *arg, __unused wait_result_t w)
{
	static const uint16_t ppid[BAT_N] = { 0x240, 0x241, 0x210, 0x213, 0x242 };
	volatile uint32_t *core = (volatile uint32_t *)ml_io_map(0x0c440000, 0x2000);
	volatile uint32_t *cfg = (volatile uint32_t *)ml_io_map(0x0c40a000, 0x1000);
	vm_offset_t obs = ml_io_map(0x0e600000, 0x10000);
	struct rmx1931_battery_state s, last;
	unsigned found = 0, age = 0, bad = 0;

	__builtin_memset(&last, 0, sizeof(last));
	for (unsigned i = 0; core && cfg && obs && i < 512; i++) {
		uint32_t m = core[0x900 / 4 + i];
		for (unsigned p = 0; p < BAT_N; p++) {
			if (m && ((m >> 8) & 0xfff) == ppid[p] && !bat_obs[p] && (cfg[0x700 / 4 + i] & 7) == 0) {
				bat_obs[p] = (volatile uint32_t *)(obs + 0x80 * i);
				found++;
			}
		}
	}
	if (found != BAT_N || bat_sure(BAT_SOC, 4) != 0x100d || bat_sure(BAT_INFO, 4) != 0x110d) {
		printf("cepheus battery: no PM8150B gauge (%u channels)\n", found);
		for (;;) {
			IOSleep(3600000);
		}
	}
	for (unsigned n = 0;; n++, age++) {
		if (!bat_poll(&s)) {
			if (bad++ % 100 == 0) {
				printf("cepheus battery: %u readings refused\n", bad);
			}
		} else if (n < 30 || age >= 15 || s.soc != last.soc || s.external_connected != last.external_connected ||
		    s.charging != last.charging || s.full != last.full) {
			/* the first minute every time: the power source may not be there yet */
			if (s.soc != last.soc || s.external_connected != last.external_connected || s.charging != last.charging) {
				printf("cepheus battery: %u%% %u mV %d mA %d C cable %d charging %d\n", s.soc, s.voltage_mv,
				    s.current_ma, s.temp_deci_c / 10, s.external_connected, s.charging);
			}
			SweetBatteryReport(&s);
			last = s;
			age = 0;
		}
		IOSleep(2000);
	}
}

static void
cepheus_battery_init(void)
{
	thread_t th;
	uint32_t on = 1;

	PE_parse_boot_argn("cepbat", &on, sizeof(on));
	PE_parse_boot_argn("cepfcc", &bat_fcc, sizeof(bat_fcc));
	PE_parse_boot_argn("cepcyc", &bat_cycles, sizeof(bat_cycles));
	if (on && kernel_thread_start(bat_thread, NULL, &th) == KERN_SUCCESS) {
		thread_deallocate(th);
	}
}
