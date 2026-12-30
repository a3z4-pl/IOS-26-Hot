/*
 * aparat [stan|id]  Mi 9 (cepheus) main camera, step 1: power the Sony IMX586, read its chip ID, power it down.
 *
 * Pins and rails: cepheus-sm8150-camera-sensor-mtp.dtsi (cam-sensor@0), cepheus-pinctrl.dtsi, pinctrl-sm8150.c.
 * Clock and CCI sequence: project-relish sweet_camhw.c (OnePlus 7 Pro, same SoC, sensor, CCI 0 master 1, MCLK1, reset 30).
 * Everything goes through /dev/pmem; every wait is bounded; the state is put back after a failure too.
 * No streaming, no lens motor, no memory writes by the camera.
 */
typedef unsigned int u32; typedef unsigned long long u64;
#ifndef TEST
int open(const char *, int, ...); long pread(int, void *, unsigned long, long); long pwrite(int, const void *, unsigned long, long);
int ioctl(int, unsigned long, ...); int printf(const char *, ...); int fflush(void *); int usleep(u32); int strcmp(const char *, const char *);
void *signal(int, void *); void sync(void);
static int fd;
static int zle_io;
static u32 rd(u32 a) { u32 v = 0xffffffff; if (pread(fd, &v, 4, a) != 4) zle_io = 1; return v; }
static void wr(u32 a, u32 v) { if (pwrite(fd, &v, 4, a) != 4) zle_io = 1; }
struct rpmh { char res[16]; u32 n, off[4], val[4]; };
static int szyna(const char *r, u32 n, const u32 *o, const u32 *v)
{
	struct rpmh q = { .n = n };
	for (int i = 0; r[i] && i < 15; i++) q.res[i] = r[i];
	for (u32 i = 0; i < n; i++) { q.off[i] = o[i]; q.val[i] = v[i]; }
	return ioctl(fd, 0x80345005ul, &q);	/* _IOW('P', 5, struct rpmh) */
}
_Static_assert(sizeof(struct rpmh) == 0x34, "rpmh");
#else
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
extern int zle_io; u32 rd(u32); void wr(u32, u32); int szyna(const char *, u32, const u32 *, const u32 *);
#define usleep(x) ((void)(x))
#endif

#define GCC 0x00100000u
#define CC  0x0ad00000u
#define CCI 0x0ac4a000u
/* TLMM 0x03000000 + tile + 0x1000 * pin: north 14 19 20, east 30, south 59 132 */
enum { P_MCLK, P_SDA, P_SCL, P_RESET, P_VDIG, P_VIO, PN };
static const u32 pin[PN] = { 0x0390e000, 0x03913000, 0x03914000, 0x0351e000, 0x03d3b000, 0x03d84000 };
static const char *const pin_n[PN] = { "mclk14", "sda19", "scl20", "reset30", "vdig59", "vio132" };
static u32 pin_cfg[PN], pin_io[PN];

/* the log reaches the disk before a step that could hang the bus */
#define KROK(...) do { printf(__VA_ARGS__); fflush(0); sync(); } while (0)

static int czekaj(u32 a, u32 maska, u32 ma)
{
	for (int i = 0; i < 200; i++) { if ((rd(a) & maska) == ma) return 0; usleep(50); }
	printf("  limit czasu: %x = %x, maska %x, oczekiwane %x\n", a, rd(a), maska, ma);
	return 1;
}
static int galaz(u32 a, int sprawdz) { wr(a, rd(a) | 1); if (!sprawdz) { usleep(20); return 0; } return czekaj(a, 1u << 31, 0); }
static int rcg_xo(u32 cmd) { if (rd(cmd) & 1) return 1; wr(cmd + 4, 0); wr(cmd, rd(cmd) | 1); return czekaj(cmd, 1, 0); }
static void wyjscie(int p, int wysoki) { wr(pin[p] + 4, wysoki ? 2 : 0); wr(pin[p], 1u << 9); wr(pin[p] + 4, wysoki ? 2 : 0); }

