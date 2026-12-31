/*
 * aparat [stan | id | klatka TABLE OUT [gain [settle]] | strumien TABLE SECONDS | usluga TABLE]  Mi 9 (cepheus) main camera: power the Sony IMX586, read its chip ID,
 * optionally take one 4000x3000 RAW10 frame, power it down. strumien: frames into shared memory (aparat-wspolny.h) for a while;
 * usluga: the same whenever a reader asks for them.
 *
 * Pins and rails: cepheus-sm8150-camera-sensor-mtp.dtsi (cam-sensor@0), cepheus-pinctrl.dtsi, pinctrl-sm8150.c.
 * Clock and CCI sequence: project-relish sweet_camhw.c (OnePlus 7 Pro, same SoC, sensor, CCI 0 master 1, MCLK1, reset 30).
 * Everything goes through /dev/pmem; every wait is bounded; the state is put back after a failure too.
 * Frame path: CSIPHY 1 (C-PHY, 3 trios) -> CSID 1 RDI0 -> IFE 1 write master 0 -> our own SMMU tables -> pieces of 2 MB to 256 KB.
 * TABLE (sensor registers, u16 address + u16 value) comes from the phone's own vendor files and is not in this repository.
 * Lens motor on the sensor's bus, 2.8 V behind TLMM 24 (dtbo gpio-regulator@1, actuator_rear_regulator). Which one depends on who made the
 * module: Luxvisions AK7374 at 0x74 (position << 6 in register 0, active when 2 is written 0; from 50, 398 steps), Semco LC898217XC at 0x72
 * (position in 0x84, ready when 0xb3 reads 0; from 100, 400 steps), by their module files. No answer leaves a fixed focus.
 */
typedef unsigned int u32; typedef unsigned long long u64;
#include "aparat-wspolny.h"
#ifndef TEST
int open(const char *, int, ...); long pread(int, void *, unsigned long, long); long pwrite(int, const void *, unsigned long, long);
int ioctl(int, unsigned long, ...); int printf(const char *, ...); int fflush(void *); int usleep(u32); int strcmp(const char *, const char *); int atoi(const char *); int close(int); long read(int, void *, unsigned long); long write(int, const void *, unsigned long);
void *signal(int, void *); void sync(void); int shm_open(const char *, int, ...); int ftruncate(int, long); void *mmap(void *, unsigned long, int, int, int, long);
unsigned short umask(unsigned short); int access(const char *, int); u64 mach_absolute_time(void); int mach_timebase_info(u32 *);
static u64 teraz(void) { return mach_absolute_time(); }
static u64 na_ns(u64 t) { static u32 b[2]; if (!b[1]) mach_timebase_info(b); return t * b[0] / b[1]; }
static struct ap_wspolna *wspolna(void)
{
	umask(0); int f = shm_open(AP_NAZWA, 0x202, 0666);	/* read and write, create */
	if (f < 0) return 0;
	ftruncate(f, AP_ROZMIAR);				/* refused once it has its size */
	void *m = mmap(0, AP_ROZMIAR, 3, 1, f, 0); close(f);
	return m == (void *)-1 ? 0 : m;
}
void *memcpy(void *, const void *, unsigned long);
static void *trwala(u32 n)
{
	int f = shm_open("/mi9.aparat.pam", 0x202, 0600);	/* root only: it holds physical addresses */
	if (f < 0) return 0;
	ftruncate(f, n); void *m = mmap(0, n, 3, 1, f, 0); close(f);
	return m == (void *)-1 ? 0 : m;
}
/* cameracaptured runs as mobile with a daemon's 64 MB and was killed and started again every 15 seconds; only root may raise that */
int proc_name(int, void *, u32); int memorystatus_control(u32, int, u32, void *, unsigned long);
static void limit_klienta(int pid)
{
	char n[64] = ""; int m[4] = { 768, 0, 768, 0 };		/* MB and flags (not fatal), active and inactive */
	if (pid < 2 || proc_name(pid, n, sizeof(n)) <= 0 || strcmp(n, "cameracaptured")) return;
	int w = memorystatus_control(7, pid, 0, m, sizeof(m)); printf("limit pamieci cameracaptured %d: %d\n", pid, w); fflush(0);
}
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
static u64 alokuj(u64 ile, u64 rowno) { u64 q[3] = { ile, rowno, 0 }; return ioctl(fd, 0xc0185001ul, q) ? 0 : q[2]; }
static void zwolnij(u64 pa) { if (pa) ioctl(fd, 0x80085002ul, &pa); }
static int pam_pisz(u64 pa, const void *b, u32 n) { return pwrite(fd, b, n, (long)pa) != (long)n; }
static int pam_czytaj(u64 pa, void *b, u32 n) { return pread(fd, b, n, (long)pa) != (long)n; }
_Static_assert(sizeof(struct rpmh) == 0x34, "rpmh");
#else
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <stdlib.h>
#include <fcntl.h>
u64 alokuj(u64, u64); void zwolnij(u64); int pam_pisz(u64, const void *, u32); int pam_czytaj(u64, void *, u32);
u64 teraz(void); struct ap_wspolna *wspolna(void); void *trwala(u32); void limit_klienta(int);
#define na_ns(x) (x)
extern int zle_io; u32 rd(u32); void wr(u32, u32); int szyna(const char *, u32, const u32 *, const u32 *);
#define usleep(x) ((void)(x))
#endif

