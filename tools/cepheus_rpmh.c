/*
 * Xiaomi Mi 9: when an RPMh vote counts as done. sweet_rpmh.c masks its TCS's interrupt, so the status bit it asks for
 * never shows (irq=0 in every log), and it then needs to have seen the TCS busy after the trigger. A vote that is over
 * before the first look ends in exactly the state of a good one (idle, command issued and complete) and was still called a
 * timeout: the TCS stayed quarantined until the next boot. That left the memory bus at the idle vote of cepheus_calm.c
 * (2.5 -> 8.8 ms per copied frame). Here the end state counts too once it has held for 200 us; a real timeout keeps the
 * quarantine. inject-touch.py sends the driver's calls of rh_send_cmds here.
 */
extern vm_offset_t rh_tcs;
extern unsigned rh_ncpt;
extern bool rh_poisoned;

#ifndef EIO
#define EIO             5
#define EINVAL          22
#define ETIMEDOUT       60
#endif
#define CR_STRIDE       0x2a0u
#define CR_CMD          0x14u
#define CR_GOOD         (1u << 8 | 1u << 16)    /* issued, complete */
#define CR_AMC          (1u << 16)
#define CR_TRIGGER      (1u << 24)
#define CR_HELD         (19200000ull / 5000)    /* 200 us */
#define CR_LIMIT        (19200000ull / 10)      /* 100 ms */

static uint32_t
cr_r(uint32_t off)
{
	uint32_t v = *(volatile uint32_t *)(rh_tcs + off);
	__asm__ volatile("dmb oshld" ::: "memory");
	return v;
}

static void
cr_w(uint32_t off, uint32_t v)
{
	__asm__ volatile("dmb oshst" ::: "memory");
	*(volatile uint32_t *)(rh_tcs + off) = v;
	__asm__ volatile("dsb osh" ::: "memory");
}

static bool
cr_set(uint32_t off, uint32_t v)
{
	cr_w(off, v);
	for (unsigned i = 0; i < 1000; i++) {
		if (cr_r(off) == v) {
			return true;
		}
		a6_delay_us(1);
	}
	return false;
}

static bool
cr_free(unsigned t)
{
	uint32_t b = t * CR_STRIDE, s = cr_r(b + 0x18);
	return s && s != 0xffffffffu && !cr_r(b + 0x14) && !cr_r(b + 0x1c) && !cr_r(b + 0x10) && !(cr_r(4) & 1u << t);
}

int
cepheus_rpmh_send(uint32_t address, unsigned n, const uint32_t *offsets, const uint32_t *values)
{
	static uint32_t late;
	unsigned t = 2;

	if (!n || n > 4 || n > rh_ncpt) {
		return EINVAL;
	}
	for (unsigned i = 2; i-- > 0;) {                /* the two ACTIVE sets */
		uint32_t b = i * CR_STRIDE, en = cr_r(b + 0x1c);
		if (en & ~((1u << rh_ncpt) - 1u)) {
			return EIO;
		}
		for (unsigned c = 0; c < rh_ncpt; c++) {
			if ((en & 1u << c) && (cr_r(b + 0x34 + c * CR_CMD) & ~15u) == address) {
				return EBUSY;
			}
		}
		if (cr_free(i)) {
			t = i;
		}
	}
	if (t > 1) {
		return EBUSY;
	}
	uint32_t b = t * CR_STRIDE, bit = 1u << t, mask = (1u << n) - 1u, irq_en = cr_r(0);
	if (irq_en == 0xffffffffu) {
		return EBUSY;
	}
	rh_poisoned = true;                             /* until this vote is known to be over */
	if (!cr_set(0, irq_en & ~bit)) {
		return EIO;
	}
	for (unsigned c = 0; c < n; c++) {
		uint32_t o = b + c * CR_CMD;
		if (!cr_set(o + 0x30, 8u | CR_GOOD) || !cr_set(o + 0x34, address + offsets[c]) || !cr_set(o + 0x38, values[c])) {
			return EIO;
		}
	}
	if (!cr_set(b + 0x10, mask) || !cr_set(b + 0x1c, mask) || !cr_set(b + 0x14, 0) || !cr_set(b + 0x14, CR_AMC)) {
		return EIO;
	}
	cr_w(b + 0x14, CR_AMC | CR_TRIGGER);

	uint64_t began = mach_absolute_time(), good = 0, now;
	bool busy = false, done = false;
	uint32_t idle, st = 0;
	do {
		bool all = true;
		idle = cr_r(b + 0x18);
		for (unsigned c = 0; c < n; c++) {
			st = cr_r(b + 0x3c + c * CR_CMD);
			all &= st != 0xffffffffu && (st & CR_GOOD) == CR_GOOD;
		}
		now = mach_absolute_time();
		all &= idle && idle != 0xffffffffu;
		busy |= !all;
		if (!all) {
			good = 0;
		} else if (busy) {
			done = true;
		} else if (!good) {
			good = now;
		} else if (now - good >= CR_HELD) {
			done = true;
			if (late++ < 4 || late % 100 == 0) {
				printf("cepheus rpmh: vote %#x was over before the first look (%u times)\n", address, late);
			}
		}
		if (!done) {
			a6_delay_us(1);
		}
	} while (!done && now - began < CR_LIMIT);
	if (!done) {
		printf("cepheus rpmh: vote %#x: no answer, idle %#x control %#x status %#x; no more votes\n", address, idle,
		    cr_r(b + 0x14), st);
		return ETIMEDOUT;
	}
	if (!cr_set(b + 0x14, CR_AMC) || !cr_set(b + 0x14, 0) || !cr_set(b + 0x1c, 0) || !cr_set(b + 0x10, 0)) {
		return EIO;
	}
	cr_w(8, bit);
	if ((cr_r(4) & bit) || !cr_set(0, (cr_r(0) & ~bit) | (irq_en & bit))) {
		return EIO;
	}
	rh_poisoned = false;
	return 0;
}
