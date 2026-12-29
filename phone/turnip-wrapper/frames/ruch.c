/* ruch Y SEKUNDY : co 2 ms czyta wiersz Y z pamięci panelu (tylko odczyt) i zapisuje na wyjście każdą zmianę: czas ns (8 B) + 1080 pikseli */
typedef unsigned long long u64; typedef unsigned long ul;
extern int open(const char *, int, ...); extern long pread(int, void *, ul, long long), write(int, const void *, ul); extern int atoi(const char *), usleep(unsigned), memcmp(const void *, const void *, ul); extern void *malloc(ul); extern u64 clock_gettime_nsec_np(int);
extern int proc_pid_rusage(int, int, void *);
#define W 4320ul
/* kto SEKUNDY PID... : co 2 ms łączny czas procesora podanych procesów (tiki) + czas zmiany wiersza 815 */
static int kto(int c, char **v)
{
	int f = open("/dev/pmem", 0), np = c - 3; if (f < 0 || np > 6) return 2;
	ul n = 0, max = 4000; u64 *b = malloc(max * 64), k = clock_gettime_nsec_np(8) + 1000000000ull * (u64)atoi(v[2]), t; char *w = malloc(2 * W); u64 r[64];
	while (n < max && (t = clock_gettime_nsec_np(8)) < k) {
		u64 *p = b + n * 8; p[0] = t; pread(f, w + (n & 1) * W, W, 0x9d000000ll + 4352ll * 815); p[1] = n && memcmp(w, w + W, W) ? 1 : 0;
		for (int i = 0; i < 6; i++) { p[2 + i] = 0; if (i < np && !proc_pid_rusage(atoi(v[3 + i]), 0, r)) p[2 + i] = r[2] + r[3]; }
		n++; usleep(1500);
	}
	for (ul o = 0, z = n * 64; o < z;) { long x = write(1, (char *)b + o, z - o); if (x <= 0) return 4; o += (ul)x; }
	return 0;
}
extern int socket(int, int, int), connect(int, const void *, unsigned), close(int), snprintf(char *, ul, const char *, ...); extern ul strlen(const char *);
/* s ILE GEST POWROT [WIERSZ] : ILE razy GEST (składnia dotyk.py) przez port 2223 na telefonie; czas do pierwszej zmiany na ekranie, klatki w 400 ms, najdłuższa przerwa */
static int gest(const char *g)
{
	struct { unsigned char l, r; unsigned short p; unsigned a; char z[8]; } a = { 16, 2, 0xaf08, 0x0100007f, { 0 } }; int s = socket(2, 1, 0); char b[128];
	if (s < 0 || connect(s, &a, 16)) return -1;
	int n = snprintf(b, sizeof(b), "CMD %s\n", g); write(s, b, (ul)n); return s;
}
static int start(int c, char **v)
{
	int f = open("/dev/pmem", 0); long long pa = 0x9d000000ll + 4352ll * (c > 5 ? atoi(v[5]) : 815); static char w[2][W]; if (f < 0) return 2;
	for (int i = 0; i < atoi(v[2]); i++) {
		int k = 0, ile = 0; pread(f, w[0], W, pa); u64 t0 = clock_gettime_nsec_np(8), t, pop = 0, max = 0, pierw = 0; int s = gest(v[3]); if (s < 0) return 3;
		while ((t = clock_gettime_nsec_np(8)) < t0 + 900000000ull) {
			k ^= 1; pread(f, w[k], W, pa);
			if (memcmp(w[0], w[1], W)) { if (!pierw) pierw = t; else { if (t - pop > max && t - pierw < 400000000ull) max = t - pop; } pop = t; if (t - pierw < 400000000ull) ile++; }
			usleep(700);
		}
		close(s); char b[96]; int n = snprintf(b, sizeof(b), "%llu %d %llu\n", pierw ? (pierw - t0) / 100000 : 0, ile, max / 100000); write(1, b, (ul)n);
		s = gest(v[4]); usleep(1300000); close(s);
	}
	return 0;
}
int main(int c, char **v)
{
	if (c < 3) return 1;
	if (v[1][0] == 'k') return kto(c, v);
	if (v[1][0] == 's' && c > 4) return start(c, v);
	int f = open("/dev/pmem", 0); if (f < 0) return 2;
	long long pa = 0x9d000000ll + 4352ll * atoi(v[1]); ul max = 900, n = 0; char *b = malloc(max * (W + 8)); u64 k = clock_gettime_nsec_np(8) + 1000000000ull * (u64)atoi(v[2]), t;
	while (n < max && (t = clock_gettime_nsec_np(8)) < k) {
		char *p = b + n * (W + 8); if (pread(f, p + 8, W, pa) != (long)W) return 3;
		*(u64 *)p = t; if (!n || memcmp(p + 8, p - W, W)) n++;
		usleep(1500);
	}
	for (ul o = 0, z = n * (W + 8); o < z;) { long w = write(1, b + o, z - o); if (w <= 0) return 4; o += (ul)w; }
	return 0;
}
