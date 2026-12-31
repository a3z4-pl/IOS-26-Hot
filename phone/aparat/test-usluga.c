/*
 * udawany sprzęt: dostęp do bloku bez zasilania lub zegara = ZAWIS; test id | klatka [N]
 * N-ty odczyt stanu po starcie "psuje się" (czekanie nigdy się nie kończy), żeby przejść każdą ścieżkę sprzątania
 */
#include <fcntl.h>
#define open(p, f, ...) open(p, (f) == 0x601 ? 01101 : (f), 0600)	/* flagi Darwina -> Linux */
#define main prog
#include "../cepheus/phone/tools/cepheus-aparat.c"
#undef main
int zle_io; static struct { u32 a, v; } R[4096]; static int nr, zepsute, licznik, cicho; static u32 fifo; static u64 przydz[128];
#define BLOK 0x200000u
 static unsigned char *mem; static int slowa, wyslane;
#define BAZA 0x880000000ull
static u32 *r(u32 a) { for (int i = 0; i < nr; i++) if (R[i].a == a) return &R[i].v; R[nr].a = a; return &R[nr++].v; }
static void zawis(const char *c, u32 a) { printf("ZAWIS: %s %x\n", c, a); exit(9); }
static int wl(u32 br) { return *r(br) & 1; }
static void brama(u32 a) {
	if (a >= 0x0ac00000 && a < 0x0ae00000 && !wl(GCC + 0xb008)) zawis("ahb", a);
	int t = *r(CC + 0xc1bc) >> 31 && wl(CC + 0xc168);
	if (a >= CCI && a < CCI + 0x1000 && !(t && wl(CC + 0xc120))) zawis("cci", a);
	if (a >= PHY && a < PHY + 0x1000 && !(t && wl(CC + 0x6044))) zawis("phy", a);
	int i = t && *r(CC + 0xb004) >> 31;
	if (a >= CSID && a < CSID + 0x1000 && !(i && wl(CC + 0xb04c))) zawis("csid", a);
	if (a >= IFE && a < IFE + 0x4000 && !(i && wl(CC + 0xb028))) zawis("ife", a);
}
static u32 sid, ost, SIL = 0x74;
static int psuj(void) { return ++licznik == zepsute; }
static u32 stary, nowy, nowszy, kl; static int opozn = 1;	/* adres działa klatkę po potwierdzeniu (jak na telefonie) albo od razu */ static u64 zegar = 1; u64 teraz(void) { return zegar += 1500000; }
struct ap_wspolna *wspolna(void) { return calloc(1, AP_ROZMIAR); }
void limit_klienta(int p) { (void)p; }
static void *stale; void *trwala(u32 n) { return stale ? stale : (stale = calloc(1, n)); }
u32 rd(u32 a) {
	brama(a);
	if (a == CCI) return 0x10070000;
	if (a == CCI + 0x218) return fifo;
	if (a == SMMU + 0x20) return 0x40; if (a == SMMU + 0x24) return 6u << 28 | 80;	/* strony 4 KB, 128 na część globalną, jak SM8150 */
	if (a >= SMMU + 0x1000 && a < SMMU + 0x1000 + 4 * 80) return *r(a) ? *r(a) : 0x1f000;	/* wszystkie banki już kiedyś użyte */
	if (a == IFE + 0x6c && W && *r(IFE + 0x2208) == 3) { u32 a_ = *r(IFE + 0x2214); if (!nowszy) nowszy = nowy = a_, stary = 0; else { stary = nowy; if (opozn) { nowy = nowszy; nowszy = a_; } else nowy = nowszy = a_; } return 0x20; }
	if (a == IFE + 0x2060 && W && *r(IFE + 0x2208) == 3 && (!stary || psuj())) return 0;
	if (a == IFE + 0x2060 && *r(IFE + 0x2208) == 3) {
		const u32 IOV = W ? stary : IOVA; kl++;
		u32 m = *r(SMMU + 0x800 + 4 * 2); if (m != 0x86200840) zawis("smr", m);
		u64 t[512], l2[512], g = *r(cbp + 0x20) | (u64)*r(cbp + 0x24) << 32; pam_czytaj(g, t, 8); pam_czytaj(t[0] & ~0xfffull, l2, 4096);
		for (u32 o = 0; o < SKOK * 3000; o += 4096) { u32 v = IOV + o; if (!(v & (BLOK - 1))) pam_czytaj(l2[v >> 21 & 511] & ~0xfffull, t, 4096);
			u64 e = t[v >> 12 & 511]; if ((e & 0xfff) != 0x643) zawis("tablica", o); unsigned char b[4096]; for (int i = 0; i < 4096; i++) b[i] = W && !o && i < 4 ? kl : (o + i) / 1000 % 80; pam_pisz(e & ~0xfffull, b, 4096); }
		return psuj() ? 0 : 1; }
	return *r(a);
}
void wr(u32 a, u32 v) {
	brama(a); u32 *p = r(a);
	if (a == CC + 0xc1bc || a == CC + 0xb004) { *p = (v & 0x7fffffff) | (v & 1 || psuj() ? 0 : 1u << 31); return; }
	if (a == CC + 0x7058 || a == CC + 0xc108 || a == CC + 0x5024 || a == CC + 0xc170 || a == CC + 0xa064 || a == CC + 0x6028 || a == CC + 0xb034 || a == CC + 0xb010) {
		u32 src = *r(a + 4) >> 8; if ((src == 1 || src == 2 || src == 3) && !(*r(CC) >> 31)) zawis("rcg bez pll0", a); if (src == 6 && !(*r(CC + 0x4000) >> 31)) zawis("rcg bez pll4", a);
		*p = psuj() ? v : v & ~1u; return; }
	for (u32 i = 0; i < 7; i++) if (a == CC + k_br[i]) goto br;
	if (a == CC + 0xc168 || a == CC + 0xc120 || a == CC + 0x503c || a == GCC + 0xb030 || a == GCC + 0xb034) { br: *p = (v & 1) ? (psuj() ? 0x80000001 : 1) : 0x80000000; return; }
	if (a == CC + 0x38 || a == CC + 0x4038) { *p = v; u32 *m = r(a - 0x38); if (v && !psuj()) *m |= 1u << 31; if (!v) *m &= 0x7fffffff; return; }
	if (a == CCI + 0xc08) { *r(CCI + 0xc0c) = 0; return; }
	if (a == CCI + 4 && v == 1) { *r(CCI + 0xc0c) = psuj() ? 0 : 0x1000000; return; }
	if (a == CCI + 0x310 + QOFF) { if ((v & 15) == 1) sid = v >> 4 & 127; return; }
	if (a == CCI + 0x310 + 0x200) { if ((v & 15) == 1) sid = v >> 4 & 127; if (sid == 0x72 && (v & 15) == 9) ost = (v >> 16 & 255) << 8 | v >> 24; if (sid == 0x74 && (v & 15) == 9 && !(v >> 8 & 255)) ost = ((v >> 16 & 255) << 8 | v >> 24) >> 6; slowa += (v & 15) == 9; return; }
	if (a == CCI + 8) { int ok = (*r(pin[P_RESET] + 4) & 2) && (*r(pin[P_VDIG] + 4) & 2) && (*r(pin[P_VIO] + 4) & 2) && wl(CC + 0x503c) && *r(pin[P_MCLK]) == 4 && !psuj();
		if (sid != 0x1a && (sid != SIL || !(*r(pin[P_VAF] + 4) & 2))) ok = 0; if (v == 4) wyslane = slowa; *r(CCI + 0xc0c) = !ok ? 0x2000 : v == 8 ? 0x1000 : 0x10000; *r(CCI + 0x21c) = ok; fifo = sid != 0x1a ? sid * 2 : 0x00860534; return; }
	if (a == CSID + 0x10) { *r(CSID + 0x70) = !psuj(); return; }
	if (a == CSID + 0x78) { *r(CSID + 0x70) = 0; return; }
	if (a == IFE + 0x18) { *r(IFE + 0x6c) = psuj() ? 0 : 1u << 31; return; }
	if (cbp && a == cbp + 0x58) { *p &= ~v; return; }
	if (a == IFE + 0x64) { *r(IFE + 0x6c) = 0; return; }
	*p = v;
}
int szyna(const char *n, u32 k, const u32 *o, const u32 *v) { return psuj() ? -1 : 0; }
u64 alokuj(u64 n, u64 al) { if (psuj() || n > CZASTKA * 2) return 0; for (int i = 0; i < 128; i++) if (!przydz[i]) return przydz[i] = BAZA + (u64)i * BLOK; return 0; }
void zwolnij(u64 pa) { if (!pa) return; if (*r(CC + 0xb004) >> 31) zawis("zwolnienie przy zasilonym ife", 0); for (int i = 0; i < 128; i++) if (przydz[i] == pa) { przydz[i] = 0; return; } zawis("zle zwolnienie", 0); }
int pam_pisz(u64 pa, const void *b, u32 n) { if (!przydz[(pa - BAZA) / BLOK]) zawis("zapis poza", 0); memcpy(mem + pa - BAZA, b, n); return 0; }
int pam_czytaj(u64 pa, void *b, u32 n) { if (!przydz[(pa - BAZA) / BLOK]) zawis("odczyt poza", 0); memcpy(b, mem + pa - BAZA, n); return 0; }
int main(int c, char **v) { zepsute = c > 2 ? atoi(v[2]) : 0; if (c > 3) opozn = atoi(v[3]); if (c > 4) SIL = strtol(v[4], 0, 16); mem = calloc(128, BLOK);
	for (int i = 0; i < PN; i++) *r(pin[i]) = 1; *r(CC + 0xc1bc) = 0x22f001; *r(CC + 0xb004) = 0x22f001; *r(GCC + 0xb008) = 0x80000003; *r(GCC + 0xb044) = *r(GCC + 0xb030) = *r(GCC + 0xb034) = 0x80000000;
	for (u32 i = 0; i < 7; i++) *r(CC + k_br[i]) = 0x80000000;
	*r(SMMU + 0x800) = 0x80000000u | 0x1400; *r(SMMU + 0x804) = 0x80000000u | 0x1880; *r(SMMU + 0xc04) = 1;
	char *a[] = { "aparat", "id" }, *b[] = { "aparat", "klatka", "robocze/imx586-4000x3000.bin", "out/test.raw" }; char *e[] = { "aparat", "strumien", "robocze/imx586-4000x3000.bin", "2" }; int w = v[1][0] == 's' ? prog(4, e) : v[1][0] == 'i' ? prog(2, a) : prog(4, b), zle = 0;
	for (int i = 0; i < PN; i++) if (*r(pin[i]) != 1 || *r(pin[i] + 4)) zle |= 1;
	if ((*r(CC + 0xc1bc) | *r(CC + 0xb004)) >> 31) zle |= 2; if (wl(GCC + 0xb030) || wl(GCC + 0xb034) || *r(GCC + 0xb008) != 0x80000003) zle |= 4;
	if (*r(CC) >> 31 || *r(CC + 0x4000) >> 31) zle |= 8; if (*r(SMMU + 0x808)) zle |= 16; if (!S || !S->magia) { for (int i = 0; i < 128; i++) if (przydz[i]) zle |= 32; } else { u64 ile = 0; for (int i = 0; i < 128; i++) ile += przydz[i] != 0; if (!przydz[(S->tablice - BAZA) / BLOK] || ile < 2) zle |= 32; for (int i = 0; i < CZASTEK; i++) if (!przydz[(S->gdzie[i] - BAZA) / BLOK]) zle |= 32; }
	if (W && W->nr) { u32 s = W->najnowszy; unsigned char *d = (unsigned char *)W + AP_DANE + s * AP_SLOT; int ok = W->kl[s].nr == W->nr && (kl - d[0] & 255) <= 2; for (u32 i = 4; i < SKOK * 3000; i++) if (d[i] != i / 1000 % 80) { ok = 0; break; } printf("wspolna: nr %u, tresc %s\n", (u32)W->nr, ok ? "dobra" : "ZLA"); if (!ok) for (u32 i = 4, z = 0; i < SKOK * 3000 && z < 5; i++) if (d[i] != i / 1000 % 80) { printf("  %u: %u zamiast %u, kl %u kl.nr %u\n", i, d[i], i / 1000 % 80, kl, (u32)W->kl[s].nr); z++; } }
	if (W) printf("obiektyw na koncu %u, klatka zgłasza %d\n", ost, (int)W->kl[W->najnowszy].ostrosc - 1);
	printf("AWARIA %d (miejsc %d): wynik %d, zapisow %d, sprzatanie %x\n", zepsute, licznik, w, slowa, zle); return 0; }
