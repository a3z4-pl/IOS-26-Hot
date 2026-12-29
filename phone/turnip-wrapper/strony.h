/*
 * Szybkie machnięcie między stronami: SpringBoard przy każdym wejściu strony tworzył od nowa widoki wszystkich jej ikon (dwie klatki po
 * 50-60 ms), a przy zejściu je wyrzucał. SBFolderView ma gotowe pokrętło additionalPartialPagesToKeepVisible (ile stron obok trzymać);
 * tutaj ekran początkowy dostaje 3. Wyłącznik: plik /private/var/local/bez-stron-w-pamieci (działa od razu).
 */
static double strony_ile(void *s, void *c) { (void)s; (void)c; return access("/private/var/local/bez-stron-w-pamieci", 0) ? 3.0 : 0.0; }
__attribute__((constructor)) static void strony_start(void)
{
	if (strcmp(getprogname(), "SpringBoard")) return;
	void *g = (void *)-2; void *(*kl)(const char *) = (void *(*)(const char *))dlsym(g, "objc_getClass"), *(*sel)(const char *) = (void *(*)(const char *))dlsym(g, "sel_registerName");
	void *(*met)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "class_getInstanceMethod"), *(*zam)(void *, void *, void *, const char *) = (void *(*)(void *, void *, void *, const char *))dlsym(g, "class_replaceMethod");
	if (!kl || !sel || !met || !zam) return;
	void *k = kl("SBRootFolderView"), *s = sel("additionalPartialPagesToKeepVisible"); if (!k || !met(k, s)) { dziennik("strony: brak metody"); return; }
	zam(k, s, (void *)strony_ile, "d16@0:8"); dziennik("strony: 3 obok trzymane w pamieci");
}
