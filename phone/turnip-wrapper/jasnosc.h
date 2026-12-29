/*
 * SpringBoard: automatyczna jasność z czujnika światła. „slpid” (cepheus/phone/slpi) zapisuje luksy do slpid.txt, a tu przesuwamy zwykły suwak
 * iOS (BKSDisplayBrightnessSet; SpringBoard ma do tego uprawnienie). Ręczna zmiana suwaka to poprawka do krzywej, pamiętana w jasnosc.txt.
 * Wyłącznik: plik /private/var/local/bez-autojasnosci.
 */
extern int strncmp(const char *, const char *, ul);
#define JA_P "/private/var/local/"
static long ja_plik(const char *p, char *b, ul n) { int f = open(p, 0); if (f < 0) return 0; long k = read(f, b, n - 1); close(f); b[k > 0 ? k : 0] = 0; return k; }
static int ja_liczba(const char *s) { int m = *s == '-', v = 0; for (s += m; *s >= '0' && *s <= '9'; s++) v = v * 10 + *s - '0'; return m ? -v : v; }
/* luksy -> położenie suwaka w tysięcznych, prosta między punktami; czujnik jest pod ekranem i pokazuje mało, a 45 lx = 80% wybrał użytkownik */
static int ja_krzywa(int l)
{
	static const int k[][2] = { { 0, 200 }, { 5, 350 }, { 15, 520 }, { 45, 800 }, { 150, 900 }, { 500, 1000 } };
	for (unsigned i = 1; i < sizeof(k) / sizeof(k[0]); i++) if (l < k[i][0]) return k[i - 1][1] + (k[i][1] - k[i - 1][1]) * (l - k[i - 1][0]) / (k[i][0] - k[i - 1][0]);
	return 1000;
}
static int ja_w(int v) { return v < 120 ? 120 : v > 1000 ? 1000 : v; }
/* czy światło zmieniło się na tyle, żeby ruszać ekranem: ćwierć w górę lub w dół, a po ciemku co najmniej 3 lx */
static int ja_inne(int a, int b) { int r = a > b ? a - b : b - a, m = a > b ? a : b; return r >= 3 && r * 4 >= m; }
/* Zgaszony ekran: iOS przywraca przy budzeniu własną wartość, więc wtedy nic nie ustawiamy ani nie zapamiętujemy. */
extern unsigned notify_register_check(const char *, int *); extern unsigned notify_get_state(int, unsigned long long *);
static int ja_zgaszony(void) { static int t = -1; unsigned long long v = 0; if (t < 0 && notify_register_check("com.apple.springboard.hasBlankedScreen", &t)) { t = -1; return 0; } return !notify_get_state(t, &v) && v; }
static void *ja_watek(void *x)
{
	(void)x; usleep(8000000);
	void *h = dlopen("/System/Library/PrivateFrameworks/BackBoardServices.framework/BackBoardServices", 2); if (!h) return 0;
	float (*jest)(void) = (float (*)(void))dlsym(h, "BKSDisplayBrightnessGetCurrent"); void (*ustaw)(float, int) = (void (*)(float, int))dlsym(h, "BKSDisplayBrightnessSet");
	if (!jest || !ustaw) { dziennik("jasnosc: brak funkcji"); return 0; }
	char b[96]; int popr = ja_plik(JA_P "jasnosc.txt", b, sizeof(b)) > 0 ? ja_liczba(b) : 0, kotwica = -1, nasze = -1, kand = -1, ile = 0, bylo = -1, reka = 0, zgas = 0; dziennik("jasnosc: gotowa");
	for (;; usleep(500000)) {
		if (!access(JA_P "bez-autojasnosci", 0)) { kotwica = nasze = -1; continue; }
		if (ja_zgaszony()) { zgas = 1; reka = 0; continue; }
		if (zgas) { zgas = 0; kotwica = nasze = kand = -1; usleep(1500000); continue; }	/* po obudzeniu ustaw od nowa */
		if (ja_plik(JA_P "slpid.txt", b, sizeof(b)) < 5 || strncmp(b, "lux ", 4) || b[4] == '-') continue;
		int l = ja_liczba(b + 4), teraz = (int)(jest() * 1000 + 0.5f), r = teraz - nasze, stoi = teraz == bylo; bylo = teraz;
		if (nasze >= 0 && (r > 20 || r < -20)) {	/* ktoś ruszył suwakiem: nie ruszaj ekranu, a gdy suwak postoi 15 s, zapamiętaj poprawkę */
			if (!stoi) { reka = 0; continue; }
			if (++reka < 30) continue;
			reka = 0; popr = teraz - ja_krzywa(l); nasze = teraz; kotwica = l; kand = -1; char t[16]; int f = open(JA_P "jasnosc.txt", 0x601, 0644);
			if (f >= 0) { int n = snprintf(t, sizeof(t), "%d\n", popr); write(f, t, (ul)n); close(f); } dziennik("jasnosc: zapamietana reczna zmiana"); continue;
		}
		reka = 0;
		if (kotwica >= 0 && !ja_inne(l, kotwica)) { kand = -1; continue; }
		if (kand < 0 || ja_inne(l, kand)) { kand = l; ile = 0; }
		if (kotwica >= 0 && ++ile < 3) continue;	/* 1,5 s spokoju, żeby cień dłoni nie migał ekranem */
		int cel = ja_w(ja_krzywa(l) + popr); kotwica = l; kand = -1;
		while (teraz != cel) { int d = cel - teraz; teraz += d > 8 ? 8 : d < -8 ? -8 : d; ustaw((float)teraz / 1000, teraz == cel); usleep(33000); }
		usleep(1500000); nasze = bylo = (int)(jest() * 1000 + 0.5f);	/* iOS dochodzi do wartości z opóźnieniem */
	}
}
__attribute__((constructor)) static void ja_start(void)
{
	void *w; if (!strcmp(getprogname(), "SpringBoard") && !pthread_create(&w, 0, ja_watek, 0)) pthread_detach(w);
}
