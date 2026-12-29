/*
 * backboardd: oddawanie klatki na ekran bez zatrzymywania wątku rysującego.
 * CA::...::finish_update woła waitUntilScheduled (czeka, aż wątek mostu przekaże całą klatkę grafice), a potem SwapEnd. Następna klatka zaczynała się
 * więc dopiero po obu etapach: 17-20 ms zamiast 16,7. Tutaj czekanie i SwapEnd robi osobny wątek; naraz czeka najwyżej jedna klatka.
 * iOS zwalnia pamięć obrazków, zanim wątek mostu ją skopiuje; grafika trzyma jej strony sama, a nakładka czyta ją przez własny widok (m_am w nakladka.c).
 * Wyłącznik działający na żywo: plik /private/var/local/bez-oddawania. Pasuje tylko do iOS 26.5.2 (iPhone 11 Pro Max), co sprawdza przed włączeniem.
 */
#define OD_CZAS   0x183f78f58ull	/* _CACurrentMediaTime: stąd przesunięcie pamięci podręcznej bibliotek */
#define OD_FU     0x183f54284ull	/* CA::WindowServer::IOMFBDisplay::finish_update */
#define OD_FU_K   0x183f57d00ull
#define OD_KSE    0x228c46b8cull	/* kern_SwapEnd */
#define OD_ADR(x) ((u64)(x) & 0x7fffffffffull)
#define OD_REK    1416ul
typedef void *od_ob;
static struct { od_ob cb; unsigned pol; char rek[OD_REK]; } od;
static void (*od_czekaj)(od_ob, od_ob), (*od_rel)(od_ob); static od_ob (*od_ret)(od_ob), od_sel; static int (*od_kse)(char *); static char *od_fb;
static int (*od_wyslij)(unsigned, unsigned, const void *, ul, void *, ul *); static od_ob (*od_wa)(long); static long (*od_sw)(od_ob, u64), (*od_ss)(od_ob);
static int (*od_gp)(void *, int *, int *), (*od_sp)(void *, int, const int *); static void *(*od_ja)(void);
static od_ob od_pelne, od_wolne; static u64 od_slajd; static int od_stan; static unsigned od_ile, od_bledy; static __thread od_ob od_odlozone;
static int od_pol, od_prio[2], od_nowe;

