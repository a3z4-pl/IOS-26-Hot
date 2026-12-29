/* Próba na PC: „slpid” z udawaną pamięcią; sprawdza pliki, RPC, GLINK i odczyt próbek bez telefonu */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <fcntl.h>
#include <signal.h>
#include <dirent.h>
#include <sys/stat.h>
#include <assert.h>
#define STAT_TIMES(s) ((struct timespec *)&(s).st_atim)
#define main slpid_main
#include "../../cepheus/phone/slpi/slpid.c"
#undef main
static uint8_t low[POOL_SIZE], sm[65536];
static uint8_t *at(uint64_t pa) { return pa >= POOL && pa < POOL + POOL_SIZE ? low + (pa - POOL) : pa >= 0x1000 && pa < 0x11000 ? sm + (pa - 0x1000) : (abort(), NULL); }
uint32_t rd32(uint64_t p) { return w32(at(p)); }
void wr32(uint64_t p, uint32_t v) { s32(at(p), v); }
int pm_rd(uint64_t p, void *b, size_t n) { assert(!(p & 3) && !(n & 3)); memcpy(b, at(p), n); return 0; }
int pm_wr(uint64_t p, const void *b, size_t n) { assert(!(p & 3) && !(n & 3)); memcpy(at(p), b, n); return 0; }
uint64_t now_ms(void) { static uint64_t t = 1000; return t += 3; }
void delay_ms(unsigned n) { (void)n; }
void apcs_kick(unsigned b) { assert(b == 24); }
int memorystatus_control(uint32_t a, int32_t b, uint32_t c, void *d, size_t e) { return 0; }
int sysctlbyname(const char *a, void *b, size_t *c, void *d, size_t e) { return -1; }
int pm_open_dev(void) { return 0; } int slpi_share(uint64_t a, uint64_t b) { (void)a; (void)b; return 0; } int adsp_pas_boot(void) { return 0; }
int smem_init_adsp(void) { return 0; } void smp2p_adsp_service(void) {}
int smem_get_item(unsigned h, unsigned i, uint64_t *p, uint32_t *n) { (void)h; (void)i; (void)p; (void)n; return -1; }
int smem_alloc_item(unsigned h, unsigned i, uint32_t n, uint64_t *p) { (void)h; (void)i; (void)n; (void)p; return -1; }

