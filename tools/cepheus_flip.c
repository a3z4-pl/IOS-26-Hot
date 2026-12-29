/*
 * Xiaomi Mi 9: frames without tearing. The stock present scales iOS's frame straight into the memory the panel is being
 * sent from, on a 16.667 ms timer that knows nothing of the panel. Here the GPU draws into a buffer that is not shown, a
 * thread points the display engine at it once the GPU is done, and the timer follows the panel's own refresh.
 *
 *  - Three buffers in cont_splash_region (0x9c000000..0x9e400000). The display's SMMU context has its MMU off, so the
 *    engine reads any of them. ABL uses one pipe (VIG0) for the whole width: one address register, latched by the
 *    hardware between two frames when CTL_0's flush bit 0 is written; the bit reads back 0 once that has happened.
 *  - The tear-check counter of INTF_1 restarts at 2340 with every TE pulse and counts 136 cycles of 19.2 MHz a step,
 *    the same clock as mach_absolute_time().
 *
 * inject-touch.py redirects three calls here: a6_blit_ib and a6_submit_ib_async in sweet_gpu_present, and
 * mach_absolute_time in AppleCLCD::vsyncFired. cepflip=0: one buffer as before. cepvsync=US: the timer fires that long
 * after TE (default 1000), 0: free-running as before.
 */
struct a6_gpu;
struct a6_blit {
	uint64_t src_iova; uint32_t src_w, src_h, src_pitch, sx, sy, sw, sh;
	uint64_t dst_iova; uint32_t dst_pitch, dx, dy, dw, dh;
	bool filter, blend, clip; uint32_t cx0, cy0, cx1, cy1;
};
uint32_t a6_blit_ib(const struct a6_gpu *g, const struct a6_blit *b, uint32_t *dw);
uint32_t a6_submit_ib_async(struct a6_gpu *g, uint64_t iova, uint32_t dwords, unsigned timeout_ms);
bool a6_fence_done(const struct a6_gpu *g, uint32_t fence);
void a6_tlb_flush(const struct a6_gpu *g);
int a6_read(uint64_t pa, void *buf, size_t len);
int a6_write(uint64_t pa, const void *buf, size_t len);
vm_offset_t ml_io_map_unmappable(vm_offset_t pa, vm_size_t size, unsigned int flags);
typedef struct cep_mtx cep_mtx_t;
extern char sweet_gpu_grp[];
cep_mtx_t *lck_mtx_alloc_init(void *grp, void *attr);
void lck_mtx_lock(cep_mtx_t *);
void lck_mtx_unlock(cep_mtx_t *);
wait_result_t assert_wait(void *event, int interruptible);
wait_result_t thread_block(void *continuation);
kern_return_t thread_wakeup_prim(void *event, int one_thread, int result);
void sched_set_kernel_thread_priority(thread_t thread, int priority);

#define FLIP_N          3
#define FLIP_SIZE       0xa00000ull             /* 4352 * 2340, in 2 MB blocks */
#define FLIP_GVA_FB     0x20000000ull           /* A6_GVA_FB */
#define FLIP_GVA(k)     (FLIP_GVA_FB + 0x1000000ull * (k))
#define FLIP_BLOCK      ((1u << 10) | (3u << 8) | (1u << 6) | 1u)       /* as map_gpu_low() */
#define FLIP_L2_OFF     0x101000ull             /* A6_OFF_GT_L2 */
#define FLIP_MDP        0x0ae00000ull
#define FLIP_CTL0_FLUSH (0x2018 / 4)
#define FLIP_VIG0_ADDR  (0x5014 / 4)
#define FLIP_VIG1_SIZE  (0x7000 / 4)
#define FLIP_TE_COUNT   (0x6ba98 / 4)
#define FLIP_LINE0      2340u
#define FLIP_LINE_ABS   136u
#define FLIP_PERIOD     320000u                 /* 1/60 s in 19.2 MHz */

/* AppleCLCD, from the disassembly of AppleCLCD::start and ::vsyncFired; checked in cepheus_flip_setup() */
#define CLCD_NEXT(fb)   (*(volatile uint64_t *)((fb) + 160))
#define CLCD_PERIOD(fb) (*(volatile uint64_t *)((fb) + 168))
#define CLCD_PHYS(fb)   (*(volatile uint64_t *)((fb) + 200))
#define CLCD_PIXELS(fb) (*(volatile uintptr_t *)((fb) + 256))
#define CLCD_TICKS(fb)  (*(volatile uint32_t *)((fb) + 3696))   /* fFlushTicks: 1 = frames are presented as they come */

