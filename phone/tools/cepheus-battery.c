/*
 * Prawdziwy stan baterii Xiaomi Mi 9 z miernika PM8150B, na działającym iOS.
 * Stan i "r": tylko odczyty. "laduj": strażnik limitu poboru z kabla, zapisuje WYŁĄCZNIE
 * rejestr 0x1370 (USBIN_CURRENT_LIMIT_CFG), wartości 500-1600 mA; prądu baterii, napięcia
 * i zabezpieczeń nie rusza. Plik /private/var/local/bez-ladowania cofa do 500 mA i kończy strażnika.
 * Odczyt: polecenie EXT_READL w obszarze obserwatora SPMI (jak sweet_spmi.c).
 * Sterownik przycisków w jądrze używa tego samego układu, więc odpowiedź liczy się
 * tylko wtedy, gdy przed i po odczycie danych w rejestrze stoi nadal nasze polecenie.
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
/* dwa bajty od rejestru reg; -1 = nie udało się */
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
/* wartość potwierdzona dwoma zgodnymi odczytami */
static int pewny(int ap, u32 reg)
{
	for (int t = 0; t < 20; t++) {
		int a = czytaj(ap, reg);
		if (a >= 0 && a == czytaj(ap, reg)) return a;
	}
	return -1;
}
extern int close(int), dup2(int, int), fork(void), setsid(void), usleep(u32), access(const char *, int), flock(int, int), fflush(void *);
extern long time(long *);
#define STOP "/private/var/local/bez-ladowania"
#define LOG  "/private/var/local/ladowanie.log"
#define MIN_ICL 10	/* 500 mA, wartość z bootloadera */
#define MAX_ICL 32	/* 1600 mA, DCP_CURRENT_UA Mi 9 w Androidzie */
/* zapis limitu i sprawdzenie, że się przyjął; kanał zapisu jak w shim/spmi.c */
static int limit(int usb, u32 v)
{
	u64 c = 0x0c600000 + 0x10000 * (u64)usb;
	if (usb < 0 || v < MIN_ICL || v > MAX_ICL) return -1;
	wr(c + 0x10, v);
	wr(c, 0x70u << 4);			/* EXT_WRITEL, jeden bajt */
	for (int k = 0; k < 1000; k++) {
		u32 st = rd(c + 8);
		if (!(st & 1)) continue;
		if (st & 0xe) return -2;
		int x = pewny(usb, 0x70);
		return x >= 0 && (u32)(x & 255) == v ? 0 : -3;
	}
	return -4;
}
/* Ile wolno: ładowarka sieciowa 1600, port USB-C 3 A 1600, 1,5 A 1500, reszta 500 mA */
static u32 ile(int usb, int typec, int chg, int *port, int *rp, int *temp)
{
	int pl = pewny(usb, 0x10), ap = pewny(usb, 7);
	*rp = pewny(typec, 6); *temp = pewny(chg, 0x0d);
	*port = ap < 0 ? -1 : ap >> 8;
	if (pl < 0 || !(pl & 16) || ap < 0 || !(ap & 1) || *temp < 0 || (*temp & 0x3f)) return MIN_ICL;
	if (*port == 0x08) return MAX_ICL;
	if (*rp < 0) return MIN_ICL;
	if ((*rp & 0x7f) == 0x02) return MAX_ICL;
	if ((*rp & 0x7f) == 0x04) return 30;
	return MIN_ICL;
}
static int straz(int usluga)	/* usluga: pod launchd, bez odłączania się w tło */
{
	int l = open(LOG, 0x20a, 0644);		/* O_RDWR | O_CREAT | O_APPEND */
	if (l < 0 || flock(l, 6)) { printf("straznik juz dziala albo brak pliku logu\n"); return 1; }
	int usb = kanal(0x213), typec = kanal(0x215), chg = kanal(0x210), port, rp, temp;
	int id = pewny(usb, 4), p = limit(usb, MIN_ICL);
	printf("kanaly %d %d %d, uklad %04x, zapis probny 500 mA: %d\n", usb, typec, chg, id, p);
	if (p || usb < 0 || typec < 0 || chg < 0) return 1;
	fflush(0);
	if (!usluga) { if (fork()) return 0; setsid(); }
	dup2(l, 1); dup2(l, 2); close(0);
	for (u32 jest = 0;;) {
		int stop = access(STOP, 0) == 0;
		u32 v = stop ? MIN_ICL : ile(usb, typec, chg, &port, &rp, &temp);
		if (v != jest) {
			int e = limit(usb, v);
			printf("%ld limit %d mA (port %02x, USB-C %02x, temperatura %02x): %d\n", time(0), (int)v * 50, port, rp & 0xff, temp & 0xff, e);
			fflush(0);
			jest = e ? 0 : v;
		}
		if (stop && !usluga) return 0;
		usleep(500000);
	}
}
int main(int argc, char **argv)
{
	static const char *faza[] = { "wstrzymane", "wstepna (trickle)", "wstepna",
		"pelna moc", "koncowka", "zakonczone", "pauza", "wylaczone" };
	fd = open("/dev/pmem", 2);
	if (fd < 0) { printf("brak /dev/pmem\n"); return 1; }
	int soc = kanal(0x240), info = kanal(0x241), chg = kanal(0x210), usb = kanal(0x213);
	int id1 = pewny(soc, 4), id2 = pewny(info, 4);
	if (id1 != 0x100d || id2 != 0x110d) { printf("to nie miernik: %x %x\n", id1, id2); return 1; }
	if (argc > 1 && argv[1][0] == 'r') {	/* wszystkie ustawienia ładowania, tylko odczyt */
		static const unsigned short rej[] = { 0x1006, 0x1007, 0x100d, 0x1042, 0x1050, 0x1051, 0x1061, 0x1070, 0x1090,
			0x1094, 0x1096, 0x1098, 0x109a, 0x10a0, 0x10a2, 0x1107, 0x110a, 0x1206, 0x1210, 0x1306, 0x1308, 0x130b,
			0x1310, 0x1340, 0x1342, 0x1360, 0x1362, 0x1365, 0x1366, 0x1370, 0x1380, 0x1504, 0x1506, 0x1606, 0x1651, 0x1653, 0x1670 };
		for (unsigned k = 0; k < sizeof(rej) / 2; k++) {
			int x = pewny(kanal(0x200 | rej[k] >> 8), rej[k] & 255);
			printf("%04x: %02x %02x\n", rej[k], x < 0 ? 0xee : x & 255, x < 0 ? 0xee : x >> 8 & 255);
		}
		return 0;
	}
	if (argc > 1 && argv[1][0] == 'l') return straz(argc > 2);
	int r = pewny(soc, 9), got = pewny(soc, 0x10), v = -1, i = 0, ok = 0;
	for (int t = 0; t < 30 && !ok; t++) {
		v = czytaj(info, 0xa0); i = czytaj(info, 0xa2);
		ok = v >= 0 && i >= 0 && v == czytaj(info, 0xa6) && i == czytaj(info, 0xa8);
	}
	int f = pewny(chg, 6), u = pewny(usb, 0x10), raw = r & 255;
	if (r < 0 || raw != r >> 8) { printf("procent: kopie sie roznia (%x)\n", r); return 1; }
	int p = raw == 255 ? 100 : raw == 0 ? 0 : ((raw - 1) * 98 + 126) / 253 + 1;
	int ma = -(int)((long long)(short)i * 488281 / 1000000);
	printf("bateria %d%% (surowe %d/255%s), ", p, raw, got >= 0 && (got & 2) ? "" : ", miernik niegotowy");
	if (ok) printf("%d mV, prad %d mA (%s), ", (int)((long long)v * 122070 / 1000000), ma, ma > 0 ? "laduje sie" : "ubywa");
	else printf("napiecie i prad: kopie sie roznia, ");
	printf("kabel: %s, ladowanie: %s\n", u < 0 ? "?" : (u & 16) ? "jest" : "brak", f < 0 ? "?" : faza[f & 7]);
	int dc = kanal(0x211), lim = pewny(dc, 7), wej = pewny(usb, 0x70), typ = pewny(usb, 8), op = pewny(usb, 0x66), nad = pewny(usb, 0x42);
	printf("limit z kabla: teraz %d mA, po badaniu %d mA, ustawiony %d mA; port %02x, opcje %02x, nadpisanie %02x\n",
	    (lim & 255) * 50, (lim >> 8) * 50, (wej & 255) * 50, typ & 255, op & 255, nad & 255);
	return 0;
}
