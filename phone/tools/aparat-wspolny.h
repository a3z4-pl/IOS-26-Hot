/*
 * Frames of the Mi 9 camera between the service that drives it (cepheus-aparat.c, root) and the capture stack's library.
 * POSIX shared memory AP_NAZWA: this header, then AP_SLOTY frames of AP_SLOT bytes from AP_DANE. A reader copies slot `najnowszy`
 * and checks kl[slot].nr before and after. The camera runs while a reader keeps `bicie` (mach_absolute_time) fresh.
 */
#define AP_NAZWA  "/mi9.aparat"
#define AP_MAGIA  0x4d493941u
#define AP_SLOTY  3u
#define AP_SLOT   15040512u		/* 918 pages of 16 KB, a frame is 15024000 */
#define AP_DANE   16384u
#define AP_ROZMIAR (AP_DANE + AP_SLOTY * AP_SLOT)
struct ap_klatka { unsigned long long nr, czas; unsigned linie, linia_ns, wzm, dlugosc, ostrosc, rez[7]; };	/* wzm: 256 = 1x; ostrosc: lens position + 1, 0 none */
struct ap_wspolna {
	volatile unsigned magia, najnowszy, stan, dl_min;		/* stan: 0 off, 1 frames, 2 it failed */
	volatile unsigned long long bicie, nr;
	volatile unsigned ust_nr, ust_linie, ust_wzm, ust_dl;		/* a reader's exposure: values first, then ust_nr + 1 */
	struct ap_klatka kl[AP_SLOTY];
	volatile int klient;						/* cameracaptured's pid: the service raises its memory limit */
	volatile unsigned af_nr, af_poz;				/* a reader's lens position: af_poz first, then af_nr + 1 */
};