static const uint32_t flip_pa[FLIP_N] = { 0x9d000000u, 0x9c000000u, 0x9da00000u };
static volatile uint32_t *flip_mdp;
static uintptr_t flip_kva[FLIP_N];
static cep_mtx_t *flip_lock;
static uint8_t *volatile flip_fb;               /* the AppleCLCD, noted by the timer */
static struct a6_gpu *flip_gpu;
static int flip_state;                          /* 0: not tried, 1: on, -1: off */
static int flip_front, flip_latching = -1, flip_draw = -1;
static struct { int buf; uint32_t fence; } flip_q[FLIP_N];
static int flip_qn, flip_idle;
static uint32_t flip_shown, flip_held, flip_replaced;

static void
flip_put(unsigned reg, uint32_t v)
{
	__asm__ volatile ("dsb sy" ::: "memory");
	flip_mdp[reg] = v;
	__asm__ volatile ("dsb sy" ::: "memory");
}

/* With flip_lock: has the display engine taken the buffer it was last pointed at? */
static bool
flip_latched(void)
{
	if (flip_latching >= 0) {
		if (flip_mdp[FLIP_CTL0_FLUSH] & 1u) {
			return false;
		}
		flip_front = flip_latching;
		flip_latching = -1;
	}
	return true;
}

/*
 * With flip_lock: a frame that comes while no buffer is free stays with AppleCLCD (fDirty) until a later tick, by which
 * time a newer one may have taken its place. Drawing over a waiting buffer instead would put its end off every time.
 */
static void
flip_gate(void)
{
	int used = 1 + (flip_latching >= 0) + flip_qn;

	if (used >= FLIP_N && CLCD_TICKS(flip_fb) == 1) {
		CLCD_TICKS(flip_fb) = 0x7fffffff;
		flip_held++;
	} else if (used < FLIP_N) {
		CLCD_TICKS(flip_fb) = 1;
	}
}

/* Shows finished buffers in their order, one a refresh. Looks every 0.25 ms while the GPU works on one, sleeps otherwise. */
static void
flip_thread(__unused void *arg, __unused wait_result_t w)
{
	sched_set_kernel_thread_priority(current_thread(), 90);
	for (;;) {
		lck_mtx_lock(flip_lock);
		if (flip_qn == 0) {
			flip_idle = 1;
			assert_wait(&flip_qn, 0);
			lck_mtx_unlock(flip_lock);
			thread_block(NULL);
			continue;
		}
		bool done = flip_latched() && a6_fence_done(flip_gpu, flip_q[0].fence);
		if (done) {
			int buf = flip_q[0].buf;
			flip_put(FLIP_VIG0_ADDR, flip_pa[buf]);
			flip_put(FLIP_CTL0_FLUSH, 1);
			flip_latching = buf;
			CLCD_PIXELS(flip_fb) = flip_kva[buf];   /* what the CPU draws to (fade, fallback) is what is seen */
			flip_qn--;
			for (int i = 0; i < flip_qn; i++) {
				flip_q[i] = flip_q[i + 1];
			}
			if (++flip_shown == 1 || flip_shown % 18000 == 0) {
				printf("cepheus flip: %u shown, %u times full, %u redrawn, timer period %llu\n", flip_shown, flip_held,
				    flip_replaced, CLCD_PERIOD(flip_fb));
			}
		}
		flip_gate();
		lck_mtx_unlock(flip_lock);
		if (!done) {
			delay_for_interval(250, 1000);
		}
	}
}

