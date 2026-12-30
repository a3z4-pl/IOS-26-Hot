/*
 * Jedna warstwa: Core Animation potrafi oddać wyświetlaczowi obraz w kilku warstwach (np. siatka Zdjęć osobno, paski osobno), żeby ich samo nie
 * składać. Jądro tego portu pokazuje tylko jedną, więc Zdjęcia były czarne z paskami, miały siatkę bez pasków albo migały jednym i drugim.
 * Przełącznik samego iOS, -[CAWindowServerDisplay setAllowsDisplayCompositing:], każe składać wszystko w backboardd. Prośby o włączenie z powrotem
 * są zamieniane na „nie”. Wyłącznik: plik /private/var/local/bez-jednej-warstwy (od następnego restartu interfejsu).
 */
static void (*wa_stare)(void *, void *, int);
static void wa_nie(void *s, void *c, int tak) { (void)tak; wa_stare(s, c, 0); }
/*
 * Obrót: przy aplikacji na cały ekran w poziomie iOS ustawia ekranowi orientację 90 stopni, a Core Animation (bez kompresji bufora ekranu) rysuje
 * wtedy do bufora obróconego przez grafikę (MTLTextureDescriptor rotation). Adreno tego nie umie: tekstura 1792 w poprzek bufora 828 była odrzucana
 * i obraz stawał. Treść jest obrócona już w drzewie warstw, więc ekran zostaje przy orientacji 0. Wyłącznik: plik /private/var/local/bez-obrotu.
 */
static void (*wa_ori)(void *, void *, void *); static void *wa_zero;
static void wa_obrot(void *s, void *c, void *o)
{
	int wyl = !access("/private/var/local/bez-obrotu", 0); static int ile; if (ile++ < 8) { char b[60]; snprintf(b, sizeof(b), "obrot: prosba, %s", wyl ? "bez zmian" : "zostaje 0"); dziennik(b); }
	wa_ori(s, c, wyl || !wa_zero ? o : wa_zero);
}
static void *wa_watek(void *x)
{
	void *g = (void *)-2; void *(*kl)(const char *) = (void *(*)(const char *))dlsym(g, "objc_getClass"), *(*sel)(const char *) = (void *(*)(const char *))dlsym(g, "sel_registerName"), *msg = dlsym(g, "objc_msgSend");
	void *(*met)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "class_getInstanceMethod"), *(*ust)(void *, void *) = (void *(*)(void *, void *))dlsym(g, "method_setImplementation");
	void *(*pula)(void) = (void *(*)(void))dlsym(g, "objc_autoreleasePoolPush"); void (*koniec)(void *) = (void (*)(void *))dlsym(g, "objc_autoreleasePoolPop");
	if (!kl || !sel || !msg || !met || !ust || !pula || !koniec) return x;
	void *k = kl("CAWindowServer"), *kd = kl("CAWindowServerDisplay"), *s = sel("setAllowsDisplayCompositing:"), *m = kd ? met(kd, s) : 0; if (!k || !m) { dziennik("warstwa: brak metody"); return x; }
	wa_stare = (void (*)(void *, void *, int))ust(m, (void *)wa_nie);
	void **zero = (void **)dlsym(g, "kCADisplayOrientationRotation0"); if (zero) wa_zero = *zero;
	if ((m = met(kd, sel("setOrientation:")))) wa_ori = (void (*)(void *, void *, void *))ust(m, (void *)wa_obrot); else dziennik("obrot: brak metody");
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
