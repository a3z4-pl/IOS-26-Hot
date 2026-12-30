/*
 * Profil procesora od środka (tylko na żądanie): plik /private/var/local/profil-start włącza na PROBEK próbek
 * (dawniej ITIMER_PROF, ale ten trafia głównie w wyjścia z jądra) wątek, który co 1 ms wysyła sygnał wątkom w stanie „działa”; próbka = stos wątku, który akurat zużywa procesor. Wynik: /private/var/local/profil.bin (adresy) i profil-obrazy.txt.
 */
#ifndef WATKI		/* -DWATKI=1: tylko wątek główny, gęściej */
#define WATKI 0
#endif
#ifndef PROBEK
#define PROBEK 6000
#endif
#ifndef GLEB		/* -DGLEB=110: całe stosy SpringBoarda (profil-gleboki.py) */
#define GLEB 30
#endif
typedef struct { u64 w; u64 pc[GLEB]; } probka;
extern int sigaction(int, const void *, void *), unlink(const char *);
extern void *calloc(ul, ul); extern int mincore(const void *, ul, char *), *__error(void);
extern unsigned _dyld_image_count(void); extern const void *_dyld_get_image_header(unsigned); extern const char *_dyld_get_image_name(unsigned);
static probka *pr; static int pr_n, pr_stan;	/* 0 czeka, 1 zbiera, 2 pełny */
extern unsigned mach_task_self_; extern int task_threads(unsigned, unsigned **, unsigned *), thread_info(unsigned, int, void *, unsigned *), __pthread_kill(unsigned, int), mach_port_deallocate(unsigned, unsigned), vm_deallocate(unsigned, ul, ul), pthread_create(void **, const void *, void *(*)(void *), void *), pthread_detach(void *), usleep(unsigned); extern unsigned mach_thread_self(void);
static void *pr_watek(void *u)
{
	(void)u; unsigned ja = mach_thread_self();
	while (__atomic_load_n(&pr_stan, __ATOMIC_ACQUIRE) == 1) {
		unsigned *t, n; if (task_threads(mach_task_self_, &t, &n)) break;
		for (int r = 0; r < (WATKI ? 2000 : 20) && pr_stan == 1; r++) { for (unsigned k = 0; k < (WATKI ? 1 : n); k++) { unsigned b[10], c = 10; if (t[k] != ja && !thread_info(t[k], 3, b, &c) && b[6] == 1) __pthread_kill(t[k], 27); } usleep(WATKI ? 350 : 900); }	/* THREAD_BASIC_INFO, TH_STATE_RUNNING */
		for (unsigned k = 0; k < n; k++) mach_port_deallocate(mach_task_self_, t[k]);
		vm_deallocate(mach_task_self_, (ul)t, n * 4ul);
	}
	return 0;
}
static void pr_sygnal(int s, void *i, void *u)
{
	(void)s; (void)i; int n = __atomic_fetch_add(&pr_n, 1, __ATOMIC_RELAXED);
	if (n >= PROBEK) { if (n == PROBEK) __atomic_store_n(&pr_stan, 2, __ATOMIC_RELEASE); return; }
	const u64 *ss = (const u64 *)(*(char **)((char *)u + 48) + 16); u64 fp = ss[29], lr = ss[30], sp = ss[31], pc = ss[32];
	u64 ja; __asm__ volatile ("mrs %0, tpidrro_el0" : "=r"(ja));		/* bez pthread_*: w obsłudze sygnału potrafią przerwać proces */
	int er = *__error(); u64 str = sp >> 14;
	probka *p = &pr[n]; u64 cp; __asm__ volatile ("mrs %0, tpidr_el0" : "=r"(cp)); p->w = (ja & ~7ull) | (cp & 7);		/* numer rdzenia */ u64 cz; __asm__ volatile ("mrs %0, cntvct_el0" : "=r"(cz)); p->pc[0] = (pc & 0x7fffffffffull) | cz / 19200 << 39;	/* górne 25 bitów: ms zegara */ p->pc[1] = lr;
	for (int k = 2; k < GLEB; k++) {
		if (fp < sp || fp - sp > 1u << 20 || fp & 15) break;
		if (fp >> 14 != str) { char w = 0; if (mincore((void *)(fp & ~16383ull), 16384, &w) || !(w & 1)) break; str = fp >> 14; }
		p->pc[k] = ((u64 *)fp)[1] & 0x7fffffffffull; u64 g = ((u64 *)fp)[0]; if (g <= fp) break; fp = g;
	}
	*__error() = er;
}
static void profil(void)	/* wołane z nakładki, w zwykłym miejscu, nie w obsłudze sygnału */
{
	static unsigned licz; int st = __atomic_load_n(&pr_stan, __ATOMIC_ACQUIRE);
	if (st == 1 || (__atomic_fetch_add(&licz, 1, __ATOMIC_RELAXED) & 255)) return;
	if (st == 2) {
		__atomic_store_n(&pr_stan, 0, __ATOMIC_RELEASE);
		int f = open("/private/var/local/profil-obrazy.txt", 0x601, 0666); char b[1200];
		for (unsigned k = 0; k < _dyld_image_count(); k++) { const char *im = _dyld_get_image_name(k); if (im && strlen(im) < 1000) write(f, b, (ul)snprintf(b, sizeof(b), "%p %s\n", _dyld_get_image_header(k), im)); }
		close(f); f = open("/private/var/local/profil.bin", 0x601, 0666); write(f, pr, sizeof(probka) * PROBEK); close(f); return;
	}
	if (access("/private/var/local/profil-start", 0) || unlink("/private/var/local/profil-start")) return;
	if (!pr) pr = calloc(PROBEK + 1, sizeof(probka)); else for (int k = 0; k < PROBEK; k++) for (int j = 0; j < GLEB; j++) pr[k].pc[j] = 0;
	if (!pr) return;
	pr_n = 0; struct { void *h; unsigned m; int f; } a = { (void *)pr_sygnal, 0, 0x42 }; sigaction(27, &a, 0);	/* SA_SIGINFO | SA_RESTART */
	__atomic_store_n(&pr_stan, 1, __ATOMIC_RELEASE); void *w; if (!pthread_create(&w, 0, pr_watek, 0)) pthread_detach(w);
}

