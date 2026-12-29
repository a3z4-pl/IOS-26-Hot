/*
 * Xiaomi Mi 9: less power, and so less heat, while nothing moves. The stock kernel keeps the memory bus at its top level
 * and the GPU at its boot clock for good, and its CPU governor (sweet_cpufreq.c) never leaves the top clocks while the
 * clock icon's second hand draws 10 frames a second.
 *
 *  - The CPU governor stays, but only touches, keys, 4 frames within 200 ms or two busy cores count as activity, and its
 *    screen-on idle clocks are 941 / 1056 / 1056 MHz.
 *  - A thread follows the governor: while it is out of its top tier, the DDR and memory NoC votes and the GPU's clock
 *    (257 MHz) are low; both go back up as soon as something happens.
 *
 * inject-touch.py redirects the four calls of sweet_cpufreq_boost / sweet_cpufreq_note_swap here.
 * cepcalm=0: as before. cepddr=N: the low bus vote (default 0x800 of 0x3fff). cepgpu=N: the low GPU level (1..6, 0: keep).
 */
extern volatile int osm_cur_tier;               /* 0 screen off, 1 idle, 2 active */
extern volatile bool osm_dyn_ready;
extern vm_offset_t osm_base[3];
extern unsigned osm_tier_idx[3][3], osm_tier_mhz[3][3];
extern volatile bool gpu_ready;
extern struct a6_gpu gpu;
extern cep_mtx_t sweet_gpu_lock;
extern char realhost[];
void sweet_cpufreq_boost(void);
void sweet_cpufreq_note_swap(void);
int sweet_rpmh_write(const char *res, unsigned n, const uint32_t *offsets, const uint32_t *values);
uint32_t a6_rd(uint64_t pa);
void a6_wr(uint64_t pa, uint32_t v);
void a6_delay_us(unsigned us);
int host_statistics(void *host, int flavor, int *info, unsigned *count);
wait_result_t assert_wait_timeout(void *event, int interruptible, uint32_t interval, uint32_t scale);

#define CALM_ACTIVE     2
#define CALM_FAST_ABS   (19200000ull / 5)       /* 4 frames within 200 ms */
#define CALM_BUSY       50u                     /* 10 ms ticks in 250 ms: two cores */

static volatile bool calm_on, calm_low;
static uint32_t calm_ddr = 0x800, calm_gpu = 1, calm_gpu_top = 6;
static volatile uint64_t calm_swap[4];
static volatile unsigned calm_swaps;

static void
calm_act(void)
{
	sweet_cpufreq_boost();
	if (calm_low) {
		thread_wakeup_prim((void *)&calm_low, 0, 0);
	}
}

void
cepheus_calm_touch(void)
{
	calm_act();
}

void
cepheus_calm_submit(void)
{
	if (!calm_on) {
		sweet_cpufreq_boost();
	}
}

void
cepheus_calm_swap(void)
{
	if (!calm_on) {
		sweet_cpufreq_note_swap();
		return;
	}
	uint64_t now = mach_absolute_time();
	unsigned n = calm_swaps++ & 3;
	uint64_t old = calm_swap[(n + 1) & 3];          /* three frames ago */

	calm_swap[n] = now;
	if (old && now - old < CALM_FAST_ABS) {
		calm_act();
	}
}

/* ---- the GPU's clock: a perf vote to the GMU, as gmu_hfi() sends it at power-up (whose hfi_send() takes no message) ---- */

#define CALM_G2H_CLR    0x2c7e644ull
#define CALM_G2H_INFO   0x2c7e648ull
#define CALM_H2G_SET    0x2c7e650ull
#define CALM_HFI(g)     (*(uint64_t *)(g) + 0x95000)            /* struct a6_gpu: pool_pa */
#define CALM_SEQ(g)     (((uint32_t *)(g))[8])                  /* ... hfi_seq */
#define CALM_QHDR(g, q) (CALM_HFI(g) + 24 + 48 * (q))
#define CALM_QDATA(g, q) (CALM_HFI(g) + 0x1000 * ((q) + 1))
#define CALM_QSIZE      1024u

static int
calm_gpu_vote(uint32_t level)
{
	struct a6_gpu *g = &gpu;
	int rc = -1;

	lck_mtx_lock(&sweet_gpu_lock);
	uint32_t seq = ++CALM_SEQ(g), msg[4] = { seq << 20 | 4u << 8 | 30u, 1, level, 0 };
	uint32_t w = a6_rd(CALM_QHDR(g, 0) + 44);
	if (w >= CALM_QSIZE) {
		goto out;
	}
	for (unsigned i = 0; i < 4; i++, w = (w + 1) % CALM_QSIZE) {
		a6_wr(CALM_QDATA(g, 0) + 4 * w, msg[i]);
	}
	for (; w % 4; w = (w + 1) % CALM_QSIZE) {
		a6_wr(CALM_QDATA(g, 0) + 4 * w, 0xfafafafa);
	}
	a6_wr(CALM_QHDR(g, 0) + 44, w);
	a6_wr(CALM_H2G_SET, 1);
	for (unsigned t = 0; t < 500; t++) {            /* 10 ms */
		if (a6_rd(CALM_G2H_INFO) & 1) {
			a6_wr(CALM_G2H_CLR, 1);
			uint64_t h = CALM_QHDR(g, 1);
			for (unsigned k = 0; k < 64 && a6_rd(h + 40) != a6_rd(h + 44); k++) {
				uint32_t r = a6_rd(h + 40) % CALM_QSIZE, hdr = a6_rd(CALM_QDATA(g, 1) + 4 * r);
				uint32_t n = hdr >> 8 & 0xff, a[3] = { 0, 0, 0 };
				for (uint32_t i = 0; i < 3 && i < n; i++) {
					a[i] = a6_rd(CALM_QDATA(g, 1) + 4 * ((r + i) % CALM_QSIZE));
				}
				a6_wr(h + 40, (r + (n ? (n + 3) & ~3u : 4)) % CALM_QSIZE);
				if ((hdr & 0xff) != 100 && a[1] >> 20 == (seq & 0xfff)) {
					rc = (int)a[2];
					goto out;
				}
			}
		}
		a6_delay_us(20);
	}
out:
	lck_mtx_unlock(&sweet_gpu_lock);
	return rc;
}