/* With the GPU's lock held, by the first present */
static int
cepheus_flip_setup(struct a6_gpu *g)
{
	uint8_t *fb = flip_fb;
	uint32_t on = 1;
	thread_t th;

	PE_parse_boot_argn("cepflip", &on, sizeof(on));
	if (!on || fb == NULL) {
		return on ? 0 : -1;
	}
	flip_mdp = (volatile uint32_t *)ml_io_map_unmappable(FLIP_MDP, 0x200000, 7);    /* VM_WIMG_IO */
	flip_kva[0] = CLCD_PIXELS(fb);
	if (flip_mdp == NULL || CLCD_PHYS(fb) != flip_pa[0] || CLCD_TICKS(fb) != 1 || flip_kva[0] == 0 ||
	    flip_mdp[FLIP_VIG0_ADDR] != flip_pa[0] || flip_mdp[FLIP_VIG1_SIZE] != 0) {
		printf("cepheus flip: not the display setup expected, off\n");
		return -1;
	}
	for (int k = 1; k < FLIP_N; k++) {
		flip_kva[k] = ml_io_map_unmappable(flip_pa[k], FLIP_SIZE, 6);           /* VM_WIMG_WCOMB */
		if (flip_kva[k] == 0) {
			return -1;
		}
		volatile uint64_t *p = (volatile uint64_t *)flip_kva[k];
		for (size_t i = 0; i < FLIP_SIZE / 8; i++) {
			p[i] = 0;
		}
	}
	flip_lock = lck_mtx_alloc_init(sweet_gpu_grp, NULL);
	flip_gpu = g;
	if (flip_lock == NULL || kernel_thread_start(flip_thread, NULL, &th) != KERN_SUCCESS) {
		return -1;
	}
	thread_deallocate(th);
	printf("cepheus flip: on, three buffers\n");
	return 1;
}

/* The buffers in the GPU's tables, beside the first one's blocks (written again if a GPU restart rebuilt them) */
static void
flip_map(struct a6_gpu *g)
{
	uint64_t l2 = *(const uint64_t *)g + FLIP_L2_OFF, e = 0;       /* a6_gpu starts with pool_pa */
	bool wrote = false;

	for (int k = 1; k < FLIP_N; k++) {
		uint64_t at = l2 + 8 * (FLIP_GVA(k) >> 21 & 0x1ff);
		a6_read(at, &e, 8);
		if (e == (flip_pa[k] | FLIP_BLOCK)) {
			continue;
		}
		for (uint64_t o = 0; o < FLIP_SIZE; o += 0x200000) {
			e = (flip_pa[k] + o) | FLIP_BLOCK;
			a6_write(at + 8 * (o >> 21), &e, 8);
		}
		wrote = true;
	}
	if (wrote) {
		a6_tlb_flush(g);
	}
}

/* A buffer nobody shows or waits for; if there is none, the newest waiting one is drawn over */
static int
flip_pick(void)
{
	int buf = -1;

	lck_mtx_lock(flip_lock);
	(void)flip_latched();
	for (int k = 0; k < FLIP_N && buf < 0; k++) {
		buf = k == flip_front || k == flip_latching ? -1 : k;
		for (int i = 0; i < flip_qn && buf >= 0; i++) {
			if (flip_q[i].buf == k) {
				buf = -1;
			}
		}
	}
	if (buf < 0) {          /* three buffers, at most two in use by the display: something is waiting */
		buf = flip_q[--flip_qn].buf;
		flip_replaced++;
	}
	lck_mtx_unlock(flip_lock);
	return buf;
}

uint32_t
cepheus_flip_blit(struct a6_gpu *g, const struct a6_blit *b, uint32_t *dw)
{
	if (b->dst_iova != FLIP_GVA_FB || flip_state < 0) {
		return a6_blit_ib(g, b, dw);
	}
	if (flip_state == 0 && (flip_state = cepheus_flip_setup(g)) <= 0) {
		return a6_blit_ib(g, b, dw);
	}
	if (flip_draw < 0) {
		flip_map(g);
		flip_draw = flip_pick();
	}
	struct a6_blit c = *b;
	c.dst_iova = FLIP_GVA(flip_draw);
	return a6_blit_ib(g, &c, dw);
}

uint32_t
cepheus_flip_submit(struct a6_gpu *g, uint64_t iova, uint32_t dwords, unsigned timeout_ms)
{
	uint32_t fence = a6_submit_ib_async(g, iova, dwords, timeout_ms);

	if (flip_state > 0 && flip_draw >= 0 && fence) {
		lck_mtx_lock(flip_lock);
		flip_q[flip_qn].buf = flip_draw;
		flip_q[flip_qn++].fence = fence;
		int wake = flip_idle;
		flip_idle = 0;
		flip_gate();
		lck_mtx_unlock(flip_lock);
		flip_draw = -1;
		if (wake) {
			thread_wakeup_prim(&flip_qn, 0, 0);
		}
	}
	return fence;
}

/*
 * First thing in the display timer: keeps its grid at TE + cepvsync and its period at the panel's, and answers with the
 * grid's time, so that Core Animation sees even frame times.
 */