/* Profil innego procesu niż backboardd: gdy przy ładowaniu nakładki istnieje plik profil-NAZWA, własny wątek czeka na profil-start-inny, a kończy na profil-stop. */
static void *pr_pilot(void *u)
{
	(void)u; char b[1200];
	for (;; usleep(50000)) {
		if (access("/private/var/local/profil-start-inny", 0) || unlink("/private/var/local/profil-start-inny")) continue;
		if (!pr) pr = calloc(PROBEK + 1, sizeof(probka)); if (!pr) return 0;
		for (int k = 0; k < PROBEK; k++) { pr[k].w = 0; for (int j = 0; j < GLEB; j++) pr[k].pc[j] = 0; }
		pr_n = 0; struct { void *h; unsigned m; int f; } a = { (void *)pr_sygnal, 0, 0x42 }; sigaction(27, &a, 0);
		__atomic_store_n(&pr_stan, 1, __ATOMIC_RELEASE); void *w; if (!pthread_create(&w, 0, pr_watek, 0)) pthread_detach(w);
		while (__atomic_load_n(&pr_stan, __ATOMIC_ACQUIRE) == 1 && access("/private/var/local/profil-stop", 0)) usleep(20000);
		__atomic_store_n(&pr_stan, 0, __ATOMIC_RELEASE); unlink("/private/var/local/profil-stop"); usleep(50000);
		int f = open("/private/var/local/profil-obrazy.txt", 0x601, 0666);
		for (unsigned k = 0; k < _dyld_image_count(); k++) { const char *im = _dyld_get_image_name(k); if (im && strlen(im) < 1000) write(f, b, (ul)snprintf(b, sizeof(b), "%p %s\n", _dyld_get_image_header(k), im)); }
		close(f); f = open("/private/var/local/profil.bin", 0x601, 0666); write(f, pr, sizeof(probka) * PROBEK); close(f);
	}
}
__attribute__((constructor)) static void pr_start(void)
{
	char b[200]; snprintf(b, sizeof(b), "/private/var/local/profil-%s", getprogname());
	void *w; if (strcmp(getprogname(), "backboardd") && !access(b, 0) && !pthread_create(&w, 0, pr_pilot, 0)) pthread_detach(w);
}