static void *od_watek(void *u)
{
	(void)u;
	for (;;) {
		od_sw(od_pelne, ~0ull);
		if (od_nowe) { od_nowe = 0; od_sp(od_ja(), od_pol, od_prio); }
		od_czekaj(od.cb, od_sel); od_rel(od.cb);
		if (od_wyslij(od.pol, 5, od.rek, OD_REK, 0, 0)) od_bledy++;
		od_ss(od_wolne);
	}
	return 0;
}
static int od_swapend(char *fb)
{
	od_ob cb = od_odlozone; od_odlozone = 0;
	od_sw(od_wolne, ~0ull);				/* poprzednia klatka musi być już oddana: kolejność i najwyżej jedna w drodze */
	if (!cb || fb != od_fb || *(void **)(fb + 3520)) {	/* nietypowe oddanie (np. z mapą jasności): po staremu */
		if (cb) { od_czekaj(cb, od_sel); od_rel(cb); }
		int r = od_kse(fb); od_ss(od_wolne); return r;
	}
	int p, pr[2]; if (!od_gp(od_ja(), &p, pr) && (p != od_pol || pr[0] != od_prio[0])) { od_pol = p; od_prio[0] = pr[0]; od_prio[1] = pr[1]; od_nowe = 1; }
	od.cb = cb; od.pol = *(unsigned *)(fb + 20); memcpy(od.rek, fb + 24, OD_REK); od_ile++;
	od_ss(od_pelne); return 0;
}
/* 1. raz z wątku rysującego: znajduje obiekt ekranu Core Animation i podmienia w nim SwapEnd */
static void od_podepnij(char *ekran)
{
	char b[160]; od_stan = -1;
	for (int k = 0; k < 2 && od_stan < 0; k++) {
		char *fb = *(char **)(ekran + 25696 + 24 * k); if ((u64)fb < 1u << 20 || (u64)fb & 7) continue;
		char w; if (mincore((void *)((u64)fb & ~16383ull), 16384, &w) || !(w & 1)) continue;
		if (OD_ADR(*(u64 *)(fb + 2480)) != od_slajd + OD_KSE) continue;
		void *t; if (pthread_create(&t, 0, od_watek, 0)) break;
		pthread_detach(t); od_fb = fb; *(void **)(fb + 2480) = (void *)od_swapend; od_stan = 2;
	}
	snprintf(b, sizeof(b), "oddawanie klatek w osobnym watku: %s", od_stan == 2 ? "tak" : "NIE (inny obiekt ekranu)"); dziennik(b);
}
static void od_zaplanowane(od_ob cb, od_ob c)
{
	static unsigned l; static int wyl; if (!(__atomic_fetch_add(&l, 1, __ATOMIC_RELAXED) & 31)) wyl = !access("/private/var/local/bez-oddawania", 0);
	if (od_stan < 1 || wyl) { od_czekaj(cb, c); return; }
	/* ramka MetalContext::flush wołanego prosto z finish_update: jej zapisane x20 to obiekt ekranu */
	u64 *f = __builtin_frame_address(0); char *ekran = 0;
	for (int k = 0; k < 14; k++) {
		u64 *g = (u64 *)f[0], pc = OD_ADR(f[1]);
		if (pc > od_slajd + OD_FU && pc < od_slajd + OD_FU_K) { ekran = (char *)f[-2]; break; }
		if (g <= f || (u64)g - (u64)f > 1u << 16 || (u64)g & 15) break;
		f = g;
	}
	if (!ekran) { od_czekaj(cb, c); return; }
	if (od_stan == 1) od_podepnij(ekran);
	if (od_stan != 2) { od_czekaj(cb, c); return; }
	if (od_odlozone) { od_czekaj(od_odlozone, c); od_rel(od_odlozone); }
	od_odlozone = od_ret(cb);
}
__attribute__((constructor)) static void od_start(void)
{
	if (strcmp(getprogname(), "backboardd") || access("/private/var/local/oddawanie", 0)) return;	/* pomiar 29.12: 2-3 pominięte klatki zamiast 3-5 na 200 w Centrum, w wyszukiwaniu bez zmian: domyślnie wyłączone */
	void *g = (void *)-2, *(*kl)(const char *), *(*sel)(const char *), *(*met)(void *, void *), *(*ust)(void *, void *), *czas;
#define OD(z, n) *(void **)&z = dlsym(g, n); if (!z) { dziennik("oddawanie: brak " n); return; }
	OD(kl, "objc_getClass") OD(sel, "sel_registerName") OD(met, "class_getInstanceMethod") OD(ust, "method_setImplementation") OD(od_ret, "objc_retain") OD(od_rel, "objc_release") OD(czas, "CACurrentMediaTime")
	OD(od_wyslij, "IOConnectCallStructMethod") OD(od_wa, "dispatch_semaphore_create") OD(od_sw, "dispatch_semaphore_wait") OD(od_ss, "dispatch_semaphore_signal") OD(od_gp, "pthread_getschedparam") OD(od_sp, "pthread_setschedparam") OD(od_ja, "pthread_self")
	od_slajd = OD_ADR(czas) - OD_CZAS;
	const unsigned *a = (const unsigned *)(od_slajd + OD_FU), *b = (const unsigned *)(od_slajd + OD_KSE);
	if ((od_slajd & 16383) || a[1] != 0x6db63bef || a[2] != 0x6d0133ed || a[3] != 0x6d022beb || b[1] != 0xd100c3ff || b[2] != 0xa9014ff4) { dziennik("oddawanie: inna wersja iOS"); return; }
	void *k = kl("NBCommandBuffer"), *m; od_sel = sel("waitUntilScheduled"); if (!k || !(m = met(k, od_sel))) { dziennik("oddawanie: brak NBCommandBuffer"); return; }
	od_pelne = od_wa(0); od_wolne = od_wa(1); *(void **)&od_kse = (void *)b;
	*(void **)&od_czekaj = ust(m, (void *)od_zaplanowane); od_stan = 1;
}