static void stan(void)
{
	for (int i = 0; i < PN; i++) printf("pin %s cfg %x io %x\n", pin_n[i], rd(pin[i]), rd(pin[i] + 4));
	printf("gcc ahb %x xo %x hf %x sf %x\n", rd(GCC + 0xb008), rd(GCC + 0xb044), rd(GCC + 0xb030), rd(GCC + 0xb034));
}

#define QOFF 0x300u	/* master 1, queue 1 */
static int cci_start(void)
{
	u32 w = rd(CCI);
	KROK("CCI wersja %x\n", w);
	if (!w || w == 0xffffffff) return 1;
	wr(CCI + 0xc04, 0x7fff7ff7); wr(CCI + 0xc10, 0x00110000); wr(CCI + 0xc08, ~0u); wr(CCI + 0xc14, ~0u); wr(CCI + 0xc00, 1);
	wr(CCI + 4, 0x0f73f3f7); wr(CCI + 4, 1);
	if (czekaj(CCI + 0xc0c, 0x1000000, 0x1000000)) return 1;
	wr(CCI + 0xc08, ~0u); wr(CCI + 0xc14, ~0u); wr(CCI + 0xc00, 1);
	wr(CCI + 0x120, 0x30); wr(CCI + 0x220, 0x30);
	/* about 100 kHz from 19.2 MHz */
	wr(CCI + 0x200, 103u << 16 | 89); wr(CCI + 0x204, 105u << 16 | 118); wr(CCI + 0x208, 12u << 16 | 83);
	wr(CCI + 0x20c, 116); wr(CCI + 0x210, 3u << 4 | 2);
	return 0;
}
/* n <= 2 bytes at a 16-bit register; -1 no answer */
static int czytaj(u32 sid, u32 reg, u32 n)
{
	u32 w[5] = { 1 | sid << 4 | 3u << 16, 6, 11 | 2u << 4 | (reg >> 8 & 255) << 8 | (reg & 255) << 16, 10 | n << 4, 7 }, st = 0;
	wr(CCI + 0xc08, ~0u); wr(CCI + 0xc14, ~0u); wr(CCI + 0xc00, 1);
	for (int i = 0; i < 5; i++) wr(CCI + 0x310 + QOFF, w[i]);
	wr(CCI + 0x300 + QOFF, rd(CCI + 0x304 + QOFF)); wr(CCI + 8, 1u << 3);
	for (int i = 0; i < 400; i++) { st = rd(CCI + 0xc0c); if (st & 0x60eef000) break; usleep(50); }
	u32 ile = rd(CCI + 0x21c); int zly = !(st & 0x1000) || (st & 0x60ee6000);
	printf("  odczyt %x/%x: stan %x, slow %u\n", sid, reg, st, ile);
	int v = 0; u32 mam = 0;
	for (u32 k = 0; k < ile && k < 8; k++) {
		u32 x = rd(CCI + 0x218);
		for (int b = k ? 0 : 1; b < 4 && mam < n; b++, mam++) v = v << 8 | (int)(x >> 8 * b & 255);	/* byte 0 = slave id */
	}
	if (zly) wr(CCI + 4, 0x3f001);
	wr(CCI + 0xc08, ~0u); wr(CCI + 0xc14, ~0u); wr(CCI + 0xc00, 1);
	return zly || mam != n ? -1 : v;
}