static int
calm_bus_vote(uint32_t v)
{
	uint32_t off = 0, val = 1u << 30 | 1u << 29 | v << 14 | v;
	static const char *const bcm[] = { "MC0", "SH0" };

	for (unsigned i = 0; i < 2; i++) {
		int rc = EBUSY;
		for (unsigned k = 0; k < 50 && rc == EBUSY; k++) {      /* someone else is voting (wland): a moment later */
			rc = sweet_rpmh_write(bcm[i], 1, &off, &val);
			if (rc == EBUSY) {
				a6_delay_us(100);
			}
		}
		if (rc) {
			return rc;
		}
	}
	return 0;
}

static uint32_t
calm_ticks(void)
{
	int t[4] = { 0, 0, 0, 0 };                      /* user, system, idle, nice */
	unsigned n = 4;
	return host_statistics(realhost, 3, t, &n) ? 0 : (uint32_t)t[0] + (uint32_t)t[1] + (uint32_t)t[3];
}

static void
calm_thread(__unused void *arg, __unused wait_result_t wr)
{
	static const struct { unsigned idx, lval; } want[3] = { { 7, 49 }, { 3, 55 }, { 2, 55 } };
	uint64_t last = 0, since = 0, low_ms = 0;
	uint32_t ticks = 0, turns = 0;

	IOSleep(50000);                                 /* the governor holds the top clocks for 45 s after boot */
	if (!osm_dyn_ready || !gpu_ready) {
		printf("cepheus calm: no governor or no GPU, off\n");
		return;
	}
	for (unsigned c = 0; c < 3; c++) {
		uint32_t row = *(volatile uint32_t *)(osm_base[c] + 0x110 + 32 * want[c].idx);
		if (row >> 30 && (row & 0xff) == want[c].lval) {
			osm_tier_mhz[c][1] = want[c].lval * 19200 / 1000;
			osm_tier_idx[c][1] = want[c].idx;
		} else {
			printf("cepheus calm: cluster %u row %u is %#x, idle clock kept\n", c, want[c].idx, row);
		}
	}
	calm_on = true;
	printf("cepheus calm: on, bus %#x, GPU level %u\n", calm_ddr, calm_gpu);
	for (;;) {
		bool low = osm_cur_tier != CALM_ACTIVE;
		uint64_t now = mach_absolute_time();
		if (low != calm_low) {
			int bus = 0, gfx = 0;
			calm_low = low;
			if (!low) {
				low_ms += (now - since) / 19200;
				bus = calm_bus_vote(0x3fff);
			}
			if (calm_gpu) {
				gfx = calm_gpu_vote(low ? calm_gpu : calm_gpu_top);
			}
			if (low) {
				since = now;
				bus = calm_bus_vote(calm_ddr);
			}
			turns++;
			if (turns <= 6 || turns % 100 == 0 || bus || gfx) {
				printf("cepheus calm: %s, bus %d, GPU %d, %llu us, turn %u, low for %llu s so far\n", low ? "low" : "up",
				    bus, gfx, (mach_absolute_time() - now) * 10 / 192, turns, low_ms / 1000);
			}
			if (bus || gfx) {                       /* something does not answer: everything up again, for good */
				calm_on = false;
				(void)calm_bus_vote(0x3fff);
				if (calm_gpu) {
					(void)calm_gpu_vote(calm_gpu_top);
				}
				calm_low = false;
				printf("cepheus calm: off\n");
				return;
			}
		}
		if (now - last >= 19200000 / 4) {
			uint32_t t = calm_ticks();
			if (last && t - ticks >= CALM_BUSY && now - last < 19200000 / 2) {
				sweet_cpufreq_boost();
			}
			ticks = t;
			last = now;
		}
		assert_wait_timeout((void *)&calm_low, 0, calm_low ? 100 : 250, NSEC_PER_MSEC);
		thread_block(NULL);
	}
}

static void
cepheus_calm_init(void)
{
	uint32_t on = 1;
	thread_t t;

	PE_parse_boot_argn("cepcalm", &on, sizeof(on));
	PE_parse_boot_argn("cepddr", &calm_ddr, sizeof(calm_ddr));
	PE_parse_boot_argn("cepgpu", &calm_gpu, sizeof(calm_gpu));
	PE_parse_boot_argn("sweetgpufreq", &calm_gpu_top, sizeof(calm_gpu_top));
	calm_ddr &= 0x3fff;
	if (calm_gpu > 6) {
		calm_gpu = 1;
	}
	if (calm_gpu_top < 1 || calm_gpu_top > 6) {
		calm_gpu_top = 6;
	}
	if (on && kernel_thread_start(calm_thread, NULL, &t) == KERN_SUCCESS) {
		thread_deallocate(t);
	}
}

