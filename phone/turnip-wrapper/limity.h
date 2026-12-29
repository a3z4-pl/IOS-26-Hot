/*
 * Limity tekstur: -[_MTLDevice limits] sterownika grafiki zwraca same zera (jego initLimits jest puste), więc aplikacja, która pyta o największą
 * teksturę, uważa każdą za za dużą. Zdjęcia zmniejszały przez to obrazek 1x1 do 0x0 i wywalały się na starcie (PXCreateContext). Wartości Adreno 640
 * z tu_device.cc (Turnip). Przesunięcia z kodu maxTextureWidth1D/2D/3D, maxTextureHeight2D i maxTextureLayers w iOS 26.5.2; 144-152 z kolejności pól.
 * Bez backboardd, bo działa i bez tego. Wyłącznik: plik /private/var/local/bez-limitow.
 */
static unsigned *(*lim_stare)(void *, void *);
static unsigned *lim_nowe(void *s, void *c)
{
	static const unsigned w[8] = { 16384, 16384, 16384, 2048, 2048, 2048, 16384, 2048 };	/* 1D, 2D szer. i wys., 3D szer. wys. gł., sześcian, warstwy */
	unsigned *l = lim_stare(s, c);
	if (l && !l[132 / 4]) for (int i = 7; i >= 0; i--) if (!l[128 / 4 + i]) l[128 / 4 + i] = w[i];
	return l;
}
__attribute__((constructor)) static void lim_start(void)
{
	if (!strcmp(getprogname(), "backboardd") || !access("/private/var/local/bez-limitow", 0)) return;
	void *g = (void *)-2; void *(*kl)(const char *) = (void *(*)(const char *))dlsym(g, "objc_getClass"), *(*sel)(const char *) = (void *(*)(const char *))dlsym(g, "sel_registerName");
	void *(*met)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "class_getInstanceMethod"), *(*ust)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "method_setImplementation");
	if (!kl || !sel || !met || !ust) return;
	void *k = kl("_MTLDevice"), *m = k ? met(k, sel("limits")) : 0;
	if (m) lim_stare = (unsigned *(*)(void *, void *))ust(m, (void *)lim_nowe);
}