static int id(void)
{
	static const u32 o[3] = { 0, 8, 4 }, v[3] = { 2856, 7, 1 };	/* L17: the DT minimum, HPM, enable last */
	int wynik = 1, numer = -1, dom = 0;
	u32 ahb = rd(GCC + 0xb008), xo = rd(GCC + 0xb044), gdsc = 0;
	stan();
	if (rd(pin[P_RESET] + 4) & 2 || rd(pin[P_VDIG] + 4) & 2 || zle_io) { printf("piny zajete, nic nie zmieniam\n"); return 1; }
	for (int i = 0; i < PN; i++) { pin_cfg[i] = rd(pin[i]); pin_io[i] = rd(pin[i] + 4); }
	KROK("1 piny w dol\n");
	wyjscie(P_RESET, 0); wyjscie(P_VDIG, 0);
	KROK("2 szyna L17 2856 mV\n");	/* VANA = S5, always on for the audio codec */
	if (szyna("ldoa17", 3, o, v)) { printf("  odmowa\n"); goto koniec; }
	usleep(1000);
	KROK("3 vdig, vio\n");
	wyjscie(P_VDIG, 1); usleep(1000); wyjscie(P_VIO, 1); usleep(1000);
	KROK("4 zegary gcc\n");
	galaz(GCC + 0xb008, 0); galaz(GCC + 0xb044, 0);
	gdsc = rd(CC + 0xc1bc);
	KROK("5 zasilanie titan, bylo %x\n", gdsc);
	if (gdsc == 0xffffffff || (gdsc & 2)) goto koniec;
	dom = 1; wr(CC + 0xc1bc, gdsc & ~1u);
	if (czekaj(CC + 0xc1bc, 1u << 31, 1u << 31)) goto koniec;
	KROK("6 zegary camcc\n");
	if (rcg_xo(CC + 0x7058) || rcg_xo(CC + 0xc108) || rcg_xo(CC + 0x5024) || galaz(CC + 0xc168, 1)) goto koniec;
	galaz(CC + 0xc1c8, 0);
	if (galaz(CC + 0xc120, 1) || galaz(CC + 0x503c, 1)) goto koniec;
	KROK("7 CCI\n");
	if (cci_start()) goto koniec;
	wr(pin[P_SDA], 3 | 1 << 2); wr(pin[P_SCL], 3 | 1 << 2); wr(pin[P_MCLK], 1 << 2);
	usleep(2000); wyjscie(P_RESET, 1); usleep(10000);
	KROK("8 pytam czujnik\n");
	for (int i = 0; i < 5 && numer < 0; i++) { numer = czytaj(0x1a, 0x0016, 2); if (numer < 0) usleep(2000); }
	printf("NUMER CZUJNIKA: %x %s\n", numer, numer == 0x586 ? "= IMX586" : "(oczekiwane 586)");
	wynik = numer != 0x586;
koniec:
	KROK("9 wylaczam\n");
	wyjscie(P_RESET, 0); usleep(2000);
	if (dom) {
		if (rd(CC + 0xc1bc) >> 31) { static const u32 g[] = { 0x503c, 0xc120, 0xc1c8, 0xc168 }; for (int i = 0; i < 4; i++) wr(CC + g[i], rd(CC + g[i]) & ~1u); usleep(100); }
		if (gdsc & 1) { wr(CC + 0xc1bc, rd(CC + 0xc1bc) | 1); if (czekaj(CC + 0xc1bc, 1u << 31, 0)) wynik |= 2; }
	}
	wr(GCC + 0xb044, xo); wr(GCC + 0xb008, ahb);
	static const int kol[PN] = { P_MCLK, P_SDA, P_SCL, P_VIO, P_VDIG, P_RESET };
	for (int i = 0; i < PN; i++) { int p = kol[i]; wr(pin[p] + 4, pin_io[p] & 2); wr(pin[p], pin_cfg[p]); if (rd(pin[p]) != pin_cfg[p]) { printf("  pin %s nie wrocil\n", pin_n[p]); wynik |= 2; } }
	/* L17 stays voted at its lowest voltage: its earlier vote cannot be read back */
	stan(); if (zle_io) { printf("blad dostepu\n"); wynik |= 4; }
	KROK("koniec, wynik %d\n", wynik);
	return wynik;
}

int main(int argc, char **argv)
{
#ifndef TEST
	fd = open("/dev/pmem", 2);
	if (fd < 0) { printf("brak dostepu do pamieci\n"); return 1; }
#endif
	if (argc == 2 && !strcmp(argv[1], "id")) {
		for (int i = 1; i < 16; i++) if (i != 9) signal(i, (void *)1);	/* always reach the power-down */
		return id();
	}
	stan(); return 0;
}
