/* PC: obróbka prawdziwej klatki tym samym kodem, czas i obraz: probka KLATKA.raw WYNIK.ppm [klatek] [pelna] */
#include "camera_isp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
int main(int c, char **v) {
	struct hakios_camera_frame f = { sizeof(f), 4000, 3000, 5008, 0, 64, 1, 1, 2000, 10874, 2048, 256, 4096, 3066, 3066, 12264, 48, 1, HAKIOS_CAMERA_NO_FOCUS, 1, HAKIOS_CAMERA_NONE, 0, "IMX586" };
	size_t n = 5008u * 3000; uint8_t *raw = malloc(n); FILE *p = fopen(v[1], "rb"); if (!p || fread(raw, 1, n, p) != n) return 1; fclose(p);
	struct isp i; struct isp_stats s; struct hakios_camera_command k; isp_init(&i); isp_set_ccm(&i, (float[9]){ 1, 0, 0, 0, 1, 0, 0, 0, 1 }); i.lsc.on = false;
	int pelna = c > 4; uint32_t w = pelna ? 4000 : 1504, h = pelna ? 3000 : 1128; uint8_t *y = malloc(w * h), *u = malloc(w * h);
	double t0 = ms(); for (int q = 0; q < 40; q++) { isp_measure(&i, &f, raw, &s); isp_awb(&i, &s); } double t1 = ms();
	int a = isp_ae(&i, &f, &s, &k); i.zoom = 1; printf("srednie %.1f %.1f %.1f jasne %.1f wb %.2f %.2f cyfrowe %.2f; ekspozycja %d: %u %u %u\n", s.mean[0], s.mean[1], s.mean[2], s.bright, i.wb[0], i.wb[2], i.digital, a, k.a, k.b, k.c);
	double t2 = ms(); for (int q = 0; q < 5; q++) if (pelna) isp_render_still_nv12(&i, &f, raw, y, w, u, w, w, h, 0, h, false); else isp_render_nv12(&i, &f, raw, y, w, u, w, w, h, 0, h, false); double t3 = ms();
	if (!pelna) { uint8_t *y2 = malloc(w * h), *u2 = malloc(w * h); int d = 0, du = 0, t = c > 3 ? atoi(v[3]) : 0; if (t & 2) isp_set_ccm(&i, (float[9]){ 1.6f, -.5f, -.1f, -.2f, 1.5f, -.3f, 0, -.6f, 1.6f }); if (t & 1) i.zoom = 1.3f; if (t & 4) i.turned = true; i.fast = false; isp_render_nv12(&i, &f, raw, y, w, u, w, w, h, 0, h, false); i.fast = true; double a0 = ms(); for (int q = 0; q < 8; q++) for (int z = 0; z < 8; z++) isp_render_nv12(&i, &f, raw, y2, w, u2, w, w, h, h * z / 8 & ~1u, h * (z + 1) / 8 & ~1u, false); double a1 = ms();
		for (uint32_t q = 0; q < w * h; q++) { int e = abs(y[q] - y2[q]); if (e > d) d = e; } for (uint32_t q = 0; q < w * h / 2; q++) { int e = abs(u[q] - u2[q]); if (e > du) du = e; } printf("szybki %.1f ms, najwieksza roznica Y %d, kolor %d\n", (a1 - a0) / 8, d, du); }
	printf("pomiar %.1f ms, obraz %.1f ms (jeden rdzen)\n", (t1 - t0) / 40, (t3 - t2) / 5);
	p = fopen(v[2], "wb"); fprintf(p, "P6\n%u %u\n255\n", w, h);
	for (uint32_t j = 0; j < h; j++) for (uint32_t x = 0; x < w; x++) { float Y = y[j * w + x], U = u[j / 2 * w + (x & ~1u)] - 128.f, V = u[j / 2 * w + (x | 1u)] - 128.f, r[3] = { Y + 1.402f * V, Y - .344f * U - .714f * V, Y + 1.772f * U }; for (int q = 0; q < 3; q++) fputc(r[q] < 0 ? 0 : r[q] > 255 ? 255 : (int)r[q], p); }
	return fclose(p); }
