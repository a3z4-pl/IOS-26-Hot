/*
 * SpringBoard: wątek główny na najszybszy rdzeń (7: 2841 MHz, pozostałe szybkie 2419). Przerwa na początku i końcu otwierania aplikacji to
 * 140-300 ms samego liczenia w tym wątku, a system rozkładał go po czterech rdzeniach (najczęściej 4). Włącznik do pomiaru: /private/var/local/sb-rdzen.
 */
extern int pthread_main_np(void);
__attribute__((constructor)) static void rs_start(void)
{
	if (strcmp(getprogname(), "SpringBoard") || !pthread_main_np() || access("/private/var/local/sb-rdzen", 0)) return;
	int r = 7, e = sysctlbyname("kern.sched_thread_bind_cpu", 0, 0, &r, sizeof(r)); char b[80];
	snprintf(b, sizeof(b), "SpringBoard na rdzen 7: %d, errno %d", e, e ? *__error() : 0); dziennik(b);
}
