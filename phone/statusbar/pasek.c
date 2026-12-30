/* Osobna biblioteka wstrzykiwana do SpringBoard przy starcie (inject.conf): nakładka graficzna ładuje się już po tym, jak iOS zapamięta układ paska. */
extern void *dlsym(void *, const char *);
/*
 * Pasek stanu w rozdzielczości bez własnego układu (np. 750x1624): iOS dobiera układ po szerokości ekranu i wycięciu, a gdy nic nie pasuje,
 * rysuje awaryjny czerwony pasek „rdar:45025538”. Wtedy podajemy układ iPhone'a 11 (Split828). Przy 828x1792 nic się nie zmienia.
 */
static void *(*pas_o[2])(void *, void *, void *, void *), *pas_k[2];
static void *pas_n0(void *s, void *c, void *e, void *i) { void *r = pas_o[0](s, c, e, i); return r ? r : pas_k[0]; }
static void *pas_n1(void *s, void *c, void *e, void *i) { void *r = pas_o[1](s, c, e, i); return r ? r : pas_k[1]; }
__attribute__((constructor)) static void pas_start(void)
{
	void *g = (void *)-2; void *(*kl)(const char *) = (void *(*)(const char *))dlsym(g, "objc_getClass"), *(*sel)(const char *) = (void *(*)(const char *))dlsym(g, "sel_registerName");
	void *(*met)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "class_getClassMethod"), *(*ust)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "method_setImplementation");
	if (!kl || !sel || !met || !ust) return;
	static const char *const N[2][2] = {{"STUIStatusBarVisualProvider_Split", "STUIStatusBarVisualProvider_Split828"}, {"_UIStatusBarVisualProvider_Split", "_UIStatusBarVisualProvider_Split828"}};
	for (int i = 0; i < 2; i++) {
		void *k = kl(N[i][0]), *m = k ? met(k, sel("visualProviderSubclassForScreen:visualProviderInfo:")) : 0; pas_k[i] = kl(N[i][1]); if (!m || !pas_k[i]) continue;
		pas_o[i] = (void *(*)(void *, void *, void *, void *))ust(m, i ? (void *)pas_n1 : (void *)pas_n0);
	}
}