#define GCC 0x00100000u
#define CC  0x0ad00000u
#define CCI 0x0ac4a000u
/* TLMM 0x03000000 + tile + 0x1000 * pin: north 14 19 20, east 24 30, south 59 132 */
enum { P_MCLK, P_SDA, P_SCL, P_RESET, P_VDIG, P_VIO, P_VAF, PN };
static const u32 pin[PN] = { 0x0390e000, 0x03913000, 0x03914000, 0x0351e000, 0x03d3b000, 0x03d84000, 0x03518000 };
static const char *const pin_n[PN] = { "mclk14", "sda19", "scl20", "reset30", "vdig59", "vio132", "vaf24" };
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
/* n <= 2 bytes at a register of ab bytes; -1 no answer */
#define czytaj(sid, reg, n) czytaj_a(sid, reg, 2, n)
static int czytaj_a(u32 sid, u32 reg, u32 ab, u32 n)
{
	u32 w[5] = { 1 | sid << 4 | 3u << 16, 6, ab == 1 ? 11 | 1u << 4 | (reg & 255) << 8 : 11 | 2u << 4 | (reg >> 8 & 255) << 8 | (reg & 255) << 16, 10 | n << 4, 7 }, st = 0;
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

/* ------------------------------------------------------------------ one frame */
#define PHY  0x0ac66000u
#define CSID 0x0acba000u
#define IFE  0x0acb6000u
#define SMMU 0x15000000u
#define IOVA 0x10000000u
#define SKOK 5008u			/* 4000 RAW10 pixels = 5000 bytes, padded to 16 */
#define CZASTKA 0x40000u			/* 256 KB; a piece is 1, 2, 4 or 8 of them */
#define NAKLATKE 60			/* 15 MB, the frame is 14.3 */
#define NB 3
#define CZASTEK (NAKLATKE * NB)
#define ODSTEP 0x1000000u		/* 16 MB of camera addresses to a frame */
static unsigned short tab[2048][2]; static int tab_n;
static u64 blok[CZASTEK], gdzie[CZASTEK], tablice; static int smr = -1; static u32 cbp;
static int wzmocnienie = 896, ustalenie = 0x0e, bufory = 1; static u32 sekundy, dl_min = 3000; static struct ap_wspolna *W;

/* writes of three bytes (t[0] high, t[0] low, t[1]), 16 to a queue batch, on master 1 queue 0 */
#define zapisz(t, n) zapisz_do(0x1a, t, n)
static int zapisz_do(u32 sid, const unsigned short (*t)[2], int n)
{
	const u32 q = 0x200;
	for (int i = 0; i < n;) {
		u32 st = 0; int k = n - i < 16 ? n - i : 16;
		wr(CCI + 0xc08, ~0u); wr(CCI + 0xc14, ~0u); wr(CCI + 0xc00, 1);
		wr(CCI + 0x310 + q, 1 | sid << 4 | 3u << 16); wr(CCI + 0x310 + q, 6);
		for (int j = i; j < i + k; j++) wr(CCI + 0x310 + q, 9 | 3u << 4 | (u32)(t[j][0] >> 8) << 8 | (u32)(t[j][0] & 255) << 16 | (u32)(t[j][1] & 255) << 24);
		wr(CCI + 0x310 + q, 7); wr(CCI + 0x310 + q, 8 | 1u << 8);
		wr(CCI + 0x300 + q, rd(CCI + 0x304 + q)); wr(CCI + 8, 1u << 2);
		for (int j = 0; j < 1000; j++) { st = rd(CCI + 0xc0c); if (st & 0x60ef6000) break; usleep(50); }
		if (!(st & 0x10000) || (st & 0x60ee6000)) { printf("  zapis od %x: stan %x\n", t[i][0], st); wr(CCI + 4, 0x3f001); return 1; }
		i += k;
	}
	return 0;
}
static u32 teraz_linie, teraz_wzm, teraz_dl;
/* the lens: af_jest once the motor answers; frames report a position only when all of their exposure was after the move and its settling */
static const struct silnik { u32 sid, rej, prz, min, max; const char *n; } silniki[2] = { { 0x74, 0, 6, 50, 500, "AK7374" }, { 0x72, 0x84, 0, 100, 560, "LC898217XC" } }, *AF;
static int af_jest; static u32 af_teraz, af_pewna, af_byla; static u64 af_czas;
static int af_ustaw(u32 poz)
{
	if (poz < AF->min) poz = AF->min;
	if (poz > AF->max) poz = AF->max;
	const u32 v = poz << AF->prz; const unsigned short t[1][2] = { { (unsigned short)(AF->rej << 8 | v >> 8), (unsigned short)(v & 255) } };
	if (zapisz_do(AF->sid, t, 1)) { af_jest = 0; printf("  silnik ostrosci przestal odpowiadac\n"); return 1; }
	af_teraz = poz; af_czas = teraz();
	return 0;
}
static void af_start(void)
{
	/* AK7374: registers 1 and 2 together, both 0, is the position's low half and "active" */
	static const unsigned short czynny[1][2] = { { 0x100, 0 } };
	af_jest = 0; AF = 0;
	for (int i = 0; i < 2 && !AF; i++) if (czytaj_a(silniki[i].sid, i ? 0xb3 : 0, 1, 1) >= 0) AF = &silniki[i];
	if (!AF) { printf("  silnik ostrosci nie odpowiada, zostaje bez ostrosci\n"); return; }
	if (AF == &silniki[1]) { int g = 1; for (int i = 0; i < 10 && g; i++) { usleep(1000); g = czytaj_a(AF->sid, 0xb3, 1, 1); } if (g) { printf("  silnik ostrosci niegotowy (%d)\n", g); return; } }
	af_jest = 1; if (!af_byla) af_byla = AF->min + 150;
	if (af_ustaw(af_byla) || (AF == silniki && zapisz_do(AF->sid, czynny, 1)) || (AF == silniki && af_ustaw(af_byla))) { af_jest = 0; return; }
	af_pewna = af_teraz; printf("  silnik ostrosci %s, pozycja %u\n", AF->n, af_teraz);
}
/* let the lens down before its supply goes */
static void af_stop(void) { if (!af_jest) return; af_byla = af_teraz; while (af_jest && af_teraz > AF->min) { if (af_ustaw(af_teraz > AF->min + 80 ? af_teraz - 80 : AF->min)) break; usleep(4000); } af_jest = 0; }
static int pll(u32 b, u32 l, u32 alfa, u32 dziel, const char *n)
{
	if ((rd(b) >> 31) && (rd(b) & 1)) { printf("  %s juz chodzi, nie nasz\n", n); return 1; }
	wr(b + 4, l); wr(b + 8, 0x44); wr(b + 0x40, alfa); wr(b + 0x18, 0x20485699); wr(b + 0x1c, 0x2267); wr(b + 0x20, 0x24);
	wr(b + 0xc, dziel); wr(b + 0x10, 0x805); wr(b + 0x14, 0xd0); wr(b + 0x2c, 0x20);
	wr(b, (rd(b) | 1u << 23) & ~1u); wr(b + 0x38, 0); wr(b, rd(b) | 4); wr(b + 0x38, 1);
	if (czekaj(b, 1u << 31, 1u << 31)) return 1;
	wr(b + 0xc, rd(b + 0xc) | 7); wr(b, rd(b) | 1);
	return 0;
}
static void pll_stop(u32 b) { wr(b, rd(b) & ~1u); usleep(10); wr(b + 0x38, 0); wr(b, rd(b) & ~4u); }
static int rcg(u32 cmd, u32 cfg) { wr(cmd + 4, cfg); wr(cmd, rd(cmd) | 1); return czekaj(cmd, 1, 0); }

/* CSIPHY v1.1, C-PHY, one trio (cam_csiphy_1_1_hwreg.h csiphy_3ph_v1_1_reg): a = lane registers, b = common ones of the lane */
static void trio(u32 a, u32 b)
{
	const struct { u32 r, v; } t[] = {
		{ a + 0x44, 0xb6 }, { a + 0x5c, 0x40 }, { b + 0x90, 0 }, { b + 0x94, 0 }, { b + 0x98, 0 }, { b + 0x90, 0x48 }, { b + 0x94, 0x0f }, { b + 0x98, 0x0a },
		{ b + 0x8c, 0x50 }, { b + 0x8c, 0x5f }, { a + 0x68, 0x8e }, { a + 0x6c, 0x59 }, { a + 4, 6 }, { a + 0xc, (u32)ustalenie & 255 }, { a + 8, 0 }, { a + 0x14, 0x20 },
		{ a + 0x50, 0 }, { a + 0x88, 0 }, { a + 0x8c, 0x7f }, { a + 0x90, 0x7f }, { a + 0x18, 0x3e }, { a + 0x1c, 0x41 }, { a + 0x20, 0x41 }, { a + 0x24, 0x7f },
		{ a + 0x28, 0 }, { a + 0x2c, 0 }, { a + 0x44, 0x32 }, { a + 0x60, 2 }, { a + 0xcc, 0x41 }, { a + 0x64, 0 }, { a + 0xdc, 0x50 }, { b + 0xb0, 0x40 }, { a + 0x5c, 0x40 },
		{ b + 0xb0, 0x40 }, { b + 0x80, 0 }, { b + 0xb0, 0x23 }, { a + 0x5c, 0x40 }, { b + 0x84, 0 }, { b + 0x88, 4 }, { b + 0xac, 0x55 }, { a + 0xdc, 0xa0 }, { a + 0x64, 0x2b }, { 0x800, 2 } };
	for (u32 i = 0; i < sizeof(t) / sizeof(t[0]); i++) wr(PHY + t[i].r, t[i].v);
}
static void phy(void)
{
	static const u32 irq[11] = { 0xff, 0xff, 0xfb, 0xff, 0x7f, 0xff, 0xff, 0xef, 0xff, 0xff, 0xff };
	wr(PHY + 0x814, 0); wr(PHY + 0x818, 0); wr(PHY + 0x81c, 0); wr(PHY + 0x800, 1); usleep(1000); wr(PHY + 0x800, 0);
	wr(PHY + 0x814, 0x2a); wr(PHY + 0x818, 1); wr(PHY + 0x81c, 2); wr(PHY + 0x800, 1); usleep(1000); wr(PHY + 0x800, 0);
	trio(0x100, 0x900); trio(0x300, 0xa00); trio(0x500, 0xb00);
	for (u32 i = 0; i < 11; i++) wr(PHY + 0x82c + 4 * i, irq[i]);
}
static int csid(void)
{
	printf("  CSID wersja %x\n", rd(CSID));
	wr(CSID + 0x24, 0); wr(CSID + 0x78, 1); wr(CSID + 0x28, 0xfffffff); wr(CSID + 0x80, 1); wr(CSID + 0x104, 0x80);
	wr(CSID + 0x10, 0x1e); if (czekaj(CSID + 0x70, 1, 1)) return 1;
	wr(CSID + 0x78, 1); wr(CSID + 0x80, 1);
	wr(CSID + 0x10, 1); if (czekaj(CSID + 0x70, 1, 1)) return 1;
	wr(CSID + 0x78, 1); wr(CSID + 0x80, 1);
	wr(CSID + 0x100, 0x01102102); wr(CSID + 0x104, 1u << 6 | 1);	/* 3 trios, order 0x210, C-PHY, PHY 1; ECC */
	wr(CSID + 0x108, 7 | 0x2bu << 4 | 0x2bu << 20); wr(CSID + 0x24, 0xfffffff); wr(CSID + 0x28, 0xfffffff); wr(CSID + 0x80, 1);
	return 0;
}
static void csid_rdi(void)
{
	const u32 c = 0x2bu << 16 | 0xfu << 12 | 1u << 2 | 3;	/* VC 0, RAW10, as received */
	wr(CSID + 0x300, c); wr(CSID + 0x304, 2); wr(CSID + 0x310, 1); wr(CSID + 0x30c, 0); wr(CSID + 0x318, 1); wr(CSID + 0x314, 0);
	wr(CSID + 0x324, 0); wr(CSID + 0x328, 1); wr(CSID + 0x32c, 0); wr(CSID + 0x330, 1); wr(CSID + 0x308, 0); wr(CSID + 0x300, c | 1u << 31);
	wr(CSID + 0x370, rd(CSID + 0x370) | 0xc); wr(CSID + 0x48, 0x7fff); wr(CSID + 0x44, 0x7fff); wr(CSID + 0x80, 1); wr(CSID + 0x308, 1);
}
static int ife(void)
{
	printf("  IFE wersja %x, szyna %x\n", rd(IFE), rd(IFE + 0x2000));
	wr(IFE + 0x64, ~0u); wr(IFE + 0x68, ~0u); wr(IFE + 0x58, 1); wr(IFE + 0x5c, 1u << 31); wr(IFE + 0x18, 0x3f9f);
	if (czekaj(IFE + 0x6c, 1u << 31, 1u << 31)) return 1;
	wr(IFE + 0x64, ~0u); wr(IFE + 0x68, ~0u); wr(IFE + 0x58, 1);
	wr(IFE + 0x5c, 0); wr(IFE + 0x60, ~0u);		/* status is polled; no line to the interrupt controller is needed */
	wr(IFE + 0x226c, 0x82); wr(IFE + 0x2080, 0); wr(IFE + 0x200c, 0xfffff); wr(IFE + 0x211c, 0); wr(IFE + 0x2084, 0xffffff);
	for (u32 i = 0; i < 3; i++) { wr(IFE + 0x2044 + 4 * i, ~0u); wr(IFE + 0x2050 + 4 * i, ~0u); }
	wr(IFE + 0x2068, 1);
	wr(IFE + 0x225c, 0xf); wr(IFE + 0x221c, 0xff01); wr(IFE + 0x2220, 0); wr(IFE + 0x2224, 0); wr(IFE + 0x2228, 0xff01);
	wr(IFE + 0x2248, 0); wr(IFE + 0x224c, 1); wr(IFE + 0x2250, 0); wr(IFE + 0x2254, 1);
	wr(IFE + 0x2218, 0); wr(IFE + 0x2214, IOVA); wr(IFE + 0x2258, SKOK * 3000); wr(IFE + 0x2208, 0); wr(IFE + 0x4ac, 2);
	return 0;
}
/* 32-bit addresses, 4K granule: L1, L2 and eight L3 pages to a frame; only our pieces are reachable for the camera */
/*
 * The service takes its frame memory once, at boot, and keeps it: /dev/pmem has 64 allocations for everyone, and after an hour's use the
 * free memory is in pieces too small to make 45 MB out of that many. The kernel keeps them over a restart of the service, and so does this.
 */
static struct stala { u32 magia, bank; u64 tablice, gdzie[CZASTEK]; } *S;
static void oddaj(void)
{
	if (!S || !S->magia) { for (int i = 0; i < CZASTEK; i++) zwolnij(blok[i]); zwolnij(tablice); }
	for (int i = 0; i < CZASTEK; i++) blok[i] = 0;
	tablice = 0;
}
static int pamiec(void)
{
	static u64 t[512 * (2 + 8 * NB)]; static unsigned char p[65536]; u32 ile = 8, n = 0, ma = NAKLATKE * (u32)bufory;
	int jest = S && S->magia == AP_MAGIA;
	if (jest) { tablice = S->tablice; memcpy(gdzie, S->gdzie, sizeof(gdzie)); }
	else if (!(tablice = alokuj(sizeof(t), 16384))) { printf("  brak pamieci na tablice\n"); return 1; }
	for (u32 i = 0; i < sizeof(t) / 8; i++) t[i] = 0;
	for (u32 i = 0; i < sizeof(p); i++) p[i] = 0x5a;
	t[IOVA >> 30] = (tablice + 4096) | 3;
	for (u32 i = 0; i < 8 * NB; i++) t[512 + ((IOVA >> 21) & 511) + i] = (tablice + 4096 * (2 + i)) | 3;
	for (u32 c = 0; !jest && c < ma;) {
		u64 pa = c + ile <= ma ? alokuj((u64)ile * CZASTKA, 0) : 0;
		if (!pa) { if (ile == 1) { printf("  brak pamieci po %u kawalkach\n", n); return 1; } ile /= 2; continue; }
		blok[n++] = pa;
		for (u32 k = 0; k < ile; k++, c++) gdzie[c] = pa + (u64)k * CZASTKA;
	}
	for (u32 c = 0; c < ma; c++) {
		for (u32 k = 0; k < 64; k++) t[1024 + c / NAKLATKE * 4096 + c % NAKLATKE * 64 + k] = (gdzie[c] + k * 4096) | 0x643;	/* page, RW, outer shareable, AF, attribute 0 */
		for (u32 o = 0; !jest && o < CZASTKA; o += sizeof(p)) if (pam_pisz(gdzie[c] + o, p, sizeof(p))) return 1;
	}
	if (jest) printf("  bufor staly\n"); else printf("  bufor w %u kawalkach, najmniejszy %u KB\n", n, ile * 256);
	if (pam_pisz(tablice, t, sizeof(t))) return 1;
	if (S && !jest) { S->tablice = tablice; memcpy(S->gdzie, gdzie, sizeof(gdzie)); __sync_synchronize(); S->magia = AP_MAGIA; }
	return 0;
}
static int smmu(void)
{
	u32 id0 = rd(SMMU + 0x20), id1 = rd(SMMU + 0x24), ns = id0 & 255, nc = id1 & 255, ps = id1 >> 31 ? 0x10000 : 0x1000, np = 1u << ((id1 >> 28 & 7) + 1);
	u32 zaj[8] = { 0 }; int wolny = -1, cb = -1;
	for (u32 i = 0; i < ns && i < 128; i++) {
		u32 m = rd(SMMU + 0x800 + 4 * i), c = rd(SMMU + 0xc00 + 4 * i);
		if (!(m >> 31)) { if (wolny < 0) wolny = (int)i; continue; }
		if (!(c >> 16 & 3)) zaj[(c & 255) / 32] |= 1u << (c & 31);
		if (!(((m & 0x7fff) ^ 0x840) & ~((m >> 16 & 0x7fff) | 0x620) & 0x7fff)) { printf("  smmu: strumien aparatu juz zajety (%x)\n", m); return 1; }
	}
	/*
	 * Our bank of last time first, then one never set up, then the last idle one. A bank given back reads 0x1f000, not the 0 written:
	 * taking only zeros used up one bank a start, and after 40 starts the camera had none left.
	 */
	#define WOLNY(c) (!(zaj[(c) / 32] >> ((c) & 31) & 1) && !(rd(SMMU + (np + (c)) * ps) & 1))
	if (S && S->bank && S->bank <= nc && WOLNY(S->bank - 1)) cb = (int)S->bank - 1;
	for (u32 c = 0; c < nc && cb < 0; c++) if (WOLNY(c) && !rd(SMMU + ps + 4 * c)) cb = (int)c;
	for (u32 c = nc; c-- > 0 && cb < 0;) if (WOLNY(c) && rd(SMMU + ps + 4 * c) == 0x1f000) cb = (int)c;
	if (wolny < 0 || cb < 0 || (np + (u32)cb + 1) * ps > 0x100000) { printf("  smmu: brak miejsca\n"); return 1; }
	cbp = SMMU + (np + (u32)cb) * ps;
	if (S) S->bank = (u32)cb + 1;
	wr(cbp, 0); wr(cbp + 0x58, ~0u); wr(cbp + 0x20, (u32)tablice); wr(cbp + 0x24, (u32)(tablice >> 32)); wr(cbp + 0x30, 0x00802020); wr(cbp + 0x10, 0x00038001);
	wr(cbp + 0x38, 0x44); wr(cbp + 0x3c, 0); wr(SMMU + ps + 0x800 + 4 * (u32)cb, 1); wr(SMMU + ps + 4 * (u32)cb, 0x0001f000);
	wr(cbp + 0x618, 0); wr(cbp + 0x7f0, 0); if (czekaj(cbp + 0x7f4, 1, 0)) return 1;
	wr(cbp, 0x27);
	smr = wolny; wr(SMMU + 0xc00 + 4 * (u32)smr, (u32)cb); wr(SMMU + 0x800 + 4 * (u32)smr, 1u << 31 | 0x620u << 16 | 0x840); wr(SMMU + 0x70, 0);
	if (czekaj(SMMU + 0x74, 1, 0)) return 1;
	u32 m = rd(SMMU + 0x800 + 4 * (u32)smr), c = rd(SMMU + 0xc00 + 4 * (u32)smr);
	printf("  smmu: SMR%d %x, bank %d, S2CR %x, SCTLR %x\n", smr, m, cb, c, rd(cbp));
	return !(m >> 31) || (c & 0x300ff) != (u32)cb || !(rd(cbp) & 1) || rd(cbp + 0x20) != (u32)tablice;
}
static void liczniki(const char *k)
{
	printf("  %s: csid irq %x, pakiety %u, ecc %x, crc %u, naglowek %x; rdi %x/%x; ife %x/%x blad %x; szyna %x/%x/%x; smmu %x adres %x\n", k, rd(CSID + 0x20), rd(CSID + 0x160),
	    rd(CSID + 0x164), rd(CSID + 0x168), rd(CSID + 0x130), rd(CSID + 0x40), rd(CSID + 0x350), rd(IFE + 0x6c), rd(IFE + 0x70), rd(IFE + 0x7c),
	    rd(IFE + 0x205c), rd(IFE + 0x2060), rd(IFE + 0x2064), smr < 0 ? 0 : rd(cbp + 0x58), smr < 0 ? 0 : rd(cbp + 0x60));
	fflush(0);
}
static int zapisz_plik(const char *plik)
{
	static unsigned char b[65536]; u32 zostalo = SKOK * 3000, zmienione = 0; int f = open(plik, 0x601, 0600);	/* write, create, truncate */
	if (f < 0) return 1;
	for (int i = 0; i < NAKLATKE && zostalo; i++) for (u32 o = 0; o < CZASTKA && zostalo; o += sizeof(b)) {
		u32 n = zostalo < sizeof(b) ? zostalo : (u32)sizeof(b);
		if (pam_czytaj(gdzie[i] + o, b, n) || write(f, b, n) != (long)n) { close(f); return 1; }
		for (u32 k = 0; k < n; k++) zmienione += b[k] != 0x5a;
		zostalo -= n;
	}
	close(f); printf("  zapisane %u B, zmienione %u\n", SKOK * 3000, zmienione);
	return zmienione < SKOK * 1500;
}
static int ekspozycja(u32 linie, u32 wzm, u32 dl)
{
	if (wzm < 256) wzm = 256;
	if (wzm > 4096) wzm = 4096;
	if (linie < 8) linie = 8;
	if (linie > 4 * dl_min - 48) linie = 4 * dl_min - 48;
	if (dl < dl_min) dl = dl_min;
	if (dl < linie + 48) dl = linie + 48;
	if (dl > 4 * dl_min) dl = 4 * dl_min;
	u32 kod = 1024 - (1024 * 256 + wzm / 2) / wzm; if (kod > 960) kod = 960;
	const unsigned short e[8][2] = { { 0x104, 1 }, { 0x340, (unsigned short)(dl >> 8) }, { 0x341, (unsigned short)(dl & 255) }, { 0x202, (unsigned short)(linie >> 8) },
		{ 0x203, (unsigned short)(linie & 255) }, { 0x204, (unsigned short)(kod >> 8) }, { 0x205, (unsigned short)(kod & 255) }, { 0x104, 0 } };
	if (zapisz(e, 8)) return 1;
	teraz_linie = linie; teraz_wzm = 256 * 1024 / (1024 - kod); teraz_dl = dl;
	return 0;
}
/*
 * The system stretches a background service's sleeps to tens of ms (timer coalescing) and lets it wait for a core; the frames then
 * overtook one another, 11 a second of the sensor's 24. A real-time thread is woken when it asks to be.
 */
static void drzemka(u32 us)
{
#ifndef TEST
	extern int mach_wait_until(u64);
	mach_wait_until(teraz() + (u64)us * 1000000ull / (na_ns(1000000000ull) / 1000000));
#else
	usleep(us);
#endif
}
static void na_czas(int tak)
{
#ifndef TEST
	extern unsigned int mach_thread_self(void); extern int thread_policy_set(unsigned int, unsigned int, int *, unsigned int);
	u64 na_ms = 1000000000000ull / (na_ns(1000000000ull) / 1000);	/* ticks in 1 ms */
	int pol[4] = { (int)(4 * na_ms), (int)(2 * na_ms), (int)(12 * na_ms), 1 }, zwykla[1] = { 1 };
	int w = tak ? thread_policy_set(mach_thread_self(), 2, pol, 4) : thread_policy_set(mach_thread_self(), 1, zwykla, 1);
	/* and the process's own background state and timer tier, which launchd gave it (TASK_BASE_QOS_POLICY, both tiers 0) */
	extern unsigned int mach_task_self_; extern int task_policy_set(unsigned int, unsigned int, int *, unsigned int), setpriority(int, unsigned int, int);
	int q[2] = { 0xff0001, 0xfe0001 }, w1 = task_policy_set(mach_task_self_, 8, q, 2), w2 = setpriority(4, 0, 0);
	if (w | w1 | w2) printf("  priorytet: blad %d %d %d\n", w, w1, w2);
#endif
}
/* frames go round NB buffers: the write master takes a new address at a frame's start and says when a frame is whole */
/*
 * /private/var/local/aparat-pasy: moving bars instead of the picture, ten frames to a period, so that a torn preview shows on a screenshot;
 * aparat-pasy-y: the same the other way, across the screen, so that one row of the panel tells which frame it shows
 */
static void wzor(unsigned char *cel, u32 nr, int os)
{
	static unsigned char b[2][SKOK]; for (int i = 0; i < 2 && os; i++) for (u32 x = 0; x < SKOK; x++) b[i][x] = x % 5 == 4 ? 0 : i ? 0x70 : 0x18;
	if (os) { for (u32 y = 0; y < 3000; y++) memcpy(cel + y * SKOK, b[(y + nr * 60) % 600 < 300], SKOK); return; }
	for (u32 x = 0; x < SKOK; x++) cel[x] = x % 5 == 4 ? 0 : (x + nr * 100) % 1000 < 500 ? 0x70 : 0x18;
	for (u32 y = 1; y < 3000; y++) memcpy(cel + y * SKOK, cel, SKOK);
}
/* A mark in the first, middle and last line of each buffer handed to the camera: a whole frame has written over all three. */
static u64 znak_pa(int b, int i) { u32 o = (i ? i == 1 ? 1500u : 2999u : 0u) * SKOK + 2048; return gdzie[(u32)b * NAKLATKE + o / CZASTKA] + o % CZASTKA; }
static void znacz(int b) { unsigned char z[64]; for (int i = 0; i < 64; i++) z[i] = (unsigned char)(0xa5 ^ i * 7); for (int i = 0; i < 3; i++) pam_pisz(znak_pa(b, i), z, 64); }
static u32 znaki(int b)
{
	unsigned char z[64]; u32 w = 0;
	for (int i = 0; i < 3; i++) { int j = 0; pam_czytaj(znak_pa(b, i), z, 64); while (j < 64 && z[j] == (unsigned char)(0xa5 ^ j * 7)) j++; w |= (u32)(j == 64) << i; }
	return w;
}
static int petla(void)
{
	u32 niepelne = 0, z_got = 0;
	int pasy = !access("/private/var/local/aparat-pasy-y", 0) ? 2 : !access("/private/var/local/aparat-pasy", 0);
	int czeka = -1, kol[2] = { 0, 0 }, nk = 0, bylo = 0; u32 zgub = 0, ust = W->ust_nr, ust_af = W->af_nr, bledy = 0, ns_linii = 1000000000u / 30 / dl_min; u64 start = teraz(), ostatnia = start, kop = 0, meldunek = start; u64 nr0 = W->nr;
	W->dl_min = dl_min;
	u64 poprz = start, najdl = 0, c_exp = 0, c_sen = 0, c_kop = 0; u32 n_exp = 0, n_petli = 0;
	for (;;) {
		u64 t = teraz(); if (t - poprz > najdl) najdl = t - poprz; poprz = t; n_petli++;
		if (sekundy ? na_ns(t - start) > sekundy * 1000000000ull : (t > W->bicie && na_ns(t - W->bicie) > 2000000000ull)) break;
		if (na_ns(t - ostatnia) > 1500000000ull) { printf("  klatki ustaly po %d\n", bylo); return 1; }
		u32 s0 = rd(IFE + 0x6c), s1 = rd(IFE + 0x70), b0 = rd(IFE + 0x205c), b1 = rd(IFE + 0x2060), b2 = rd(IFE + 0x2064), f = rd(cbp + 0x58) & ~0x600u;
		if (s0 | s1) { wr(IFE + 0x64, s0); wr(IFE + 0x68, s1); wr(IFE + 0x58, 1); }
		if (b0 | b1 | b2) { wr(IFE + 0x2050, b0); wr(IFE + 0x2054, b1); wr(IFE + 0x2058, b2); wr(IFE + 0x2068, 1); }
		if (f || zle_io) { printf("  smmu blad %x, adres %x\n", f, rd(cbp + 0x60)); return 1; }
		bledy |= s1 | b2;
		int gotowa = -1;
		/*
		 * An address is used one frame after the camera acknowledges it (bit 5): kol[0] is the buffer being written, kol[1] the one after.
		 * So at the end of a frame kol[0] is whole, and it is ours only if kol[1] is there; alone, it is written over by the next frame.
		 */
		if (b1 & 1) {
			u64 d = na_ns(t - ostatnia), chce = (u64)teraz_dl * ns_linii; if (bylo && d > chce * 3 / 4 && d < chce * 5 / 4) ns_linii = (u32)((ns_linii * 15ull + d / teraz_dl) / 16);
			ostatnia = t;
			if (nk == 2) {
				u32 z = znaki(kol[0]);
				if (z) { niepelne++; z_got = z; } else { gotowa = kol[0]; kol[0] = kol[1]; nk = 1; }
			}
		}
		if ((s0 & 0x20) && czeka >= 0) { if (nk == 2) { kol[0] = kol[1]; nk = 1; zgub++; } kol[nk++] = czeka; czeka = -1; }
		if (czeka < 0) for (int b = 0; b < NB; b++) if (b != gotowa && !(nk > 0 && b == kol[0]) && !(nk > 1 && b == kol[1])) {
			znacz(b); wr(IFE + 0x2214, IOVA + (u32)b * ODSTEP); wr(IFE + 0x4ac, 2); czeka = b; break; }
		if (gotowa >= 0) {
			u32 s = (W->najnowszy + 1) % AP_SLOTY; struct ap_klatka *k = &W->kl[s]; unsigned char *cel = (unsigned char *)W + AP_DANE + s * AP_SLOT;
			k->nr = 0; __sync_synchronize();
			for (u32 o = 0; o < SKOK * 3000; o += CZASTKA) { u32 n = SKOK * 3000 - o < CZASTKA ? SKOK * 3000 - o : CZASTKA; if (pam_czytaj(gdzie[(u32)gotowa * NAKLATKE + o / CZASTKA], cel + o, n)) return 1; }
			if (pasy) wzor(cel, (u32)W->nr + 1, pasy - 1);
			k->czas = t; k->linie = teraz_linie; k->wzm = teraz_wzm; k->dlugosc = teraz_dl; k->linia_ns = ns_linii;
			if (na_ns(t - af_czas) > (u64)(teraz_dl + teraz_linie) * ns_linii + 12000000ull) af_pewna = af_teraz;
			k->ostrosc = af_jest ? af_pewna + 1 : 0; __sync_synchronize();
			k->nr = ++W->nr; __sync_synchronize(); W->najnowszy = s; W->stan = 1; bylo++; kop += teraz() - t; if (teraz() - t > c_kop) c_kop = teraz() - t;
		}
		if (W->ust_nr != ust) { ust = W->ust_nr; u64 a = teraz(); if (ekspozycja(W->ust_linie, W->ust_wzm, W->ust_dl)) bledy |= 1u << 30; a = teraz() - a; n_exp++; if (a > c_exp) c_exp = a; }
		if (W->af_nr != ust_af) { ust_af = W->af_nr; if (af_jest) af_ustaw(W->af_poz); }
		if (na_ns(t - meldunek) > 10000000000ull) { meldunek = t; printf("  klatek %d, zgubione %u, bledy %x, linia %u ns, ekspozycja %u/%u, wzm %u, kopia %u us, przerwa %u us (sen %u, kopia %u, ekspozycja %u x%u), petli %u\n", bylo, zgub, bledy, ns_linii, teraz_linie, teraz_dl, teraz_wzm, bylo ? (u32)(na_ns(kop) / 1000 / (u32)bylo) : 0, (u32)(na_ns(najdl) / 1000), (u32)(na_ns(c_sen) / 1000), (u32)(na_ns(c_kop) / 1000), (u32)(na_ns(c_exp) / 1000), n_exp, n_petli); najdl = c_sen = c_kop = c_exp = 0; n_exp = n_petli = 0; fflush(0); }
		{ u64 a = teraz(); drzemka(2000); a = teraz() - a; if (a > c_sen) c_sen = a; }
	}
	u64 d = na_ns(teraz() - start) / 1000000;
	printf("  bufory: niepelne %u (%x)\n", niepelne, z_got);
	printf("STRUMIEN: %d klatek w %u ms, zgubione %u, bledy %x, linia %u ns, kopia sredni czas %u us, numery od %u\n", bylo, (u32)d, zgub, bledy, ns_linii, bylo ? (u32)(na_ns(kop) / 1000 / (u32)bylo) : 0, (u32)nr0 + 1);
	return bylo == 0;
}
static const u32 k_rcg[] = { 0xa064, 0x6028, 0xb034, 0xb010, 0xc170 }, k_br[] = { 0xb058, 0xb028, 0xb054, 0xb04c, 0x6040, 0x6044, 0xc18c };
static int klatka(const char *plik)
{
	int w = 1, p0 = 0, p4 = 0, g = 0, strumien = 0; u32 hf = rd(GCC + 0xb030), sf = rd(GCC + 0xb034);
	static const unsigned short on[1][2] = { { 0x100, 1 } }, off[1][2] = { { 0x100, 0 } };
	const unsigned short eksp[2][2] = { { 0x204, (unsigned short)(wzmocnienie >> 8) }, { 0x205, (unsigned short)(wzmocnienie & 255) } };
	KROK("k1 pamiec\n"); if (pamiec()) goto pam;
	KROK("k2 zegary\n");
	galaz(GCC + 0xb030, 1); galaz(GCC + 0xb034, 1);
	if (rcg_xo(CC + 0xc170)) goto zeg;
	galaz(CC + 0xc18c, 1);
	p0 = 1; if (pll(CC, 0x3e, 0x8000, 0x3100, "pll0")) { p0 = 0; goto zeg; }
	p4 = 1; if (pll(CC + 0x4000, 0x29, 0xaaaa, 0x100, "pll4")) { p4 = 0; goto zeg; }
	u32 gg = rd(CC + 0xb004); printf("  ife1 bylo %x\n", gg); if (!(gg & 1) || (gg & 2)) goto zeg;
	g = 1; wr(CC + 0xb004, gg & ~1u); if (czekaj(CC + 0xb004, 1u << 31, 1u << 31)) goto zeg;
	if (rcg(CC + 0xa064, 3u << 8 | 1) || rcg(CC + 0x6028, 2u << 8 | 3) || rcg(CC + 0xb034, 3u << 8 | 1) || rcg(CC + 0xb010, 6u << 8 | 1) || rcg(CC + 0xc170, 1u << 8 | 5)) goto zeg;
	if (galaz(CC + 0x6044, 1) || galaz(CC + 0x6040, 1) || galaz(CC + 0xb04c, 1) || galaz(CC + 0xb054, 1) || galaz(CC + 0xb028, 1)) goto zeg;
	galaz(CC + 0xb058, 1);
	KROK("k3 odbiornik\n"); phy(); if (csid()) goto zeg;
	KROK("k4 smmu\n"); if (smmu()) goto zeg;
	KROK("k5 ife\n"); if (ife()) goto zeg;
	csid_rdi();
	KROK("k6 czujnik, %d zapisow\n", tab_n); strumien = 1;
	if (zapisz((const void *)tab, tab_n) || zapisz(eksp, 2)) goto zeg;
	usleep(5000); if (zapisz(on, 1)) goto zeg;
	if (!plik) {
		KROK("k7 strumien\n");
		for (u32 i = 0; i < 3; i++) wr(IFE + 0x2050 + 4 * i, ~0u);
		wr(IFE + 0x2068, 1); wr(IFE + 0x2208, 3);
		af_start(); na_czas(1); w = petla(); na_czas(0); af_stop(); liczniki("koniec strumienia"); W->stan = w ? 2 : 0;
		goto zeg;
	}
	for (int i = 0; i < 4; i++) { usleep(100000); printf("  klatek czujnika %d\n", czytaj(0x1a, 5, 1)); }
	liczniki("strumien");
	KROK("k7 klatka do pamieci\n");
	for (u32 i = 0; i < 3; i++) wr(IFE + 0x2050 + 4 * i, ~0u);
	wr(IFE + 0x2068, 1); wr(IFE + 0x2214, IOVA); wr(IFE + 0x2208, 3); wr(IFE + 0x4ac, 2);
	for (int i = 0; i < 200; i++) { usleep(5000); if (rd(IFE + 0x2060) & 1) { w = 0; break; } if (rd(cbp + 0x58) & ~0x600u) break; }
	liczniki(w ? "BRAK KLATKI" : "KLATKA GOTOWA");
zeg:
	KROK("k8 zatrzymuje\n");
	if (g && (rd(CC + 0xb004) >> 31) && !(rd(CC + 0xb028) >> 31) && !(rd(CC + 0xb04c) >> 31)) {
		wr(IFE + 0x2208, 0); wr(IFE + 0x4ac, 2); wr(CSID + 0x308, 2); wr(CSID + 0x300, rd(CSID + 0x300) & ~(1u << 31)); usleep(50000);
		if (strumien) zapisz(off, 1);
		usleep(50000);
		if (smr >= 0) { wr(IFE + 0x64, ~0u); wr(IFE + 0x58, 1); wr(IFE + 0x5c, 1u << 31); wr(IFE + 0x18, 0x3f9f); czekaj(IFE + 0x6c, 1u << 31, 1u << 31); wr(IFE + 0x5c, 0); }
	}
	if (smr >= 0) { wr(SMMU + 0x800 + 4 * (u32)smr, 0); wr(SMMU + 0x70, 0); czekaj(SMMU + 0x74, 1, 0); wr(cbp, 0); u32 ps = rd(SMMU + 0x24) >> 31 ? 0x10000 : 0x1000, np = 1u << ((rd(SMMU + 0x24) >> 28 & 7) + 1); wr(SMMU + ps + 4 * ((cbp - SMMU) / ps - np), 0); }
	for (u32 i = 0; i < 5; i++) if (rcg(CC + k_rcg[i], 0)) w |= 2;
	for (u32 i = 0; i < 7; i++) wr(CC + k_br[i], rd(CC + k_br[i]) & ~1u);
	usleep(100);
	if (g) { wr(CC + 0xb004, rd(CC + 0xb004) | 1); if (czekaj(CC + 0xb004, 1u << 31, 0)) w |= 2; }
	if (p4) pll_stop(CC + 0x4000);
	if (p0) pll_stop(CC);
	wr(GCC + 0xb030, hf); wr(GCC + 0xb034, sf);
	if (!(w & 1) && plik) { KROK("k9 zapis pliku\n"); w |= zapisz_plik(plik); }
pam:
	if (w & 2) { printf("  zegary nie wrocily, pamiec zostaje przydzielona\n"); return w; }
	oddaj(); smr = -1;
	return w;
}

static int id(const char *plik)
{
	static const u32 o[3] = { 0, 8, 4 }, v[3] = { 2856, 7, 1 };	/* L17: the DT minimum, HPM, enable last */
	int wynik = 1, numer = -1, dom = 0;
	u32 ahb = rd(GCC + 0xb008), xo = rd(GCC + 0xb044), gdsc = 0;
	stan();
	if (rd(pin[P_RESET] + 4) & 2 || rd(pin[P_VDIG] + 4) & 2 || rd(pin[P_VAF] + 4) & 2 || zle_io) { printf("piny zajete, nic nie zmieniam\n"); return 1; }
	for (int i = 0; i < PN; i++) { pin_cfg[i] = rd(pin[i]); pin_io[i] = rd(pin[i] + 4); }
	KROK("1 piny w dol\n");
	wyjscie(P_RESET, 0); wyjscie(P_VDIG, 0);
	KROK("2 szyna L17 2856 mV\n");	/* VANA = S5, always on for the audio codec */
	if (szyna("ldoa17", 3, o, v)) { printf("  odmowa\n"); goto koniec; }
	usleep(1000);
	KROK("3 vdig, vio\n");
	wyjscie(P_VDIG, 1); usleep(1000); wyjscie(P_VIO, 1); wyjscie(P_VAF, 1); usleep(1000);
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
	if (!wynik && (plik || W)) wynik = klatka(plik);
koniec:
	KROK("9 wylaczam\n");
	wyjscie(P_RESET, 0); usleep(2000);
	if (dom) {
		if (rd(CC + 0xc1bc) >> 31) { static const u32 g[] = { 0x503c, 0xc120, 0xc1c8, 0xc168 }; for (int i = 0; i < 4; i++) wr(CC + g[i], rd(CC + g[i]) & ~1u); usleep(100); }
		if (gdsc & 1) { wr(CC + 0xc1bc, rd(CC + 0xc1bc) | 1); if (czekaj(CC + 0xc1bc, 1u << 31, 0)) wynik |= 2; }
	}
	wr(GCC + 0xb044, xo); wr(GCC + 0xb008, ahb);
	static const int kol[PN] = { P_MCLK, P_SDA, P_SCL, P_VAF, P_VIO, P_VDIG, P_RESET };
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
		return id(0);
	}
	if (argc >= 4 && argc <= 6 && !strcmp(argv[1], "klatka")) {
		int t = open(argv[2], 0); long n = t < 0 ? -1 : read(t, tab, sizeof(tab)); if (t >= 0) close(t);
		if (argc > 4) wzmocnienie = atoi(argv[4]);
		if (argc > 5) ustalenie = atoi(argv[5]);
		if (n < 400 || (n & 3) || n == sizeof(tab) || wzmocnienie < 0 || wzmocnienie > 960 || ustalenie < 1 || ustalenie > 255) { printf("zla tablica albo liczby\n"); return 1; }
		tab_n = (int)(n / 4);
		for (int i = 0; i < tab_n; i++) if (tab[i][0] == 0x100) { printf("tablica nie moze wlaczac strumienia\n"); return 1; }
		for (int i = 1; i < 16; i++) if (i != 9) signal(i, (void *)1);
		return id(argv[3]);
	}
	if (argc >= 3 && ((argc == 4 && !strcmp(argv[1], "strumien")) || (argc == 3 && !strcmp(argv[1], "usluga")))) {
		int t = open(argv[2], 0); long n = t < 0 ? -1 : read(t, tab, sizeof(tab)); if (t >= 0) close(t);
		if (n < 400 || (n & 3) || n == sizeof(tab) || !(W = wspolna())) { printf("zla tablica albo brak pamieci wspolnej\n"); return 1; }
		tab_n = (int)(n / 4); u32 l = 0, lk = 0, g = 0;
		for (int i = 0; i < tab_n; i++) {
			u32 a = tab[i][0], v = tab[i][1] & 255;
			if (a == 0x100) { printf("tablica nie moze wlaczac strumienia\n"); return 1; }
			if (a == 0x340) l = v << 8 | (l & 255); if (a == 0x341) l = (l & 0xff00) | v; if (a == 0x202) lk = v << 8 | (lk & 255); if (a == 0x203) lk = (lk & 0xff00) | v;
			if (a == 0x204) g = v << 8 | (g & 255); if (a == 0x205) g = (g & 0xff00) | v;
		}
		if (l < 3000 || l > 16000) { printf("zla dlugosc klatki %u\n", l); return 1; }
		dl_min = teraz_dl = l; teraz_linie = lk; wzmocnienie = 512; teraz_wzm = 512; (void)g;
		W->magia = AP_MAGIA; bufory = NB;
		for (int i = 1; i < 16; i++) if (i != 9) signal(i, (void *)1);
		if ((S = trwala(sizeof(*S))) && pamiec()) oddaj();
		fflush(0);
		if (argc == 4) { sekundy = (u32)atoi(argv[3]); if (!sekundy || sekundy > 120) sekundy = 5; return id(0); }
		for (int zle = 0, kl = 0;;) {
			if (W->klient != kl) limit_klienta(kl = W->klient);
			u64 t = teraz();
			if (W->bicie && (W->bicie >= t || na_ns(t - W->bicie) < 1000000000ull)) {
				u64 nr = W->nr; int w = id(0); W->stan = w ? 2 : 0;
				if (w & 6) { printf("stan sprzetu niepewny, koncze\n"); fflush(0); for (;;) usleep(1000000); }
				zle = w && W->nr == nr ? zle + 1 : 0; if (zle >= 3) { printf("trzy nieudane starty, przerwa 60 s\n"); fflush(0); for (int i = 0; i < 60; i++) usleep(1000000); zle = 0; }
			}
			usleep(30000);
		}
	}
	stan(); return 0;
}
