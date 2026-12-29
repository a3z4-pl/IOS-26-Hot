/*
 * Jedna warstwa: Core Animation potrafi oddać wyświetlaczowi obraz w kilku warstwach (np. siatka Zdjęć osobno, paski osobno), żeby ich samo nie
 * składać. Jądro tego portu pokazuje tylko jedną, więc Zdjęcia były czarne z paskami, miały siatkę bez pasków albo migały jednym i drugim.
 * Przełącznik samego iOS, -[CAWindowServerDisplay setAllowsDisplayCompositing:], każe składać wszystko w backboardd. Prośby o włączenie z powrotem
 * są zamieniane na „nie”. Wyłącznik: plik /private/var/local/bez-jednej-warstwy (od następnego restartu interfejsu).
 */
static void (*wa_stare)(void *, void *, int);
static void wa_nie(void *s, void *c, int tak) { (void)tak; wa_stare(s, c, 0); }
static void *wa_watek(void *x)
{
	void *g = (void *)-2; void *(*kl)(const char *) = (void *(*)(const char *))dlsym(g, "objc_getClass"), *(*sel)(const char *) = (void *(*)(const char *))dlsym(g, "sel_registerName"), *msg = dlsym(g, "objc_msgSend");
	void *(*met)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "class_getInstanceMethod"), *(*ust)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "method_setImplementation");
	void *(*pula)(void) = (void *(*)(void))dlsym(g, "objc_autoreleasePoolPush"); void (*koniec)(void *) = (void (*)(void *))dlsym(g, "objc_autoreleasePoolPop");
	if (!kl || !sel || !msg || !met || !ust || !pula || !koniec) return x;
	void *k = kl("CAWindowServer"), *kd = kl("CAWindowServerDisplay"), *s = sel("setAllowsDisplayCompositing:"), *m = kd ? met(kd, s) : 0; if (!k || !m) { dziennik("warstwa: brak metody"); return x; }
	wa_stare = (void (*)(void *, void *, int))ust(m, (void *)wa_nie);
	for (int i = 0; i < 60; i++) {						/* aż będą ekrany, najdłużej 30 s */
		void *p = pula(), *(*o)(void *, void *) = (void *(*)(void *, void *))msg, *se = o(k, sel("serverIfRunning")), *d = se ? o(se, sel("displays")) : 0; ul n = d ? (ul)o(d, sel("count")) : 0;
		for (ul j = 0; j < n; j++) wa_stare(((void *(*)(void *, void *, ul))msg)(d, sel("objectAtIndex:"), j), s, 0);
		koniec(p); if (n) { char b[60]; snprintf(b, sizeof(b), "warstwa: jedna, ekranow %d, po %d", (int)n, i); dziennik(b); return x; }
		usleep(500000);
	}
	dziennik("warstwa: nie ma ekranow"); return x;
}
/* Woła podmien(), raz: wtedy backboardd ma już grafikę. */
static void wa_start(void)
{
	static int raz; if (__atomic_exchange_n(&raz, 1, __ATOMIC_ACQ_REL)) return;
	if (strcmp(getprogname(), "backboardd") || !access("/private/var/local/bez-jednej-warstwy", 0)) return;
	void *w; if (!pthread_create(&w, 0, wa_watek, 0)) pthread_detach(w);
}
