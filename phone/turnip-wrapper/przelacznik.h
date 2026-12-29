/*
 * Menedżer aplikacji i otwieranie/zamykanie aplikacji: pod kartami iOS rozmywa na żywo cały ekran początkowy. Siła rozmycia to dwa ustawienia
 * SBFluidSwitcherAnimationSettings (w aplikacji i w menedżerze); plik /private/var/local/ostre-tlo daje 0 (działa od razu).
 * Domyślnie wygląd Apple: zysk był mały, prawdziwym kosztem było rozpakowywanie zrzutów aplikacji (most: ycbcr.rs).
 */
static double (*prz_a)(void *, void *), (*prz_m)(void *, void *);
static int prz_wl(void) { return !access("/private/var/local/ostre-tlo", 0); }
static double prz_na(void *s, void *c) { double v = prz_a(s, c); return prz_wl() ? 0.0 : v; }
static double prz_nm(void *s, void *c) { double v = prz_m(s, c); return prz_wl() ? 0.0 : v; }
__attribute__((constructor)) static void prz_start(void)
{
	if (strcmp(getprogname(), "SpringBoard")) return;
	void *g = (void *)-2; void *(*kl)(const char *) = (void *(*)(const char *))dlsym(g, "objc_getClass"), *(*sel)(const char *) = (void *(*)(const char *))dlsym(g, "sel_registerName");
	void *(*met)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "class_getInstanceMethod"), *(*ust)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "method_setImplementation");
	if (!kl || !sel || !met || !ust) return;
	void *k = kl("SBFluidSwitcherAnimationSettings"), *a = k ? met(k, sel("homeScreenBlurInApplication")) : 0, *m = k ? met(k, sel("homeScreenBlurInSwitcher")) : 0; if (!a || !m) { dziennik("przelacznik: brak metody"); return; }
	prz_a = (double (*)(void *, void *))ust(a, (void *)prz_na); prz_m = (double (*)(void *, void *))ust(m, (void *)prz_nm); dziennik("przelacznik: gotowy");
}
