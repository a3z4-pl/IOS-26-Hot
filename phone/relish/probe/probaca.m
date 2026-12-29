// probaca WYNIK.raw KLATEK [SCENA] : Core Animation poza ekranem (CARenderer) na sterowniku Metal tego procesu.
// Sceny: 1 prostokąty i zaokrąglenia, 2 +cienie i obrazki, 4 +rozmycie tła (CABackdropLayer); suma bitowa. Wynik: czas procesora i zegarowy na klatkę, ostatnia klatka do pliku.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreGraphics/CoreGraphics.h>
#include <sys/resource.h>
#include <time.h>
@interface CARenderer (M) + (CARenderer *)rendererWithMTLTexture:(id<MTLTexture>)t options:(NSDictionary *)o; @end
@interface CAFilter : NSObject + (id)filterWithType:(NSString *)t; @end
enum { W = 828, H = 1792 };
static double cpu(void) { struct rusage r; getrusage(RUSAGE_SELF, &r); return (r.ru_utime.tv_sec + r.ru_stime.tv_sec) * 1e3 + (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1e3; }
static double teraz(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e6; }
static CGColorRef kol(float r, float g, float b, float a) { CGFloat c[4] = { r, g, b, a }; static CGColorSpaceRef s; if (!s) s = CGColorSpaceCreateDeviceRGB(); return CGColorCreate(s, c); }
static CGImageRef obrazek(int k)
{
	CGColorSpaceRef s = CGColorSpaceCreateDeviceRGB(); CGContextRef c = CGBitmapContextCreate(0, 120, 120, 8, 480, s, 2 | (2 << 12));
	for (int y = 0; y < 12; y++) for (int x = 0; x < 12; x++) { CGContextSetFillColorWithColor(c, kol((x * 21 + k * 40) % 256 / 255., (y * 21 + k * 70) % 256 / 255., ((x ^ y) * 17) % 256 / 255., 1)); CGContextFillRect(c, CGRectMake(x * 10, y * 10, 10, 10)); }
	return CGBitmapContextCreateImage(c);
}
int main(int c, char **v)
{
	@autoreleasepool {
		if (c < 3) return 1;
		int n = atoi(v[2]), sc = c > 3 ? atoi(v[3]) : 7; id<MTLDevice> d = MTLCreateSystemDefaultDevice(); if (!d) { puts("brak urzadzenia Metal"); return 2; }
		printf("urzadzenie: %s\n", d.name.UTF8String); fflush(stdout);
		id<MTLCommandQueue> q = [d newCommandQueue];
		MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:W height:H mipmapped:NO]; t.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead; t.storageMode = MTLStorageModeShared;
		id<MTLTexture> tx = [d newTextureWithDescriptor:t]; if (!tx) { puts("brak tekstury"); return 3; }
		if (sc == 0) {	/* samo czyszczenie, bez Core Animation */
			for (int i = 0; i < n; i++) { id<MTLCommandBuffer> b = [q commandBuffer]; MTLRenderPassDescriptor *p = [MTLRenderPassDescriptor renderPassDescriptor]; p.colorAttachments[0].texture = tx; p.colorAttachments[0].loadAction = MTLLoadActionClear; p.colorAttachments[0].storeAction = MTLStoreActionStore; p.colorAttachments[0].clearColor = MTLClearColorMake(.2, .4, .6, 1);
				[[b renderCommandEncoderWithDescriptor:p] endEncoding]; [b commit]; [b waitUntilCompleted]; if (b.error) printf("blad: %s\n", b.error.localizedDescription.UTF8String); }
		} else {
		CARenderer *r = [CARenderer rendererWithMTLTexture:tx options:@{ @"kCARendererMetalCommandQueue" : q }];
		CALayer *root = [CALayer layer]; root.frame = CGRectMake(0, 0, W, H); root.backgroundColor = kol(.1, .12, .2, 1); NSMutableArray<CALayer *> *L = [NSMutableArray array];
		CAGradientLayer *g = [CAGradientLayer layer]; g.frame = root.bounds; g.colors = @[ (__bridge id)kol(.9, .3, .2, 1), (__bridge id)kol(.1, .5, .9, 1), (__bridge id)kol(.2, .1, .3, 1) ]; [root addSublayer:g];
		for (int i = 0; i < 28; i++) {
			CALayer *l = [CALayer layer]; l.frame = CGRectMake(40 + i % 4 * 196, 60 + i / 4 * 235, 150, 150); l.cornerRadius = 34; l.cornerCurve = kCACornerCurveContinuous; l.masksToBounds = (sc & 2) != 0; l.backgroundColor = kol((i * 37 % 256) / 255., (i * 91 % 256) / 255., .5, .85);
			if (sc & 2) l.contents = (__bridge id)obrazek(i);
			CALayer *o = l; if (sc & 2) { o = [CALayer layer]; o.frame = l.frame; l.frame = o.bounds; o.shadowOpacity = .5; o.shadowRadius = 12; o.shadowOffset = CGSizeMake(0, 6); o.shadowPath = CGPathCreateWithRoundedRect(o.bounds, 34, 34, 0); [o addSublayer:l]; }
			[root addSublayer:o]; [L addObject:o];
		}
		if (sc & 4) for (int i = 0; i < 3; i++) { CALayer *b = [NSClassFromString(@"CABackdropLayer") layer]; b.frame = CGRectMake(60, 250 + i * 480, 708, 300); b.cornerRadius = 60; b.masksToBounds = YES; id f = [NSClassFromString(@"CAFilter") filterWithType:@"gaussianBlur"]; [f setValue:@(10 + i * 14) forKey:@"inputRadius"]; b.filters = @[ f ]; [root addSublayer:b]; }
		r.layer = root; r.bounds = root.bounds; double a0 = 0, t0 = 0;
		for (int i = 0; i < n; i++) {
			if (i == n / 3) { a0 = cpu(); t0 = teraz(); }
			@autoreleasepool {
				[CATransaction begin]; [CATransaction setDisableActions:YES]; float s = sinf(i * .2f) * (i == n - 1 ? 0 : 1); for (CALayer *l in L) l.transform = CATransform3DMakeTranslation(s * 30, s * 12, 0); [CATransaction commit]; [CATransaction flush];
				[r beginFrameAtTime:CACurrentMediaTime() timeStamp:0]; [r addUpdateRect:r.bounds]; [r render]; [r endFrame];
			}
		}
		int m = n - n / 3; printf("scena %d: procesor %.2f ms, zegar %.2f ms na klatke (%d klatek)\n", sc, (cpu() - a0) / m, (teraz() - t0) / m, m);
		}
		id<MTLCommandBuffer> b = [q commandBuffer]; [b commit]; [b waitUntilCompleted]; usleep(100000);
		char *px = malloc(W * H * 4); [tx getBytes:px bytesPerRow:W * 4 fromRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0]; FILE *f = fopen(v[1], "w"); fwrite(px, 1, W * H * 4, f); fclose(f);
	}
	return 0;
}
