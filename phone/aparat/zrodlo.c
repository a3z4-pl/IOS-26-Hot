/* cam_*: frames of the service (cepheus-aparat.c) out of shared memory; asking for frames is what keeps the camera on */
#include "apple.h"
#include "kamera.h"
#include "../../cepheus/phone/tools/aparat-wspolny.h"
static struct ap_wspolna *W; static uint64_t dany; static pthread_mutex_t zamek = PTHREAD_MUTEX_INITIALIZER;
static uint64_t ms(uint64_t t) { static mach_timebase_info_data_t b; if (!b.denom) mach_timebase_info(&b); return t * b.numer / b.denom / 1000000; }
int cam_open(void)
{
	pthread_mutex_lock(&zamek);
	if (!W) {
		int f = shm_open(AP_NAZWA, O_RDWR, 0);
		void *m = f < 0 ? (void *)-1 : mmap(0, AP_ROZMIAR, 3, 1, f, 0);
		if (f >= 0) close(f);
		if (m != (void *)-1 && ((struct ap_wspolna *)m)->magia == AP_MAGIA) W = m;
	}
	if (W) { dany = W->nr; W->klient = getpid(); }		/* only cam_read keeps the camera on */
	pthread_mutex_unlock(&zamek);
	return W ? 1 : -1;
}
void cam_close(int h) { (void)h; }		/* the service stops the camera two seconds after the last request */
long cam_read(int h, void *cel, size_t ile)
{
	(void)h; uint64_t od = mach_absolute_time(); size_t dl = 5008u * 3000;
	for (;;) {
		uint64_t t = mach_absolute_time(); W->bicie = t;
		uint32_t s = W->najnowszy; struct ap_klatka k = *(struct ap_klatka *)&W->kl[s < AP_SLOTY ? s : 0]; __sync_synchronize();
		if (s < AP_SLOTY && k.nr > dany) {
			struct hakios_camera_frame *g = cel;
			*g = (struct hakios_camera_frame){ sizeof(*g), 4000, 3000, 5008, 0, 64, k.nr, k.czas, k.linie, k.linia_ns, k.wzm, 256, 4096, k.dlugosc, W->dl_min, W->dl_min * 5 / 4, 48, 1, k.ostrosc ? k.ostrosc - 1 : HAKIOS_CAMERA_NO_FOCUS, 1, HAKIOS_CAMERA_NONE, 0, "IMX586" };
			if (ile <= sizeof(*g)) return sizeof(*g);
			/*
			 * The service labels a frame with the exposure last written. The sensor has it in its picture three frames later (measured
			 * at a window: brightness over the label of three frames before is constant to 1 %). Taken at its word the exposure
			 * was corrected over and over for what was already on its way, and swung from black to white twice a second.
			 */
			static struct { uint64_t nr; uint32_t linie, wzm; } hist[8]; static unsigned hn;
			hist[hn++ & 7].nr = k.nr; hist[(hn - 1) & 7].linie = k.linie; hist[(hn - 1) & 7].wzm = k.wzm;
			for (unsigned i = 1; i <= 8 && i <= hn; i++) {
				unsigned q = (hn - i) & 7;
				if (hist[q].nr > k.nr) break;
				g->exposure_lines = hist[q].linie; g->gain = hist[q].wzm;
				if (hist[q].nr + 3 <= k.nr) break;
			}
			if (dl > ile - sizeof(*g)) dl = ile - sizeof(*g);
			memcpy(g + 1, (const char *)W + AP_DANE + s * AP_SLOT, dl); __sync_synchronize();
			if (*(volatile unsigned long long *)&W->kl[s].nr != k.nr) continue;	/* overtaken while copying */
			dany = k.nr; return (long)(sizeof(*g) + dl);
		}
		if (ms(t - od) > 1000) { errno = EAGAIN; return -1; }
		usleep(2000);
	}
}
long cam_write(int h, const void *co, size_t ile)
{
	const struct hakios_camera_command *c = co; (void)h;
	if (c->command == HAKIOS_CAMERA_EXPOSURE) { W->ust_linie = c->a; W->ust_wzm = c->b; W->ust_dl = c->c; __sync_synchronize(); W->ust_nr++; return (long)ile; }
	if (c->command == HAKIOS_CAMERA_FOCUS) { W->af_poz = c->a; __sync_synchronize(); W->af_nr++; return (long)ile; }
	errno = ENOTSUP; return -1;
}
