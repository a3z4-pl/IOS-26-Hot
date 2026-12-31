/*
 * The preview's picture in its own frame.
 *
 * The preview the app shows is a canvas as tall as the screen (750x1624). On an iPhone the preview stitcher puts the wide
 * camera's 4:3 picture in the photograph's frame and fills the rest from the ultra wide camera. The stitcher cannot work here
 * (no ISP), so the pixel transfer node after it turned the picture over the whole canvas, 1.6 times too tall. This takes the
 * node's turn (VTPixelRotationSessionRotateImage): a 90 degree turn onto a taller canvas is drawn here, in the frame the
 * stitcher was given, and the rest is black. Everything else goes to Apple's.
 *
 * The first four instructions of the original are kept (iOS 26.5.2) and compared before anything is changed.
 */
#include "apple.h"
#include "kamera.h"

extern int vm_protect(unsigned, unsigned long, unsigned long, int, int);
extern unsigned mach_task_self_;
extern void CVBufferPropagateAttachments(CVPixelBufferRef, CVPixelBufferRef);
extern void sys_icache_invalidate(void *, unsigned long);
void preview_frame_hook(void (*log)(const char *, ...), int (*frame)(double *, double *));

static unsigned long go_on;
static void (*say)(const char *, ...);
static int (*frame_of)(double *aspect, double *centre);        /* degrees of the turn, and the frame */

__attribute__((naked)) static OSStatus
original_rotate(CFTypeRef session, CVPixelBufferRef from, CVPixelBufferRef to)
{
	__asm__ volatile("pacibsp\n sub sp, sp, #240\n stp d15, d14, [sp, #80]\n stp d13, d12, [sp, #96]\n"
	    " adrp x16, %0@PAGE\n ldr x16, [x16, %0@PAGEOFF]\n br x16" : : "S"(&go_on));
}

#define MOST 4096
struct step { unsigned short at; unsigned char part; };

/* where each of n points lies in length samples from start on, turned round if back */
static void
steps(struct step *s, int n, double start, double length, int limit, bool back)
{
	for (int i = 0; i < n; i++) {
		double p = start + ((back ? n - 1 - i : i) + 0.5) * length / n - 0.5;

		p = p < 0 ? 0 : p > limit - 1.004 ? limit - 1.004 : p;
		s[i].at = (unsigned short)p;
		s[i].part = (unsigned char)((p - (int)p) * 255);
	}
}

/* one plane of a quarter turn clockwise: the target's row runs up the source's column; in blocks, for the cache */
static void
turn(const unsigned char *from, size_t from_row, unsigned char *to, size_t to_row, const struct step *across,
    const struct step *down, int width, int height, int size)
{
	for (int by = 0; by < height; by += 32) {
		for (int bx = 0; bx < width; bx += 32) {
			int ey = by + 32 < height ? by + 32 : height, ex = bx + 32 < width ? bx + 32 : width;

			for (int y = by; y < ey; y++) {
				const unsigned char *column = from + down[y].at * size;
				unsigned char *out = to + y * to_row + bx * size;
				unsigned b = down[y].part, a = 256 - b;

				for (int x = bx; x < ex; x++) {
					const unsigned char *p = column + across[x].at * from_row, *q = p + from_row;
					unsigned d = across[x].part, c = 256 - d;

					for (int k = 0; k < size; k++) {
						*out++ = (unsigned char)(((p[k] * a + p[k + size] * b) * c + (q[k] * a + q[k + size] * b) * d) >> 16);
					}
				}
			}
		}
	}
}

