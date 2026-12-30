/*
 * Latarka Mi 9 (PM8150L, SID 5, 0xd300, układ flash-led-v2): dwie diody, kanały 0 i 1.
 *   cepheus-latarka                    sam odczyt rejestrów
 *   cepheus-latarka MA SEKUNDY MASKA   świeci; MA 13-125 na diodę, SEKUNDY 1-10, MASKA 1, 2 lub 3; na końcu gasi
 *   cepheus-latarka usluga             pod launchd: czyta poziomy 0-1000 z kolejki latarka.fifo (pisze SpringBoard, szybkie-shadery/latarka.h)
 *                                      i świeci obiema; gasi sama przy usterce, alarmie ciepła PM8150L, baterii od 45 C i po 10 minutach
 * Zapisuje wyłącznie rejestry z listy wolno(). Kolejność i wartości jak rmx1931_torch.c i leds-qpnp-flash-v2.c;
 * ires 12,5 mA. Dostęp do SPMI jak w cepheus-battery.c.
 */
typedef unsigned int u32; typedef unsigned long long u64; typedef long ssz;
extern int open(const char *, int, ...);
extern ssz pread(int, void *, unsigned long, long long);
extern ssz pwrite(int, const void *, unsigned long, long long);
extern int printf(const char *, ...);
static int fd;
static u32 rd(u64 pa) { u32 v = 0xdeadbeef; pread(fd, &v, 4, (long long)pa); return v; }
static void wr(u64 pa, u32 v) { pwrite(fd, &v, 4, (long long)pa); }
static int kanal(u32 ppid)
{
	for (u32 i = 0; i < 512; i++) {
		u32 m = rd(0x0c440900 + 4 * i);
		if (m && ((m >> 8) & 0xfff) == ppid && (rd(0x0c40a700 + 4 * i) & 7) == 0)
			return (int)i;
	}
	return -1;
}
static int czytaj(int ap, u32 reg)
{
	u64 b = 0x0e600000 + 0x80 * (u64)ap;
	u32 cmd = (1u << 27) | (reg << 4) | 1u;
	if (ap < 0) return -1;
	for (int t = 0; t < 200; t++) {
		wr(b, cmd);
		for (int k = 0; k < 50; k++) {
			u32 st = rd(b + 8);
			if (!(st & 1)) continue;
			u32 d = rd(b + 0x18);
			if ((st & 0xe) || rd(b) != cmd) break;
			return (int)(d & 0xffff);
		}
	}
	return -1;
}
static int pewny(int ap, u32 reg)
{
	for (int t = 0; t < 20; t++) {
		int a = czytaj(ap, reg);
		if (a >= 0 && a == czytaj(ap, reg)) return a;
	}
	return -1;
}
extern int usleep(u32), atoi(const char *);
extern void *signal(int, void *);
extern long read(int, void *, unsigned long);
extern int mkfifo(const char *, unsigned short), chmod(const char *, unsigned short), unlink(const char *), close(int), poll(void *, u32, int), fflush(void *);
extern long time(long *);
static int ap;
static int wolno(u32 r) { return r == 0x40 || r == 0x41 || r == 0x43 || r == 0x44 || r == 0x46 || r == 0x47 || r == 0x49 || r == 0x4a || r == 0x4c; }
static int bajt(u32 r) { int x = pewny(ap, r); return x < 0 ? -1 : x & 255; }
static int pisz(u32 r, u32 v)
{
	u64 c = 0x0c600000 + 0x10000 * (u64)ap;
	if (ap < 0 || !wolno(r)) return -1;
	/* kanał należy nadal do 0x5d3? */
	if (((rd(0x0c440900 + 4 * ap) >> 8) & 0xfff) != 0x5d3) return -5;
	for (int t = 0; t < 5; t++) {
		wr(c + 0x10, v); wr(c, r << 4);
		for (int k = 0; k < 1000; k++) if (rd(c + 8) & 1) break;
		if (bajt(r) == (int)v) return 0;
	}
	return -3;
}
static int maska(u32 r, u32 m, u32 v) { int x = bajt(r); return x < 0 ? -2 : pisz(r, ((u32)x & ~m) | v); }
static int zgas(void)
{
	int e = 0;
	for (int t = 0; t < 3; t++) { e = maska(0x4c, 3, 0); e |= maska(0x43, 0x7f, 0); e |= maska(0x44, 0x7f, 0); e |= pisz(0x46, 0); if (!e) break; }
	return e;
}
static void stan(const char *n)
{
	static const unsigned char R[] = { 4,5,8,9,0x10,0x40,0x41,0x43,0x44,0x46,0x47,0x49,0x4a,0x4c,0x4d,0x4e,0x50,0x51,0x52,0x76 };
	printf("%s:", n);
	for (unsigned i = 0; i < sizeof R; i++) printf(" %02x=%02x", R[i], bajt(R[i]) & 0xffff);
	printf("\n");
}
static int swiec(int ma, int m)
{
	u32 kod = (u32)(ma * 10 / 125) - 1; int e = 0;	/* co 12,5 mA */
	for (int k = 0; k < 2; k++) if (m >> k & 1) {
		e |= maska(0x49 + k, 7, 0); e |= maska(0x47, 3u << 2 * k, 0);
		e |= maska(0x43 + k, 0x7f, kod); e |= pisz(0x40 + k, 0x13);
	}
	if (!e) e |= pisz(0x46, 0x80);
	if (!e) e |= maska(0x4c, 3, (u32)m);
	return e;
}
static int zle(void) { int f = bajt(0x10), g = bajt(9); return f < 0 || g < 0 ? 1 : (f & 1) || (g & 0x17) ? 0x1000 | f << 8 | g : 0; }
#define KOL "/private/var/local/latarka.fifo"
#define ZGAS "/private/var/local/latarka.zgas"
static volatile int koniec; static void stop(int s) { (void)s; koniec = 1; }
static int usluga(void)
{
	struct { int fd; short ev, rev; } p; int alarm = kanal(0x424), bat = kanal(0x242), ma = 0; long od = 0; char b[64];
	signal(15, (void *)stop); signal(2, (void *)stop); signal(13, (void *)1);
	unlink(KOL); unlink(ZGAS); if (mkfifo(KOL, 0622)) return 1; chmod(KOL, 0622);
	p.fd = open(KOL, 2); p.ev = 1; if (p.fd < 0) return 1;	/* O_RDWR: kolejka nigdy się nie kończy */
	zgas(); printf("%ld gotowa, alarm ciepla %d, bateria %d\n", time(0), alarm, bat); fflush(0);
	while (!koniec) {
		p.rev = 0; int r = poll(&p, 1, ma ? 200 : -1);
		if (r > 0) {
			long n = read(p.fd, b, sizeof(b) - 1); if (n <= 0) continue;
			int i = (int)n - 1, v = 0; b[n] = 0; if (b[i] != '\n') continue;
			while (i > 0 && b[i - 1] != '\n') i--;
			v = atoi(b + i); v = v < 0 ? 0 : v > 1000 ? 1000 : v; int nowe = v ? 13 + 112 * v / 1000 : 0, e;
			if (!v) e = zgas(); else { if (!ma) { od = time(0); unlink(ZGAS); } e = swiec(nowe, 3); }
			printf("%ld poziom %d, %d mA na diode, wynik %d\n", time(0), v, nowe, e); fflush(0); ma = nowe; if (!e || !v) continue;
		} else if (!ma) continue;
		int f = zle(), t = alarm < 0 ? -1 : pewny(alarm, 8), c = bat < 0 ? -1 : pewny(bat, 0x88);
		int cieplo = t < 0 || (t >> 4 & 7) || (t & 3), goraca = c >= 0 && (c & 255) >= 45 && (c & 255) < 128, dlugo = time(0) - od > 600;
		if (!f && !cieplo && !goraca && !dlugo) continue;
		int e = zgas(); ma = 0; close(open(ZGAS, 0x201, 0644));
		printf("%ld zgaszona: usterka %x, alarm %x, bateria %x, czas %d; wynik %d\n", time(0), f, t, c, dlugo, e); fflush(0);
	}
	zgas(); return 0;
}
int main(int argc, char **argv)
{
	fd = open("/dev/pmem", 2);
	if (fd < 0) { printf("brak dostepu do pamieci\n"); return 1; }
	ap = kanal(0x5d3);
	if (ap < 0) { printf("uklad latarki nie jest nasz\n"); return 1; }
	printf("kanal SPMI %d\n", ap);
	if (bajt(4) != 0x18 || bajt(5) < 4) { printf("inny uklad: typ %x/%x\n", bajt(4), bajt(5)); return 1; }
	if (argc == 2 && argv[1][0] == 'u') return usluga();
	stan("teraz");
	printf("alarm ciepla %x, bateria %d C\n", pewny(kanal(0x424), 8), pewny(kanal(0x242), 0x88) & 255);
	if (argc != 4) return 0;
	int ma = atoi(argv[1]), s = atoi(argv[2]), m = atoi(argv[3]);
	if (ma < 13 || ma > 125 || s < 1 || s > 10 || m < 1 || m > 3) { printf("poza limitem\n"); return 1; }
	for (int i = 1; i < 16; i++) if (i != 9) signal(i, (void *)1);
	int e = swiec(ma, m);
	if (!e) stan("swieci");
	for (int t = 0; !e && t < s * 10; t++) {
		usleep(100000);
		int f = bajt(0x10), g = bajt(9);
		if (f < 0 || g < 0 || (f & 1) || (g & 0x17)) { printf("usterka: %x %x po %d ms\n", f, g, t * 100); break; }
	}
	int z = zgas();
	stan("po");
	printf("zapis %d, gaszenie %d\n", e, z);
	return e || z;
}
