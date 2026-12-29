/*
 * Zajęte powierzchnie: iOS bierze miejsce na obrazek (IOSurface) z puli i oddaje je do ponownego użycia, gdy IOSurfaceIsInUse mówi „wolne”. Mostek
 * trzyma powierzchnię tekstury tylko przez CFRetain, a to się nie liczy. Tu tekstura (NBTexture) oznacza ją jako używaną na czas swojego życia.
 * Działa dopiero z jądrem, które naprawdę liczy użycia (cepheus/tools/cepheus_use.c, od mios33); wcześniejsze przyjmuje oznaczenie i nic nie robi.
 * Bez backboardd i SpringBoard. Wyłącznik: plik /private/var/local/bez-zajetych.
 */
static void (*zaj_stare_ust)(void *, void *, void *), (*zaj_stare_kon)(void *, void *), (*zaj_plus)(void *), (*zaj_minus)(void *);
static void *(*zaj_daj)(void *, void *), *zaj_sel;
static void zaj_ust(void *s, void *c, void *p) { void *b = zaj_daj(s, zaj_sel); if (p) zaj_plus(p); zaj_stare_ust(s, c, p); if (b) zaj_minus(b); }
static void zaj_kon(void *s, void *c) { void *p = zaj_daj(s, zaj_sel); if (p) zaj_minus(p); zaj_stare_kon(s, c); }
/* Nie przy ładowaniu biblioteki: klasy mostka jeszcze wtedy nie ma. Woła podmien(), raz. */
static void zaj_start(void)
{
	static int raz; if (__atomic_exchange_n(&raz, 1, __ATOMIC_ACQ_REL)) return;
	const char *ja = getprogname(); if (!strcmp(ja, "backboardd") || !strcmp(ja, "SpringBoard") || !access("/private/var/local/bez-zajetych", 0)) return;
	void *g = (void *)-2; void *(*kl)(const char *) = (void *(*)(const char *))dlsym(g, "objc_getClass"), *(*sel)(const char *) = (void *(*)(const char *))dlsym(g, "sel_registerName");
	void *(*met)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "class_getInstanceMethod"), *(*ust)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "method_setImplementation"), *(*imp)(void *) = (void *(*)(void *))dlsym(g, "method_getImplementation");
	zaj_plus = (void (*)(void *))dlsym(g, "IOSurfaceIncrementUseCount"); zaj_minus = (void (*)(void *))dlsym(g, "IOSurfaceDecrementUseCount");
	void *k = kl && sel && met && ust && imp && zaj_plus && zaj_minus ? kl("NBTexture") : 0; if (!k) { dziennik("zajete: brak NBTexture"); return; }
	void *u = met(k, sel("setSurface:")), *d = met(k, zaj_sel = sel("surface")), *n = met(k, sel("dealloc")); if (!u || !d || !n) return;
	zaj_daj = (void *(*)(void *, void *))imp(d);
	zaj_stare_kon = (void (*)(void *, void *))imp(n); zaj_stare_ust = (void (*)(void *, void *, void *))imp(u);
	ust(n, (void *)zaj_kon); ust(u, (void *)zaj_ust);
	dziennik("zajete: wlaczone");
}
