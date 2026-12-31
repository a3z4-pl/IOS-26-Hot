/*
 * libheic: zdjęcia HEIC na telefonie bez sprzętowego dekodera Apple.
 *
 * Zdjęcie HEIC to siatka kafelków 512x512. CMPhoto dekoduje je programowo i wkleja po kolei na wspólne płótno
 * (__transferToCanvas -> CMPhotoScaleAndRotateSessionTransformImage). Programowy VTPixelTransfer przepisuje przy tym na
 * płótno znacznik "widoczny obszar" kafelka (CVCleanAperture 512x512), więc drugi i każdy następny kafelek leży "poza
 * obrazem" (-16990) i całe zdjęcie wychodzi puste. Tu płótno podane przez wołającego odzyskuje po wklejeniu swój obszar.
 *
 * Adresy są z iOS 26.5.2 (iPhone12,3); przed podmianą sprawdzane są pierwsze cztery instrukcje.
 */
typedef unsigned int u32;
typedef unsigned long u64;
typedef const void *ref;
typedef struct { double x, y, w, h; } rect;

extern void *dlsym(void *, const char *);
extern u32 mach_task_self_;
extern int vm_protect(u32, u64, u64, int, int);
extern void sys_icache_invalidate(void *, u64);

#define STATIC_DLSYM     0x1800ec814UL
#define STATIC_TRANSFORM 0x1a6d2369cUL
#define STATIC_CLAP      0x1a6d019f8UL
#define SYM(n) dlsym((void *)-2, n)

static u64 slide, cont;

/* cztery pierwsze instrukcje oryginału i skok za nie */
__attribute__((naked)) static int
original(ref session, ref src, ref options, ref *out)
{
	__asm__ volatile("pacibsp\n sub sp, sp, #416\n stp d13, d12, [sp, #272]\n stp d11, d10, [sp, #288]\n"
	    " adrp x16, %0@PAGE\n ldr x16, [x16, %0@PAGEOFF]\n br x16" : : "S"(&cont));
}

static void
set_area(ref buffer, rect r)
{
	ref (*number)(ref, long, const void *) = SYM("CFNumberCreate");
	ref (*dict)(ref, ref *, ref *, long, const void *, const void *) = SYM("CFDictionaryCreate");
	void (*attach)(ref, ref, ref, u32) = SYM("CVBufferSetAttachment");
	void (*release)(ref) = SYM("CFRelease");
	u64 (*width)(ref) = SYM("CVPixelBufferGetWidth"), (*height)(ref) = SYM("CVPixelBufferGetHeight");
	ref *key = SYM("kCVImageBufferCleanApertureKey"), *kw = SYM("kCVImageBufferCleanApertureWidthKey"),
	    *kh = SYM("kCVImageBufferCleanApertureHeightKey"), *kx = SYM("kCVImageBufferCleanApertureHorizontalOffsetKey"),
	    *ky = SYM("kCVImageBufferCleanApertureVerticalOffsetKey");
	const void *kc = SYM("kCFTypeDictionaryKeyCallBacks"), *vc = SYM("kCFTypeDictionaryValueCallBacks");

	if (!number || !dict || !attach || !release || !width || !height || !key || !kw || !kh || !kx || !ky || !kc || !vc) return;
	double x = r.x + r.w / 2 - (double)width(buffer) / 2, y = r.y + r.h / 2 - (double)height(buffer) / 2;
	ref k[4] = { *kw, *kh, *kx, *ky }, v[4] = { number(0, 13, &r.w), number(0, 13, &r.h), number(0, 13, &x), number(0, 13, &y) };
	ref d = v[0] && v[1] && v[2] && v[3] ? dict(0, k, v, 4, kc, vc) : 0;
	if (d) { attach(buffer, *key, d, 1); release(d); }
	for (int i = 0; i < 4; i++) if (v[i]) release(v[i]);
}

static int
transform(ref session, ref src, ref options, ref *out)
{
	rect (*area)(ref) = (void *)(STATIC_CLAP + slide);
	ref canvas = out ? *out : 0;
	rect was = { 0 };

	if (canvas) was = area(canvas);
	int r = original(session, src, options, out);
	if (r == 0 && canvas && *out == canvas && was.w > 0 && was.h > 0) {
		rect now = area(canvas);
		if (now.x != was.x || now.y != was.y || now.w != was.w || now.h != was.h) set_area(canvas, was);
	}
	return r;
}

__attribute__((constructor)) static void
start(void)
{
	static const u32 begin[4] = { 0xd503237f, 0xd10683ff, 0x6d1133ed, 0x6d122beb };
	slide = ((u64)dlsym & 0x7fffffffffUL) - STATIC_DLSYM;
	u64 a = STATIC_TRANSFORM + slide, page = a & ~16383UL;
	volatile u32 *p = (u32 *)a;

	if (slide & 16383) return;                      /* inny układ bibliotek */
	for (int i = 0; i < 4; i++) if (p[i] != begin[i]) return;
	cont = a + 16;
	if (vm_protect(mach_task_self_, page, 16384, 0, 3 | 16)) return;
	p[2] = (u32)(u64)transform; p[3] = (u32)((u64)transform >> 32 & 0x7f);
	p[1] = 0xd61f0200;                              /* br x16 */
	p[0] = 0x58000050;                              /* ldr x16, +8 */
	vm_protect(mach_task_self_, page, 16384, 0, 5);
	sys_icache_invalidate((void *)a, 16);
}