uint64_t
cepheus_flip_now(uint8_t *fb)
{
	static int phase = -1;
	static uint64_t te_first, te_last;
	static uint32_t te_n;
	uint64_t now = mach_absolute_time(), period = CLCD_PERIOD(fb);

	flip_fb = fb;
	if (phase < 0) {
		uint32_t us = 1000;
		PE_parse_boot_argn("cepvsync", &us, sizeof(us));
		phase = us > 16000 ? 0 : (int)(us * 96 / 5);
	}
	if (flip_state <= 0 || period == 0) {
		return now;
	}
	lck_mtx_lock(flip_lock);
	(void)flip_latched();
	flip_gate();
	lck_mtx_unlock(flip_lock);
	uint32_t line = flip_mdp[FLIP_TE_COUNT] & 0xffff;
	uint64_t te = now - (uint64_t)(line - FLIP_LINE0) * FLIP_LINE_ABS;
	if (phase == 0 || line < FLIP_LINE0 || line > FLIP_LINE0 + 2 * FLIP_PERIOD / FLIP_LINE_ABS) {
		return now;                             /* no TE: the timer runs on by itself */
	}
	/* the panel's period, over about a second */
	if (te_first == 0 || te - te_last > 8 * FLIP_PERIOD) {
		te_first = te;
		te_n = 0;
	} else {
		te_n += (uint32_t)((te - te_last + period / 2) / period);
		if (te_n >= 60) {
			uint64_t p = (te - te_first) / te_n;
			if (p > FLIP_PERIOD * 9 / 10 && p < FLIP_PERIOD * 11 / 10) {
				CLCD_PERIOD(fb) = period = (3 * period + p + 2) / 4;
			}
			te_first = te;
			te_n = 0;
		}
	}
	te_last = te;
	/* how far this tick's deadline is off the grid, -period/2..period/2; an eighth of it, at most 0.5 ms, comes off */
	int64_t P = (int64_t)period, d = (int64_t)(CLCD_NEXT(fb) - te) - phase;
	d %= P;
	d = d > P / 2 ? d - P : d < -P / 2 ? d + P : d;
	int64_t step = d / 8;
	step = step > 9600 ? 9600 : step < -9600 ? -9600 : step;
	uint64_t grid = CLCD_NEXT(fb) - (uint64_t)step;
	CLCD_NEXT(fb) = grid;
	int64_t late = (int64_t)(now - grid);
	return late > -(int64_t)FLIP_PERIOD / 4 && late < (int64_t)FLIP_PERIOD / 4 ? grid : now;
}

/*
 * AppleCLCD::presentGPU, called by AppleCLCD::present with one frame's record (surface ids at 0x54, layer mask at 0x104).
 * It only takes a mask with a single bit; for anything else present() copies the frame 1:1 with the CPU, which on a screen
 * smaller than the panel shows it shrunken between black bars. Core Animation at times sets the bits of two more layers
 * that have no surface (search with the keyboard dragged: mask 7, ids 1 and 2 zero): those are dropped here. Should more
 * than one layer with a surface ever come, the lowest, the whole screen, is scaled as usual, and the log says so.
 */
bool _ZN9AppleCLCD10presentGPUEPKh(void *clcd, const uint8_t *rec);

bool
cepheus_flip_present(void *clcd, uint8_t *rec)
{
	static uint32_t emptied, reduced;
	uint32_t *mask = (uint32_t *)(rec + 0x104), had = *mask, m = 0;

	for (uint32_t k = 0; k < 4; k++) {
		if ((had & (1u << k)) && *(const uint32_t *)(rec + 0x54 + 4 * k)) {
			m |= 1u << k;
		}
	}
	if (m && m != had) {
		if (emptied++ == 0) {
			printf("cepheus flip: layers without a surface dropped, mask %x -> %x\n", had, m);
		}
	}
	if (m & (m - 1)) {
		if ((reduced++ % 1000) == 0) {
			printf("cepheus flip: %u frames of several layers (mask %x, surfaces %u %u %u %u), only the lowest shown\n", reduced, m,
			    *(uint32_t *)(rec + 0x54), *(uint32_t *)(rec + 0x58), *(uint32_t *)(rec + 0x5c), *(uint32_t *)(rec + 0x60));
		}
		m &= -m;
	}
	if (m) {
		*mask = m;
	}
	return _ZN9AppleCLCD10presentGPUEPKh(clcd, rec);
}