static bool
draw(CVPixelBufferRef from, CVPixelBufferRef to)
{
	static struct step across[MOST], down[MOST];
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	static int told;
	double aspect = 0, centre = 0;
	int degrees = frame_of(&aspect, &centre);
	int fw = (int)CVPixelBufferGetWidth(from), fh = (int)CVPixelBufferGetHeight(from);
	int tw = (int)CVPixelBufferGetWidth(to), th = (int)CVPixelBufferGetHeight(to);
	OSType ff = CVPixelBufferGetPixelFormatType(from), tf = CVPixelBufferGetPixelFormatType(to);

	if (degrees != 90 || ff != tf || (ff != '420f' && ff != '420v') || fw <= fh || th <= tw || tw > MOST || th > MOST ||
	    !(aspect > 1 && aspect < 2.5) || !(centre > 0.1 && centre < 0.9)) {
		if (told < 3) {
			told++;
			say("hakios: cameracaptured: preview %dx%d %x to %dx%d %x, %d degrees, frame %.3f at %.3f: left to Apple's\n", fw, fh,
			    ff, tw, th, tf, degrees, aspect, centre);
		}
		return false;
	}
	int height = (int)(tw * aspect / 2 + 0.5) * 2, top;

	if (height > th - 8) {
		height = th;
	}
	top = (int)(th * centre - height / 2.0 + 0.5) & ~1;
	top = top < 0 ? 0 : top > th - height ? th - height : top;

	/* the source's middle with the frame's shape */
	double shape = (double)height / tw, w = fw, h = fh;

	if (w / h > shape) {
		w = h * shape;
	} else {
		h = w / shape;
	}
	if (CVPixelBufferLockBaseAddress(from, 1) != 0) {
		return false;
	}
	if (CVPixelBufferLockBaseAddress(to, 0) != 0) {
		CVPixelBufferUnlockBaseAddress(from, 1);
		return false;
	}
	uint64_t began = mach_absolute_time();

	pthread_mutex_lock(&lock);
	for (int plane = 0; plane < 2; plane++) {
		int half = plane + 1;
		const unsigned char *src = CVPixelBufferGetBaseAddressOfPlane(from, plane);
		unsigned char *dst = CVPixelBufferGetBaseAddressOfPlane(to, plane);
		size_t sr = CVPixelBufferGetBytesPerRowOfPlane(from, plane), dr = CVPixelBufferGetBytesPerRowOfPlane(to, plane);
		int black = plane == 1 ? 128 : ff == '420v' ? 16 : 0;

		if (src == NULL || dst == NULL) {
			continue;
		}
		steps(across, tw / half, (fh - h) / 2 / half, h / half, fh / half, true);
		steps(down, height / half, (fw - w) / 2 / half, w / half, fw / half, false);
		memset(dst, black, dr * (size_t)(top / half));
		turn(src, sr, dst + dr * (size_t)(top / half), dr, across, down, tw / half, height / half, half);
		memset(dst + dr * (size_t)((top + height) / half), black, dr * (size_t)((th - top - height) / half));
	}
	pthread_mutex_unlock(&lock);
	if (told < 6) {
		told++;
		say("hakios: cameracaptured: preview %dx%d drawn in %dx%d: %dx%d at %d (frame %.3f at %.3f), %.1f ms\n", fw, fh, tw, th, tw,
		    height, top, aspect, centre, (mach_absolute_time() - began) / 19200.0);
	}
	CVPixelBufferUnlockBaseAddress(to, 0);
	CVPixelBufferUnlockBaseAddress(from, 1);
	CVBufferPropagateAttachments(from, to);
	return true;
}

static OSStatus
rotate(CFTypeRef session, CVPixelBufferRef from, CVPixelBufferRef to)
{
	return from != NULL && to != NULL && draw(from, to) ? 0 : original_rotate(session, from, to);
}

void
preview_frame_hook(void (*log)(const char *, ...), int (*frame)(double *, double *))
{
	static const unsigned begin[4] = { 0xd503237f, 0xd103c3ff, 0x6d053bef, 0x6d0633ed };
	unsigned long at = (unsigned long)dlsym(RTLD_DEFAULT, "VTPixelRotationSessionRotateImage") & 0x7fffffffffUL;
	unsigned long page = at & ~16383UL, to = (unsigned long)rotate;
	volatile unsigned *p = (unsigned *)at;

	say = log;
	frame_of = frame;
	if (at == 0 || go_on != 0) {
		return;
	}
	for (int i = 0; i < 4; i++) {
		if (p[i] != begin[i]) {
			say("hakios: cameracaptured: another VTPixelRotationSessionRotateImage (%x at %d): the preview is left stretched\n", p[i], i);
			return;
		}
	}
	go_on = at + 16;
	if (vm_protect(mach_task_self_, page, 16384, 0, 3 | 16) != 0) {
		return;
	}
	p[2] = (unsigned)to;
	p[3] = (unsigned)(to >> 32);
	p[1] = 0xd61f0200;      /* br x16 */
	p[0] = 0x58000050;      /* ldr x16, +8 */
	vm_protect(mach_task_self_, page, 16384, 0, 5);
	sys_icache_invalidate((void *)at, 16);
	say("hakios: cameracaptured: the preview is drawn in its frame\n");
}
