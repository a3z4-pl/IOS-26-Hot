/*
 * Prawdziwy stan baterii Xiaomi Mi 9 z miernika PM8150B, na działającym iOS.
 * Tylko odczyty: polecenie EXT_READL w obszarze obserwatora SPMI (jak sweet_spmi.c).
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
int main(void)
{
	static const char *faza[] = { "wstrzymane", "wstepna (trickle)", "wstepna",
		"pelna moc", "koncowka", "zakonczone", "pauza", "wylaczone" };
	fd = open("/dev/pmem", 2);
	if (fd < 0) { printf("brak /dev/pmem\n"); return 1; }
	int soc = kanal(0x240), info = kanal(0x241), chg = kanal(0x210), usb = kanal(0x213);
	int id1 = pewny(soc, 4), id2 = pewny(info, 4);
	if (id1 != 0x100d || id2 != 0x110d) { printf("to nie miernik: %x %x\n", id1, id2); return 1; }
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