/* hub side of a reverse call: marshal, let reverse() answer */
static uint32_t call(uint32_t handle, uint32_t sc, struct arg *in, uint32_t *outn)
{
	uint8_t *q = low + LIST_AT + 0x1000; uint32_t n = 0, ni = sc >> 16 & 255, no = sc >> 8 & 255;
	lst.off[2] = 0; lst.off[3] = 0x1000; memset(q, 0, 0x4000);
	for (uint32_t i = 0; i < ni; i++) { s32(q + n, in[i].n); n += 4; if (in[i].n) n = up(n, 8); memcpy(q + n, in[i].p, in[i].n); n += in[i].n; }
	/* the wire format does not align the next length word */
	for (uint32_t i = 0; i < no; i++) { s32(q + n, outn[i]); n += 4; }
	uint32_t prim[4] = { 7, handle, sc, n }; memcpy(low + LIST_AT, prim, 16);
	reverse(); return rev_rv;
}
#define A(x) { (uint8_t *)(x), sizeof(x) }
static void frame(uint16_t c, uint16_t p1, uint32_t p2, const void *b, uint32_t n)
{	/* hub -> us */
	uint32_t h = rd32(desc + 12); uint8_t t[600] = { 0 }; memcpy(t, &c, 2); memcpy(t + 2, &p1, 2); memcpy(t + 4, &p2, 4); memcpy(t + 8, b, n); n = up(n + 8, 8);
	for (uint32_t i = 0; i < n; i++) sm[rxf - 0x1000 + (h + i) % rxn] = t[i];
	wr32(desc + 12, (h + n) % rxn);
}
int main(void)
{
	char p[] = "/vendor/etc/sensors/config/tcs3701.json", r[] = "r", nm[] = "apps_std", bad[] = "/etc/passwd", up2[] = "/vendor/etc/sensors/../../x", reg[] = "/mnt/vendor/persist/sensors/registry/registry", w[] = "/mnt/vendor/persist/sensors/proba.txt", wm[] = "w";
	uint32_t w0[4] = { sizeof(nm), 128 }; struct arg o[] = { { (uint8_t *)w0, 8 }, A(nm) }; uint32_t on2[2] = { 8, 128 };
	assert(!call(0, SC(0, 2, 2), o, on2) && w32(reply + 8) == 0x100);
	w0[0] = sizeof(p); w0[1] = 2; struct arg f[] = { { (uint8_t *)w0, 8 }, A(p), A(r) }; uint32_t four[1] = { 4 };
	assert(!call(0x100, SC(0, 3, 1), f, four)); uint32_t tok = w32(reply + 8); assert(tok);
	w0[0] = tok; w0[1] = 512; struct arg rd[] = { { (uint8_t *)w0, 8 } }; uint32_t ro[2] = { 8, 512 };
	assert(!call(0x100, SC(4, 1, 2), rd, ro) && w32(reply + 8) == 512); assert(memmem(reply, rev_n, "CEPHEUS", 7));
	uint32_t l8[1] = { 8 }; struct arg one[] = { { (uint8_t *)w0, 4 } }; assert(!call(0x100, SC(10, 1, 1), one, l8)); printf("dlugosc %u\n", w32(reply + 8));
	assert(!call(0x100, SC(3, 1, 0), one, NULL) && call(0x100, SC(3, 1, 0), one, NULL) == EBADF);
	w0[0] = sizeof(bad); w0[1] = 2; struct arg fb[] = { { (uint8_t *)w0, 8 }, A(bad), A(r) }; assert(call(0x100, SC(0, 3, 1), fb, four) == ENOENT);
	w0[0] = sizeof(up2); struct arg fu[] = { { (uint8_t *)w0, 8 }, A(up2), A(r) }; assert(call(0x100, SC(0, 3, 1), fu, four) == ENOENT);
	w0[0] = sizeof(p); struct arg fw[] = { { (uint8_t *)w0, 8 }, A(p), A(wm) }; assert(call(0x100, SC(0, 3, 1), fw, four) == ENOENT);
	w0[0] = 31; w0[1] = sizeof(p); struct arg st[] = { { (uint8_t *)w0, 8 }, A(p) }; uint32_t s96[1] = { 96 }; assert(!call(0x100, SC(31, 2, 1), st, s96));
	w0[0] = sizeof(reg); struct arg od[] = { { (uint8_t *)w0, 4 }, A(reg) }; assert(!call(0x100, SC(26, 2, 1), od, l8)); w0[0] = w32(reply + 8); w0[1] = 0;
	uint32_t e[1] = { 264 }, cnt = 0; while (!call(0x100, SC(28, 1, 1), rd, e) && !w32(reply + 8 + 260)) cnt++; printf("plikow w rejestrze %u\n", cnt); assert(cnt > 100); assert(!call(0x100, SC(27, 1, 0), rd, NULL));
	w0[0] = sizeof(w); w0[1] = 2; struct arg wo[] = { { (uint8_t *)w0, 8 }, A(w), A(wm) }; assert(!call(0x100, SC(0, 3, 1), wo, four)); tok = w32(reply + 8);
	w0[0] = tok; w0[1] = 5; struct arg wr[] = { { (uint8_t *)w0, 8 }, { (uint8_t *)"abcde", 5 } }; assert(!call(0x100, SC(5, 2, 1), wr, l8) && w32(reply + 8) == 5); assert(!call(0x100, SC(3, 1, 0), one, NULL));
	w0[0] = sizeof(w); struct arg rm[] = { { (uint8_t *)w0, 4 }, A(w) }; uint32_t b1[1] = { 1 }; assert(!call(0x100, SC(22, 2, 1), rm, b1) && reply[8 - 0] == 1); assert(!call(0x100, SC(24, 2, 0), rm, NULL));
	/* GLINK: small rings so that they wrap */
	desc = 0x1000; txf = 0x2000; txn = 4096; rxf = 0x4000; rxn = 4096;
	frame(1, 1, 0, "", 0); glink_poll(); assert(agreed && ch[0].asked && ch[1].asked);
	frame(G_OPEN_ACK, 1, 0, "", 0); frame(G_OPEN, 9, 7, "IPCRTR", 7); glink_poll(); assert(ch[0].open);
	uint32_t in[2] = { 2048, 77 }; frame(G_INTENT, 9, 1, in, 8); glink_poll();
	see_node = 5; see_port = 12; lookup("ambient_light"); assert(sendto_hub(QRTR, q[0].d, q[0].n)); 
	FILE *d = fopen("/tmp/claude-1000/s/693272545387/scratchpad/see.bin", "wb"); uint16_t ln; memcpy(&ln, q[0].d + 32 + 10, 2); fwrite(q[0].d + 32 + 12, 1, ln, d); fclose(d);
	/* sample: outer QRTR v1, QMI report 0x22, suid 1/2, event 1025 with 123.5 lx */
	for (int k = 0; k < 60; k++) {
		uint8_t m[200] = { 0 }; uint8_t pb[] = { 0x0a, 18, 0x09, 1,0,0,0,0,0,0,0, 0x11, 2,0,0,0,0,0,0,0, 0x12, 5 + 9 + 2 + 7, 0x0d, 1, 4, 0, 0, 0x11, 0,0,0,0,0,0,0,0, 0x1a, 7, 0x0a, 4, 0, 0, 0xf7, 0x42, 0x10 };
		uint8_t body[64]; memcpy(body, pb, sizeof(pb)); body[sizeof(pb)] = 3; uint16_t bl = sizeof(pb) + 1, tl = bl + 2, all = bl + 5; uint32_t h[8] = { 1, 1, 5, 12, 0, 7u + 3 + tl, 1, MYPORT };
		(void)all; memcpy(m + 16, h, 32); uint8_t *x = m + 48; x[0] = 4; x[3] = 0x22; x[7] = 2; memcpy(x + 8, &tl, 2); memcpy(x + 10, &bl, 2); memcpy(x + 12, body, bl);
		uint32_t tot = 32 + h[5]; uint32_t hd[2] = { tot, 0 }; memcpy(m + 8, hd, 8); sen[0].lo = 1; sen[0].hi = 2; frame(G_DATA, 9, 1, m + 8, 8 + tot); glink_poll(); wr32(desc, rd32(desc + 4)); assert(!broken);
	}
	printf("lux %.2f probek %u\n", lux, sen[0].samples); assert(lux == 123.5f && sen[0].samples == 60); puts("WSZYSTKO DOBRZE"); return 0;
}
