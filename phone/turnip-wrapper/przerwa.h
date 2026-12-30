/*
 * SpringBoard: przerwa między dotknięciem ikony a ruchem (90-250 ms) to samo liczenie w wątku głównym, a animację rysuje potem backboardd. Dlatego:
 *  - na czas samego przejścia wątek główny idzie na najszybszy rdzeń (7) i zaraz po nim z niego schodzi, żeby nie przeszkadzać rysowaniu (wyłącznik: bez-rdzenia);
 *  - pasek stanu otwieranej aplikacji (ok. 1/8 przerwy) powstaje 0,15 s później, gdy ruch już trwa (wyłącznik: bez-paska).
 * Wyłączniki to pliki w /private/var/local, działają od razu. Plik przerwa-log zapisuje czas każdego przejścia.
 */
static void *(*prw_o)(void *, void *, void *, void *, void *), (*prw_pasek)(void *, void *), (*prw_uklad)(void *, void *);
static void *(*prw_ret)(void *), (*prw_rel)(void *), (*prw_po)(u64, void *, void *, void (*)(void *)), (*prw_za)(void *, void *, void (*)(void *)); static u64 (*prw_czas)(u64, long long), (*prw_ns)(int);
static void *prw_gl, *prw_sp, *prw_su; static long prw_iv; static int prw_trwa, prw_przyp, prw_ile; static u64 prw_t0, prw_t1;
static void *prw_czeka;
static int prw_jest(const char *p) { return !access(p, 0); }
static void prw_rdzen(int r) { sysctlbyname("kern.sched_thread_bind_cpu", 0, 0, &r, sizeof(r)); }
static void prw_koniec(void *u)
{
	(void)u; if (prw_przyp) { prw_przyp = 0; prw_rdzen(-1); }
	if (prw_t0 && prw_jest("/private/var/local/przerwa-log")) { char b[90]; snprintf(b, sizeof(b), "przerwa: przejscie %d ms, do konca obiegu %d ms, odlozonych paskow %d", (int)((prw_t1 - prw_t0) / 1000000), (int)((prw_ns(8) - prw_t0) / 1000000), prw_ile); dziennik(b); }
	prw_t0 = 0; prw_ile = 0;
}
static void *prw_n(void *s, void *c, void *a, void *b, void *d)
{
	extern int pthread_main_np(void);
	if (prw_trwa || !pthread_main_np()) return prw_o(s, c, a, b, d);
	if (!prw_t0) { prw_t0 = prw_ns(8); prw_za(prw_gl, 0, prw_koniec); }
	if (!prw_przyp && !prw_jest("/private/var/local/bez-rdzenia")) { prw_przyp = 1; prw_rdzen(7); }
	prw_trwa = 1; void *r = prw_o(s, c, a, b, d); prw_trwa = 0; prw_t1 = prw_ns(8); return r;
}
static void prw_potem(void *s) { prw_czeka = 0; prw_pasek(s, prw_sp); prw_uklad(s, prw_su); prw_rel(s); }
static void prw_np(void *s, void *c)
{
	if (!prw_trwa || *(void **)((char *)s + prw_iv) || prw_jest("/private/var/local/bez-paska")) { prw_pasek(s, c); return; }
	if (prw_czeka == s) return;
	prw_czeka = s; prw_ile++; prw_po(prw_czas(0, 150000000ll), prw_gl, prw_ret(s), prw_potem);
}
__attribute__((constructor)) static void prw_start(void)
{
	if (strcmp(getprogname(), "SpringBoard")) return;
	void *g = (void *)-2, *(*kl)(const char *), *(*sel)(const char *), *(*met)(void *, void *), *(*ust)(void *, void *), *(*imp)(void *), *(*iv)(void *, const char *); long (*of)(void *);
#define PRW(z, n) *(void **)&z = dlsym(g, n); if (!z) { dziennik("przerwa: brak " n); return; }
	PRW(kl, "objc_getClass") PRW(sel, "sel_registerName") PRW(met, "class_getInstanceMethod") PRW(ust, "method_setImplementation") PRW(imp, "method_getImplementation") PRW(iv, "class_getInstanceVariable") PRW(of, "ivar_getOffset")
	PRW(prw_ret, "objc_retain") PRW(prw_rel, "objc_release") PRW(prw_po, "dispatch_after_f") PRW(prw_za, "dispatch_async_f") PRW(prw_czas, "dispatch_time") PRW(prw_ns, "clock_gettime_nsec_np") PRW(prw_gl, "_dispatch_main_q")
	void *w = kl("SBMainWorkspace"), *v = kl("SBDeviceApplicationSceneViewController"), *m, *p, *u, *i; prw_sp = sel("_updateStatusBarState"); prw_su = sel("_layoutStatusBar");
	if (!w || !v || !(m = met(w, sel("_executeTransitionRequest:options:validator:"))) || !(p = met(v, prw_sp)) || !(u = met(v, prw_su)) || !(i = iv(v, "_statusBar"))) { dziennik("przerwa: inna wersja iOS"); return; }
	prw_iv = of(i); *(void **)&prw_uklad = imp(u); *(void **)&prw_pasek = imp(p); *(void **)&prw_o = imp(m); ust(p, (void *)prw_np); ust(m, (void *)prw_n); dziennik("przerwa: gotowa");
}
