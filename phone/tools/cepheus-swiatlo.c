/*
 * Czujnik światła Xiaomi Mi 9 (AMS TCS3701, I2C 0x39) czytany z procesora głównego, bez uruchamiania układu czujników (SLPI).
 * Szyna to dwa piny SLPI TLMM (0x02b40000 + 0x1000*pin: CTL +0, IO +4), sterowane ręcznie. Domeny lcx i lmx muszą mieć głos RPMh, inaczej odczyt zawiesza telefon.
 *   swiatlo tz      głos na zasilanie, potem odczyt przez TrustZone (odmowa = kod błędu, nie awaria)
 *   swiatlo piny    jak wyżej + bezpośredni odczyt 14 pinów (tylko odczyt)
 *   swiatlo szukaj  adres 0x39 na czterech parach pinów
 *   swiatlo czytaj [SDA SCL]  kanały clear/red/green/blue co 0,2 s
 *   swiatlo koniec  zdejmuje głosy
 */
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64; typedef long ssz;
extern int open(const char *, int, ...), ioctl(int, unsigned long, ...), printf(const char *, ...), fflush(void *), usleep(u32);
extern ssz pread(int, void *, unsigned long, long long), pwrite(int, const void *, unsigned long, long long);
static int fd;
static u32 rd(u64 pa) { u32 v = 0xdeadbeef; pread(fd, &v, 4, (long long)pa); return v; }
static void wr(u64 pa, u32 v) { pwrite(fd, &v, 4, (long long)pa); }
#define MOW(...) do { printf(__VA_ARGS__); fflush(0); } while (0)
struct smc { u64 x[8]; }; struct rpmh { char res[16]; u32 n, off[4], val[4]; };
#define IOC(d, n, t) ((unsigned long)(d) | (sizeof(t) & 0x1fff) << 16 | 'P' << 8 | (n))
#define SMC  IOC(0xc0000000u, 3, struct smc)
#define RPMH IOC(0x80000000u, 5, struct rpmh)
static int rowne(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
/* najwyższy poziom domeny ARC z tabeli cmd-db; -1 = nie ma takiej */
static int najwyzszy(const char *id)
{
	u64 db = rd(0x0c3f000c), dane = db + 144;
	if (rd(db + 4) != 0x0c0330db) return -1;
	for (u32 r = 0; r < 8; r++) {
		u32 a = rd(db + 8 + 16 * r), b = rd(db + 12 + 16 * r);
		for (u32 e = 0; e < b >> 16; e++) {
			u64 w = dane + (a >> 16) + 24 * e; char n[9]; for (int i = 0; i < 8; i++) n[i] = (char)(rd(w + (i & ~3)) >> 8 * (i & 3)); n[8] = 0;
			if (!rowne(n, id)) continue;
			u32 k = rd(w + 20); int t = 0; u64 x = dane + (b & 0xffff) + (k >> 16);
			for (u32 i = 0; i < (k & 0xffff) / 2; i++) if (rd(x + 2 * (i & ~1u)) >> 16 * (i & 1) & 0xffff) t = (int)i;
			return t;
		}
	}
	return -1;
}
static int glos(const char *id, int p)
{
	struct rpmh r = { { 0 }, 1, { 0 }, { (u32)p, 0, 0, 0 } }; for (int i = 0; id[i] && i < 15; i++) r.res[i] = id[i];
	int e = -1; for (int i = 0; i < 20 && e; i++) { e = ioctl(fd, RPMH, &r); if (e) usleep(3000); }
	MOW("glos %s = %d -> %s\n", id, p, e ? "BLAD" : "ok"); return e;
}
static int zasil(void)
{
	int a = najwyzszy("lmx.lvl"), b = najwyzszy("lcx.lvl"); if (a < 1 || b < 1) { MOW("brak domen lmx/lcx w cmd-db (%d %d)\n", a, b); return -1; }
	if (glos("lmx.lvl", a) || glos("lcx.lvl", b)) return -1;
	usleep(5000); return 0;
}
static long long tz(u32 f, u64 arg, u64 *w) { struct smc s = { { 0x42000000u | f, 1, arg } }; if (ioctl(fd, SMC, &s)) return -9999; *w = s.x[1]; return (long long)s.x[0]; }
#define T 0x02b40000ull
#define CTL(p) (T + 0x1000ull * (u32)(p))
static int sda, scl, przerwa = 5;
static void linia(int p, int puszczona) { wr(CTL(p), puszczona ? 0 : 1u << 9); if (przerwa) usleep((u32)przerwa); }	/* funkcja gpio, bez podciągania; w IO stoi 0, więc OE ściąga do masy */
static int stan(int p) { return (int)(rd(CTL(p) + 4) & 1); }
static void poczatek(void) { linia(sda, 1); linia(scl, 1); linia(sda, 0); linia(scl, 0); }
static void stop(void) { linia(sda, 0); linia(scl, 1); linia(sda, 1); }
static int nadaj(u8 b) { for (int i = 7; i >= 0; i--) { linia(sda, b >> i & 1); linia(scl, 1); linia(scl, 0); } linia(sda, 1); linia(scl, 1); int a = !stan(sda); linia(scl, 0); return a; }
static u8 odbierz(int ack) { u8 b = 0; linia(sda, 1); for (int i = 0; i < 8; i++) { linia(scl, 1); b = (u8)(b << 1 | stan(sda)); linia(scl, 0); } linia(sda, !ack); linia(scl, 1); linia(scl, 0); linia(sda, 1); return b; }
#define ADR 0x39
static int zapisz(u8 r, u8 v) { poczatek(); int ok = nadaj(ADR << 1) && nadaj(r) && nadaj(v); stop(); return ok ? 0 : -1; }
static int czytaj(u8 r, u8 *b, int n)
{
	poczatek(); int ok = nadaj(ADR << 1) && nadaj(r); if (!ok) { stop(); return -1; }
	poczatek(); if (!nadaj(ADR << 1 | 1)) { stop(); return -1; }
	for (int i = 0; i < n; i++) b[i] = odbierz(i < n - 1); stop(); return 0;
}
static int para(int d, int c) { sda = d; scl = c; wr(CTL(d) + 4, 0); wr(CTL(c) + 4, 0); linia(d, 1); linia(c, 1); usleep(200); return stan(d) && stan(c); }
static int liczba(const char *s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
static const u8 PARY[4][2] = { { 0, 1 }, { 2, 3 }, { 6, 7 }, { 8, 9 } };
int main(int c, char **v)
{
	const char *co = c > 1 ? v[1] : "";
	if ((fd = open("/dev/pmem", 2)) < 0) { MOW("brak /dev/pmem\n"); return 1; }
	if (rowne(co, "koniec")) { glos("lcx.lvl", 0); glos("lmx.lvl", 0); return 0; }
	if (!rowne(co, "tz") && !rowne(co, "piny") && !rowne(co, "szukaj") && !rowne(co, "czytaj")) { MOW("swiatlo tz | piny | szukaj | czytaj [SDA SCL] | koniec\n"); return 2; }
	if (zasil()) return 1;
	if (rowne(co, "tz")) {
		u64 w = 0; long long e = tz(0x601, 0x02000501, &w); MOW("TrustZone zna odczyt rejestru: kod %lld, wynik %llu\n", e, w);
		MOW("pytam TrustZone o pin 0...\n"); w = 0; e = tz(0x501, CTL(0), &w); MOW("kod %lld, wartosc 0x%llx\n", e, w); return 0;
	}
	if (rowne(co, "piny")) { for (int p = 0; p < 14; p++) { MOW("pin %2d: ", p); u32 a = rd(CTL(p)); MOW("CTL 0x%08x ", a); a = rd(CTL(p) + 4); MOW("IO 0x%x\n", a); } return 0; }
	if (rowne(co, "szukaj")) {
		for (int i = 0; i < 4; i++) {
			int d = PARY[i][0], k = PARY[i][1]; u32 ad = rd(CTL(d)), ak = rd(CTL(k)); u8 id = 0; int h = para(d, k);
			MOW("piny %d/%d: spoczynek %s", d, k, h ? "wysoki" : "niski (brak zasilania podciagania?)"); if (h) { int e = czytaj(0x92, &id, 1); MOW(", 0x39 %s, id 0x%02x", e ? "milczy" : "ODPOWIADA", id); }
			MOW("\n"); wr(CTL(d), ad); wr(CTL(k), ak);
		}
		return 0;
	}
	if (!para(c > 3 ? liczba(v[2]) : 6, c > 3 ? liczba(v[3]) : 7)) { MOW("szyna w stanie niskim\n"); return 1; }
	u8 b[9]; if (czytaj(0x92, b, 1)) { MOW("czujnik milczy\n"); return 1; } MOW("id 0x%02x\n", b[0]); if (b[0] != 0x18) return 1;
	zapisz(0x80, 0); zapisz(0x81, 29); zapisz(0xca, 599 & 255); zapisz(0xcb, 599 >> 8); zapisz(0xaa, 9); zapisz(0x80, 1); usleep(1000); zapisz(0x80, 3);	/* 50 ms, wzmocnienie 256x */
	for (int i = 0; i < 25; i++) { usleep(200000); if (czytaj(0x94, b, 9)) { MOW("brak odpowiedzi\n"); continue; } MOW("status %02x clear %5d red %5d green %5d blue %5d\n", b[0], b[1] | b[2] << 8, b[3] | b[4] << 8, b[5] | b[6] << 8, b[7] | b[8] << 8); }
	zapisz(0x80, 0); return 0;
}
