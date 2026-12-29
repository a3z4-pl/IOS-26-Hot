/*
 * SPDX-License-Identifier: MIT
 *
 * slpid: starts the SM8150 sensor hub (SLPI) under iOS and reads its sensors. Loader, SMEM and SMP2P are adspd's
 * (../adsp/adsp_hw.c, built with -DSLPI); here are GLINK, QRTR, the FastRPC listener with the file service the hub's
 * sensor process needs for its registry, and the client of QMI service 400 ("SEE").
 * The order of steps and the message formats follow the description in hxfuxyy/iPadOS-nabu (drivers/board/slpi*, fastrpc*).
 *
 *   slpid [usluga]   start the hub (once per boot) and follow the light sensor; state in /private/var/local/slpid.txt
 * Files for the hub: /private/var/local/czujniki/{fw,vendor/etc/sensors,mnt/vendor/persist/sensors}
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../adsp/adspd.h"

int mkdir(const char *, mode_t), rmdir(const char *), lstat(const char *, struct stat *), feof(FILE *), ferror(FILE *), fflush(FILE *);
void rewind(FILE *), clearerr(FILE *);

struct adsp_status g_status;
volatile int g_stop_requested;
#ifndef ROOT
#define ROOT "/private/var/local/czujniki"
#define STAT_TIMES(s) (s).t
#endif

void
adsp_log(const char *fmt, ...)
{
	char l[700];
	va_list ap;
	int n = snprintf(l, sizeof(l), "[%llu] ", (unsigned long long)now_ms());

	va_start(ap, fmt);
	n += vsnprintf(l + n, sizeof(l) - (size_t)n, fmt, ap);
	va_end(ap);
	if (n > (int)sizeof(l) - 2) {
		n = (int)sizeof(l) - 2;
	}
	l[n++] = '\n';
	(void)write(1, l, (size_t)n);
	(void)fsync(1);		/* the last line must survive a hang */
}
#define say adsp_log
#ifdef __aarch64__
#define barrier() __asm__ volatile ("dsb sy" ::: "memory")
#else			/* the test on a PC */
#define barrier() __sync_synchronize()
#endif

static uint32_t
w32(const void *p)
{
	uint32_t v;
	memcpy(&v, p, 4);
	return v;
}

static void
s32(void *p, uint32_t v)
{
	memcpy(p, &v, 4);
}

static uint32_t
up(uint32_t n, uint32_t a)
{
	return (n + a - 1) & ~(a - 1);
}

/* ---- GLINK ---- */
enum { G_VERSION, G_VERSION_ACK, G_OPEN, G_CLOSE, G_OPEN_ACK, G_INTENT, G_DONE, G_WANT, G_WANT_ACK, G_DATA, G_CLOSE_ACK = 11,
	G_MORE, G_NOTIFY, G_DONE_REUSE, G_SIGNALS };
#define IN_MAX 0x4400u
struct chan {
	const char *name;
	uint16_t id, peer;
	bool asked, acked, open, wanting;
	struct { uint32_t id, size; bool busy; } out[64];
	struct { uint8_t *data; uint32_t size, used; } in[16];
};
static struct chan ch[2] = { { .name = "IPCRTR", .id = 1 }, { .name = "fastrpcglink-apps-dsp", .id = 2 } };
#define QRTR (&ch[0])
#define RPC (&ch[1])
static uint64_t desc, txf, rxf;
static uint32_t txn, rxn;
static bool agreed, broken;

static void qrtr_in(const uint8_t *p, uint32_t n);
static void rpc_in(const uint8_t *p, uint32_t n);

int
adsp_glink_prepare(void)		/* adsp_pas_boot() calls it while the hub is still in reset */
{
	static const uint8_t z[4096];

	if (smem_alloc_item(SMEM_HOST_ADSP, 478, 32, &desc) || smem_alloc_item(SMEM_HOST_ADSP, 479, 16384, &txf) ||
	    smem_get_item(SMEM_HOST_ADSP, 479, &txf, &txn) || txn < 4096) {
		say("glink: no SMEM");
		return -1;
	}
	(void)pm_wr(desc, z, 32);
	for (uint32_t o = 0; o < txn; o += 4096) {
		(void)pm_wr(txf + o, z, txn - o < 4096 ? txn - o : 4096);
	}
	return 0;
}

static bool
put(const void *a, uint32_t an, const void *b, uint32_t bn)
{
	static uint8_t t[8192 + 32];
	uint32_t n = up(an + bn, 8), head = rd32(desc + 4), tail = rd32(desc), one;

	if (an + bn > sizeof(t) - 8 || head >= txn || (tail <= head ? txn - head + tail : tail - head) < n + 16) {
		return false;
	}
	memset(t, 0, n);
	memcpy(t, a, an);
	if (bn) {
		memcpy(t + an, b, bn);
	}
	one = n < txn - head ? n : txn - head;
	(void)pm_wr(txf + head, t, one);
	if (n > one) {
		(void)pm_wr(txf, t + one, n - one);
	}
	barrier();
	wr32(desc + 4, (head + n) % txn);
	apcs_kick(IPC_BIT_ADSP_GLINK);
	return true;
}

static bool
cmd(uint16_t c, uint16_t p1, uint32_t p2, const void *b, uint32_t n)
{
	struct { uint16_t c, p1; uint32_t p2; } h = { c, p1, p2 };

	if (put(&h, sizeof(h), b, n)) {
		return true;
	}
	say("glink: ring full at command %u", c);
	broken = true;
	return false;
}

static bool
offer(struct chan *c, uint32_t size)
{
	for (uint32_t i = 0; size && size <= IN_MAX && i < 16; i++) {
		if (!c->in[i].data) {
			uint32_t w[2] = { size, i + 1 };
			c->in[i].data = calloc(1, size);
			c->in[i].size = size;
			return c->in[i].data && cmd(G_INTENT, c->id, 1, w, 8);
		}
	}
	return false;
}

static bool
sendto_hub(struct chan *c, const void *p, uint32_t n)
{
	int best = -1;

	for (int i = 0; c->open && i < 64; i++) {
		if (c->out[i].size >= n && !c->out[i].busy && (best < 0 || c->out[i].size < c->out[best].size)) {
			best = i;
		}
	}
	if (best < 0) {
		if (c->open && !c->wanting) {
			c->wanting = cmd(G_WANT, c->id, n, NULL, 0);
		}
		return false;
	}
	struct { uint16_t c, p1; uint32_t p2, len, left; } h = { G_DATA, c->id, c->out[best].id, n, 0 };
	if (!put(&h, sizeof(h), p, n)) {
		return false;
	}
	c->out[best].busy = true;
	return true;
}

static void
peek(uint32_t tail, uint32_t off, void *to, uint32_t n)	/* word access only: whole words around it */
{
	static uint8_t t[IN_MAX + 16];
	uint32_t at = (tail + off) % rxn, lead = at & 3, all = up(lead + n, 4), one;

	at -= lead;
	one = all < rxn - at ? all : rxn - at;
	(void)pm_rd(rxf + at, t, one);
	if (all > one) {
		(void)pm_rd(rxf, t + one, all - one);
	}
	memcpy(to, t + lead, n);
}

static void
glink_one(uint32_t tail, uint16_t c, uint16_t p1, uint32_t p2, uint32_t chunk, uint32_t left)
{
	struct chan *k = NULL;

	for (int i = 0; i < 2; i++) {
		if (p1 && (c == G_OPEN_ACK ? ch[i].id : ch[i].peer) == p1) {
			k = &ch[i];
		}
	}
	switch (c) {
	case G_VERSION:
		cmd(G_VERSION_ACK, 1, p2 & 1, NULL, 0);
		break;
	case G_VERSION_ACK:
		agreed = true;
		break;
	case G_OPEN: {
		char name[33] = "";
		peek(tail, 8, name, p2 < 32 ? p2 : 32);
		say("glink: hub opens %u '%s'", p1, name);
		for (int i = 0; i < 2; i++) {
			if (!strcmp(name, ch[i].name)) {
				ch[i].peer = p1;
				cmd(G_OPEN_ACK, p1, 0, NULL, 0);
			}
		}
		break;
	}
	case G_OPEN_ACK:
		if (k) {
			k->acked = true;
		}
		break;
	case G_INTENT:
		for (uint32_t i = 0; k && i < p2; i++) {
			uint32_t w[2];
			peek(tail, 8 + 8 * i, w, 8);
			for (int j = 0; j < 64; j++) {
				if (!k->out[j].size) {
					k->out[j].size = w[0];
					k->out[j].id = w[1];
					k->out[j].busy = false;
					break;
				}
			}
		}
		break;
	case G_DONE:
	case G_DONE_REUSE:
		for (int j = 0; k && j < 64; j++) {
			if (k->out[j].size && k->out[j].id == p2) {
				k->out[j].busy = false;
				if (c == G_DONE) {
					k->out[j].size = 0;
				}
				break;
			}
		}
		break;
	case G_WANT:
		if (k) {
			bool ok = offer(k, p2);
			cmd(G_WANT_ACK, k->id, ok, NULL, 0);
		}
		break;
	case G_WANT_ACK:
		if (k) {
			k->wanting = false;
		}
		break;
	case G_DATA:
	case G_MORE:
		if (!k || p2 < 1 || p2 > 16 || !k->in[p2 - 1].data || chunk > k->in[p2 - 1].size - k->in[p2 - 1].used) {
			say("glink: data that does not fit (channel %u, buffer %u, %u bytes)", p1, p2, chunk);
			broken = true;
			break;
		}
		peek(tail, 16, k->in[p2 - 1].data + k->in[p2 - 1].used, chunk);
		k->in[p2 - 1].used += chunk;
		if (!left) {
			uint32_t n = k->in[p2 - 1].used;
			k->in[p2 - 1].used = 0;
			k == QRTR ? qrtr_in(k->in[p2 - 1].data, n) : rpc_in(k->in[p2 - 1].data, n);
			cmd(G_DONE_REUSE, k->id, p2, NULL, 0);
		}
		break;
	case G_CLOSE:
		say("glink: hub closes channel %u", p1);
		cmd(G_CLOSE_ACK, p1, 0, NULL, 0);
		broken = true;
		break;
	case G_CLOSE_ACK:
	case G_SIGNALS:
		break;
	case G_NOTIFY:
		apcs_kick(IPC_BIT_ADSP_GLINK);
		break;
	default:
		say("glink: unknown command %u", c);
		broken = true;
	}
}

static void
glink_poll(void)
{
	static const uint32_t qs[] = { 0x800, 0x800, 0x800, 0x800, 0x800, 0x2000, 0x2000, 0x2000, IN_MAX, IN_MAX }, rs[] = { 100, 100, 100, 100 };

	for (int budget = 0; budget < 128 && !broken; budget++) {
		uint32_t w[4], tail = rd32(desc + 8), head = rd32(desc + 12), have, n = 8;
		if (head >= rxn || tail >= rxn || ((head | tail) & 7)) {
			say("glink: bad ring marks %u %u", head, tail);
			broken = true;
			return;
		}
		have = head >= tail ? head - tail : rxn - tail + head;
		if (have < 8) {
			break;
		}
		peek(tail, 0, w, have < 16 ? 8 : 16);
		uint16_t c = (uint16_t)w[0];
		if (c == G_OPEN) {
			w[1] &= 0xffff;
			n += w[1];
		} else if (c == G_INTENT) {
			n += 8 * w[1];
		} else if (c == G_DATA || c == G_MORE) {
			if (have < 16) {
				break;
			}
			n = 16 + w[2];
		}
		n = up(n, 8);
		if (n > rxn - 8) {
			say("glink: bad length %u", n);
			broken = true;
			return;
		}
		if (have < n) {
			break;
		}
		glink_one(tail, c, (uint16_t)(w[0] >> 16), w[1], w[2], w[3]);
		barrier();
		wr32(desc + 8, (tail + n) % rxn);
	}
	for (int i = 0; agreed && !broken && i < 2; i++) {
		struct chan *c = &ch[i];
		uint32_t n = (uint32_t)strlen(c->name) + 1;
		if (!c->asked) {
			c->asked = cmd(G_OPEN, c->id, n, c->name, n);
		}
		if (c->acked && c->peer && !c->open) {
			c->open = true;
			say("glink: %s open", c->name);
			for (unsigned j = 0; j < (i ? 4 : 10); j++) {
				offer(c, i ? rs[j] : qs[j]);
			}
		}
	}
}

/* ---- the files the hub may see: three folders below ROOT, writes only in its registry ---- */
#define NFILES 16
static struct { FILE *f; DIR *d; } files[NFILES];

static bool
local_path(const char *p, char to[512], bool *writable)
{
	static const char *const ok[] = { "/mnt/vendor/persist/sensors", "/vendor/etc/sensors", "/sys/devices/soc0" };
	const char *pre = "";

	*writable = false;
	if (!strncmp(p, "/mnt/vendor/persist/sensors/registry/registry/../sns_reg_", 57) && !strchr(p + 57, '/')) {
		p = p[57] == 'v' ? "/mnt/vendor/persist/sensors/registry/sns_reg_version" : "/mnt/vendor/persist/sensors/registry/sns_reg_ctrl";
	}
	if (strstr(p, "..")) {
		return false;
	}
	if (!strncmp(p, "/persist/sensors", 16)) {
		pre = "/mnt/vendor";
	} else if (!strncmp(p, "/system/vendor/etc/sensors", 26)) {
		p += 7;
	}
	if (snprintf(to, 512, ROOT "%s%s", pre, p) >= 512) {
		return false;
	}
	for (int i = 0; i < 3; i++) {
		size_t n = strlen(ok[i]);
		const char *q = to + sizeof(ROOT) - 1;
		if (!strncmp(q, ok[i], n) && (!q[n] || q[n] == '/')) {
			*writable = i == 0;
			return true;
		}
	}
	return !strcmp(p, "/mnt/vendor") || !strcmp(p, "/mnt/vendor/");
}

static uint32_t
f_open(const char *p, const char *mode, uint32_t *token)
{
	char l[512];
	bool w;

	if (!local_path(p, l, &w) || (!w && (strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+')))) {
		return ENOENT;
	}
	for (uint32_t i = 0; i < NFILES; i++) {
		if (!files[i].f && !files[i].d) {
			files[i].f = fopen(l, mode);
			*token = i + 1;
			return files[i].f ? 0 : (uint32_t)errno;
		}
	}
	return EMFILE;
}

struct arg { uint8_t *p; uint32_t n; };

static const char *
str(struct arg a, uint32_t n)
{
	return n && n <= a.n && n <= 256 && !a.p[n - 1] ? (const char *)a.p : NULL;
}

static uint32_t
apps_std(uint32_t m, struct arg *in, unsigned ni, struct arg *out, unsigned no, const char **what)
{
	static const char *const dirs[] = { "/vendor/etc/sensors", "/vendor/etc/sensors/config", "/mnt/vendor/persist/sensors/registry/registry" };
	uint32_t w[4] = { 0 }, on = no ? out[0].n : 0;
	const char *a, *b;
	char l[512];
	bool wr;

	if (!ni) {
		return 14;
	}
	memcpy(w, in[0].p, in[0].n < 16 ? in[0].n : 16);
	FILE *f = w[0] >= 1 && w[0] <= NFILES ? files[w[0] - 1].f : NULL;
	DIR *d = w[0] >= 1 && w[0] <= NFILES ? files[w[0] - 1].d : NULL;
	switch (m) {
	case 0:			/* fopen */
		if (ni < 3 || on < 4 || !(a = str(in[1], w[0])) || !(b = str(in[2], w[1]))) {
			return 14;
		}
		*what = a;
		return f_open(a, b, (uint32_t *)(void *)out[0].p);
	case 19: {		/* fopen_with_env */
		uint32_t e = ENOENT;
		if (ni < 5 || on < 4 || !(a = str(in[3], w[2])) || !(b = str(in[4], w[3]))) {
			return 14;
		}
		*what = a;
		if (a[0] == '/') {
			return f_open(a, b, (uint32_t *)(void *)out[0].p);
		}
		for (int i = 0; i < 3 && e; i++) {
			snprintf(l, sizeof(l), "%s/%s", dirs[i], a);
			e = f_open(l, b, (uint32_t *)(void *)out[0].p);
		}
		return e;
	}
	case 2: case 23: case 3: case 11: case 14:	/* fflush fsync fclose rewind clearerr */
		if (!f) {
			return EBADF;
		}
		if (m == 3) {
			files[w[0] - 1].f = NULL;
			return fclose(f) ? 5 : 0;
		}
		m == 11 ? rewind(f) : m == 14 ? clearerr(f) : (void)fflush(f);
		return 0;
	case 4: case 20:	/* fread, fgets */
		if (no < 2 || on < 4 || w[1] > out[1].n) {
			return 14;
		}
		if (!f) {
			return EBADF;
		}
		if (m == 20) {
			s32(out[0].p, fgets((char *)out[1].p, (int)w[1], f) == NULL);
		} else {
			s32(out[0].p, (uint32_t)fread(out[1].p, 1, w[1], f));
			if (on >= 8) {
				s32(out[0].p + 4, feof(f) != 0);
			}
		}
		return 0;
	case 5:			/* fwrite */
		if (ni < 2 || on < 8 || w[1] > in[1].n) {
			return 14;
		}
		if (!f) {
			return EBADF;
		}
		s32(out[0].p, (uint32_t)fwrite(in[1].p, 1, w[1], f));
		s32(out[0].p + 4, 0);
		return ferror(f) ? 5 : 0;
	case 8: case 12: case 13:	/* ftell feof ferror */
		if (on < 4) {
			return 14;
		}
		if (!f) {
			return EBADF;
		}
		s32(out[0].p, m == 8 ? (uint32_t)ftell(f) : m == 12 ? feof(f) != 0 : ferror(f) != 0);
		return 0;
	case 9:			/* fseek */
		return !f ? EBADF : fseek(f, (int32_t)w[1], (int)w[2]) ? 22 : 0;
	case 10: {		/* flen */
		struct stat st;
		if (on < 8) {
			return 14;
		}
		if (!f || fflush(f) || fstat(fileno(f), &st)) {
			return EBADF;
		}
		memcpy(out[0].p, &st.st_size, 8);
		return 0;
	}
	case 15:		/* print_string */
		a = ni > 1 ? str(in[1], w[0]) : NULL;
		say("hub: %s", a ? a : "?");
		return 0;
	case 16:		/* getenv: none set */
		return (uint32_t)-1;
	case 17: case 18:
		return 0;
	case 21: {		/* get_search_paths_with_env */
		uint16_t longest = 0;
		if (ni < 4 || on < 6) {
			return 14;
		}
		for (unsigned i = 0; i < 3; i++) {
			uint32_t n = (uint32_t)strlen(dirs[i]) + 1;
			if (i + 1 < no && out[i + 1].n >= n) {
				memcpy(out[i + 1].p, dirs[i], n);
			}
			longest = n > longest ? (uint16_t)n : longest;
		}
		s32(out[0].p, 3);
		memcpy(out[0].p + 4, &longest, 2);
		return 0;
	}
	case 22:		/* fileExists */
		if (ni < 2 || on < 1 || !(a = str(in[1], w[0]))) {
			return 14;
		}
		*what = a;
		out[0].p[0] = local_path(a, l, &wr) && access(l, F_OK) == 0;
		return 0;
	case 24: case 29: case 30:	/* fremove mkdir rmdir */
		if (ni < 2 || !(a = str(in[1], w[0]))) {
			return 14;
		}
		*what = a;
		if (!local_path(a, l, &wr) || !wr) {
			return ENOENT;
		}
		return (m == 24 ? unlink(l) : m == 29 ? mkdir(l, 0755) : rmdir(l)) ? (uint32_t)errno : 0;
	case 26:		/* opendir */
		if (ni < 2 || on < 8 || !(a = str(in[1], w[0]))) {
			return 14;
		}
		*what = a;
		if (!local_path(a, l, &wr)) {
			return ENOENT;
		}
		for (uint32_t i = 0; i < NFILES; i++) {
			if (!files[i].f && !files[i].d) {
				files[i].d = opendir(l);
				s32(out[0].p, i + 1);
				s32(out[0].p + 4, 0);
				return files[i].d ? 0 : (uint32_t)errno;
			}
		}
		return EMFILE;
	case 27:
		if (!d) {
			return EBADF;
		}
		closedir(d);
		files[w[0] - 1].d = NULL;
		return 0;
	case 28: {		/* readdir: inode, name[255], end flag at 260 */
		struct dirent *e;
		if (on < 264) {
			return 14;
		}
		if (!d) {
			return EBADF;
		}
		memset(out[0].p, 0, 264);
		do {
			e = readdir(d);
		} while (e && strlen(e->d_name) > 254);
		if (!e) {
			s32(out[0].p + 260, 1);
		} else {
			s32(out[0].p, (uint32_t)e->d_ino);
			memcpy(out[0].p + 4, e->d_name, strlen(e->d_name) + 1);
		}
		return 0;
	}
	case 31: {		/* stat */
		struct stat st;
		if (ni < 2 || on < 96 || !(a = str(in[1], w[1]))) {
			return 14;
		}
		*what = a;
		bool found = local_path(a, l, &wr) && stat(l, &st) == 0;
		for (int i = 0; !found && a[0] != '/' && i < 3; i++) {
			snprintf(l, sizeof(l), ROOT "%s/%s", dirs[i], a);
			found = stat(l, &st) == 0;
		}
		if (!found) {
			return ENOENT;
		}
		uint64_t v[12] = { (uint64_t)st.st_size, 0, st.st_ino, (uint64_t)st.st_nlink << 32 | st.st_mode, 0, (uint64_t)st.st_size,
			(uint64_t)STAT_TIMES(st)[0].tv_sec, (uint64_t)STAT_TIMES(st)[0].tv_nsec, (uint64_t)STAT_TIMES(st)[1].tv_sec, (uint64_t)STAT_TIMES(st)[1].tv_nsec,
			(uint64_t)STAT_TIMES(st)[2].tv_sec, (uint64_t)STAT_TIMES(st)[2].tv_nsec };
		memcpy(out[0].p, v, 96);
		return 0;
	}
	case 32:		/* ftrunc */
		f = w[1] >= 1 && w[1] <= NFILES ? files[w[1] - 1].f : NULL;
		return !f || fflush(f) || ftruncate(fileno(f), w[2]) ? EBADF : 0;
	case 33: {		/* frename */
		char t[512];
		if (ni < 3 || !(a = str(in[1], w[1])) || !(b = str(in[2], w[2]))) {
			return 14;
		}
		*what = b;
		if (!local_path(a, l, &wr) || !wr || !local_path(b, t, &wr) || !wr) {
			return ENOENT;
		}
		return rename(l, t) ? (uint32_t)errno : 0;
	}
	default:
		return 20;
	}
}

/* ---- FastRPC to the hub's sensor process (protection domain 2) ---- */
#define POOL 0xC0100000ULL	/* idle RAM: above adspd's pages, below its 0xc0400000 heap */
#define LIST_AT 0x4000u		/* the listener's part; the control calls use the page before */
#define POOL_SIZE 0x28000u
#define REV_MAX 0x10000u
#define PID 0x534eu
#define SC(m, i, o) ((uint32_t)(m) << 24 | (uint32_t)(i) << 16 | (uint32_t)(o) << 8)

struct msg { uint32_t pid, tid; uint64_t ctx; uint32_t handle, sc; uint64_t addr, size; };
struct call { struct msg m; uint32_t off[8]; uint64_t until; int32_t rv; bool queued, waiting, done; };
static struct call ctl, lst;
static uint64_t seq, retry_at;
static int step, tries;
static uint32_t dflt, rev_ctx, rev_n, rev_rv = 0xffffffffu;
static uint8_t reply[REV_MAX], page[POOL_SIZE], request[REV_MAX + 64];
static bool rpc_dead;
static unsigned files_told;

static bool
prepare(struct call *c, uint32_t pid, uint32_t handle, uint32_t sc, const struct arg *a)
{
	uint32_t ni = sc >> 16 & 255, k = ni + (sc >> 8 & 255), base = c == &ctl ? 0 : LIST_AT, cap = c == &ctl ? LIST_AT : POOL_SIZE - LIST_AT, at = 0;

	if (k) {
		at = up(k * 40 + 16 * 8 + 64 * 4, 128);
		memset(page, 0, at);
		for (uint32_t i = 0; i < k; i++) {
			at = up(at, 128);
			if (at + a[i].n > cap) {
				return false;
			}
			uint32_t lp[2] = { a[i].n != 0, i };
			uint64_t pa = POOL + base + at, rb[2] = { pa, a[i].n }, pg[2] = { pa & ~4095ULL, up((uint32_t)(pa & 4095) + a[i].n, 4096) };
			c->off[i] = at;
			memcpy(page + 16 * k + 8 * i, lp, 8);
			if (a[i].n) {
				memcpy(page + 16 * i, rb, 16);
				memcpy(page + 24 * k + 16 * i, pg, 16);
				memset(page + at, 0, a[i].n);
				if (i < ni) {
					memcpy(page + at, a[i].p, a[i].n);
				}
			}
			at += a[i].n;
		}
		at = up(at, 4096);
		if (at > cap || pm_wr(POOL + base, page, at)) {
			return false;
		}
		barrier();
	}
	uint64_t s = seq++;
	c->m = (struct msg){ pid, PID + (step == 1 || c == &lst), (s / 255) << 12 | (s % 255 + 1) << 4 | 2, handle, sc, at ? POOL + base : 0, at };
	c->queued = true;
	c->until = now_ms() + 5000;
	return true;
}

static void
rpc_in(const uint8_t *p, uint32_t n)
{
	uint64_t ctx;

	if (n < 12) {
		return;
	}
	memcpy(&ctx, p, 8);
	struct call *c = lst.waiting && (ctx & ~3ULL) == (lst.m.ctx & ~3ULL) ? &lst : &ctl;
	if (!c->waiting || (ctx & ~3ULL) != (c->m.ctx & ~3ULL)) {
		say("fastrpc: stray answer %llx", (unsigned long long)ctx);
		return;
	}
	c->rv = (int32_t)w32(p + 8);
	c->waiting = false;
	c->done = true;
}

static void
reverse(void)			/* the hub calls us */
{
	uint32_t prim[4], sc, size, at = 0, m;
	struct arg in[8], out[8];
	const char *what = NULL;

	(void)pm_rd(POOL + LIST_AT + lst.off[2], prim, 16);
	rev_ctx = prim[0];
	sc = prim[2];
	size = prim[3];
	m = sc >> 24 & 31;
	uint32_t ni = sc >> 16 & 255, no = sc >> 8 & 255;
	rev_n = 0;
	rev_rv = 14;
	if (size > REV_MAX || ni > 8 || no > 8 || (sc & 255)) {
		return;
	}
	(void)pm_rd(POOL + LIST_AT + lst.off[3], request, up(size, 4));
	for (uint32_t i = 0; i < ni; i++) {
		if (at + 4 > size) {
			return;
		}
		in[i].n = w32(request + at);
		at += 4;
		if (in[i].n) {
			at = up(at, 8);
		}
		if (at > size || in[i].n > size - at) {
			return;
		}
		in[i].p = request + at;
		at += in[i].n;
	}
	if (size - at != 4 * no) {
		return;
	}
	for (uint32_t i = 0; i < no; i++) {
		uint32_t len = w32(request + at + 4 * i), st;
		if (rev_n + 16 > REV_MAX) {
			return;
		}
		st = len ? up(rev_n + 4, 8) : rev_n + 4;
		if (len > REV_MAX - st) {
			return;
		}
		s32(reply + rev_n, len);
		memset(reply + rev_n + 4, 0, st - rev_n - 4 + len);
		out[i] = (struct arg){ reply + st, len };
		rev_n = st + len;
	}
	if (prim[1] == 0) {	/* remotectl: only the module apps_std exists */
		if (m == 0 && ni == 2 && no == 2 && in[0].n >= 8 && out[0].n >= 8) {
			const char *name = str(in[1], w32(in[0].p));
			say("fastrpc: hub opens module %s", name ? name : "?");
			s32(out[0].p, 0x100);
			s32(out[0].p + 4, name && !strcmp(name, "apps_std") ? 0 : 0x3e);
			rev_rv = 0;
		} else {
			rev_rv = m == 1 ? 0 : 20;
		}
	} else if (prim[1] == 0x100) {
		if (m == 31 && ni && in[0].n >= 4) {
			m = w32(in[0].p);
		}
		rev_rv = apps_std(m, in, ni, out, no, &what);
		if (rev_rv && m != 16 && files_told++ < 100) {
			say("file: call %u %s -> %d", m, what ? what : "", (int)rev_rv);
		}
	} else {
		rev_rv = 20;
	}
	if (rev_rv) {
		rev_n = 0;
	}
}

static void
rpc_poll(void)
{
	static const char *const names[] = { "attach to the sensor process", "listener init", "open the default listener", "register" };

	if (rpc_dead || !RPC->open) {
		return;
	}
	if (ctl.done) {
		uint32_t r[2] = { 0 };
		ctl.done = false;
		if (!ctl.rv && step == 2) {
			(void)pm_rd(POOL + ctl.off[2], r, 8);
			dflt = r[0];
			ctl.rv = (int32_t)r[1];
		}
		say("fastrpc: %s: %d (0x%x)", names[step], ctl.rv, r[0]);
		if (!ctl.rv) {
			step++;
		} else if (step == 0 && tries++ < 5) {
			retry_at = now_ms() + 500;
		} else {
			rpc_dead = true;
			return;
		}
	}
	if (lst.done) {
		lst.done = false;
		if (lst.rv) {
			say("fastrpc: listener ended: %d", lst.rv);
			rpc_dead = true;
			return;
		}
		reverse();
	}
	if (step < 4 && !ctl.queued && !ctl.waiting && now_ms() >= retry_at) {
		static const char name[] = "adsp_default_listener";
		uint32_t pid = PID, prim[2] = { sizeof(name), 128 };
		struct arg one = { (uint8_t *)&pid, 4 }, four[4] = { { (uint8_t *)prim, 8 }, { (uint8_t *)(uintptr_t)name, sizeof(name) }, { NULL, 8 }, { NULL, 128 } };
		bool ok = step == 0 ? prepare(&ctl, 0, 1, SC(0, 1, 0), &one) : step == 1 ? prepare(&ctl, PID, 3, SC(3, 0, 0), NULL) :
		    step == 2 ? prepare(&ctl, PID, 0, SC(0, 2, 2), four) : prepare(&ctl, PID, dflt, SC(0, 0, 0), NULL);
		if (!ok) {
			rpc_dead = true;
			return;
		}
	}
	if (step >= 3 && !lst.queued && !lst.waiting) {
		uint32_t prim[4] = { rev_ctx, rev_rv, rev_n, REV_MAX };
		struct arg a[4] = { { (uint8_t *)prim, 16 }, { reply, rev_n }, { NULL, 16 }, { NULL, REV_MAX } };
		if (!prepare(&lst, PID, 3, SC(4, 2, 2), a)) {
			say("fastrpc: answer too long");
			rpc_dead = true;
			return;
		}
	}
	if (lst.queued && sendto_hub(RPC, &lst.m, sizeof(lst.m))) {
		lst.queued = false;
		lst.waiting = true;
	}
	if (ctl.queued && (step != 3 || !lst.queued) && sendto_hub(RPC, &ctl.m, sizeof(ctl.m))) {
		ctl.queued = false;
		ctl.waiting = true;
		ctl.until = now_ms() + 5000;
	}
	if ((ctl.queued || ctl.waiting) && now_ms() > ctl.until) {
		say("fastrpc: %s: no answer", names[step]);
		rpc_dead = true;
	}
}

/* ---- QRTR and the sensor service ---- */
#define CTRL 0xfffffffeu
#define MYPORT 0x4000u
static uint32_t node, see_node, see_port;
static struct { uint32_t n; uint8_t d[256]; } q[32];
static unsigned qh, qn;

static void
qsend(uint32_t type, uint32_t from, uint32_t to_node, uint32_t to_port, const void *p, uint32_t n)
{
	uint32_t h[8] = { 1, type, 1, from, 0, n, to_node, to_port };

	if (qn == 32 || n > 224) {
		say("qrtr: queue full");
		return;
	}
	unsigned s = (qh + qn++) % 32;
	memset(q[s].d, 0, sizeof(q[s].d));
	memcpy(q[s].d, h, 32);
	memcpy(q[s].d + 32, p, n);
	q[s].n = 32 + up(n, 4);
}

struct bytes { const uint8_t *p; uint32_t n; };
struct field { uint32_t no, wire; uint64_t v; struct bytes b; };

static bool
varint(struct bytes *b, uint64_t *v)
{
	*v = 0;
	for (unsigned s = 0; b->n && s < 64; s += 7) {
		uint8_t c = *b->p++;
		b->n--;
		*v |= (uint64_t)(c & 127) << s;
		if (!(c & 128)) {
			return true;
		}
	}
	return false;
}

static bool
next(struct bytes *b, struct field *f)		/* one protobuf field */
{
	uint64_t t, n;

	if (!b->n || !varint(b, &t)) {
		return false;
	}
	*f = (struct field){ .no = (uint32_t)(t >> 3), .wire = t & 7 };
	if (f->wire == 0) {
		return varint(b, &f->v);
	}
	if (f->wire == 2) {
		if (!varint(b, &n)) {
			return false;
		}
	} else if (f->wire == 1 || f->wire == 5) {
		n = f->wire == 1 ? 8 : 4;
	} else {
		return false;
	}
	if (n > b->n) {
		return false;
	}
	f->b = (struct bytes){ b->p, (uint32_t)n };
	if (f->wire != 2) {
		memcpy(&f->v, b->p, n);
	}
	b->p += n;
	b->n -= (uint32_t)n;
	return true;
}

static struct { const char *name; uint64_t lo, hi; bool on; uint32_t samples; } sen[] = {
	{ .name = "ambient_light" }, { .name = "proximity" }, { .name = "accel" }, { .name = "gyro" }, { .name = "mag" }, { .name = "pressure" },
};
#define NSEN (sizeof(sen) / sizeof(sen[0]))
static uint16_t txn_no;
static float lux = -1;
static uint64_t lux_ms;

static void
state(void)
{
	char t[160];
	int n = snprintf(t, sizeof(t), "lux %d.%02d probek %u ms %llu\n", (int)lux, (int)((lux - (float)(int)lux) * 100), sen[0].samples, (unsigned long long)lux_ms);
	int fd = open("/private/var/local/slpid.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);

	if (fd >= 0) {
		(void)write(fd, t, (size_t)n);
		close(fd);
	}
}

/* sns_client_request_msg: suid, msg_id, the susp_config {1, 0}, request { payload } */
static void
see(uint64_t lo, uint64_t hi, uint32_t id, const uint8_t *pay, uint8_t n)
{
	uint8_t b[128], *p = b + 12;

	*p++ = 0x0a; *p++ = 18; *p++ = 0x09; memcpy(p, &lo, 8); p += 8; *p++ = 0x11; memcpy(p, &hi, 8); p += 8;
	*p++ = 0x15; memcpy(p, &id, 4); p += 4;
	*p++ = 0x1a; *p++ = 4; *p++ = 0x08; *p++ = 1; *p++ = 0x10; *p++ = 0;
	*p++ = 0x22; *p++ = (uint8_t)(n + 2); *p++ = 0x12; *p++ = n;
	if (n) {
		memcpy(p, pay, n);
	}
	p += n;
	uint16_t len = (uint16_t)(p - b - 12), tl = len + 2, all = len + 5 + 4, op = 0x20;
	b[0] = 0;
	txn_no++;
	memcpy(b + 1, &txn_no, 2); memcpy(b + 3, &op, 2); memcpy(b + 5, &all, 2);
	b[7] = 1;
	memcpy(b + 8, &tl, 2); memcpy(b + 10, &len, 2);
	*p++ = 0x10; *p++ = 1; *p++ = 0; *p++ = 1;
	qsend(1, MYPORT, see_node, see_port, b, (uint32_t)(p - b));
}

static void
lookup(const char *name)
{
	uint8_t b[48], n = (uint8_t)strlen(name), *p = b;

	*p++ = 0x0a; *p++ = n; memcpy(p, name, n); p += n;
	*p++ = 0x10; *p++ = 1; *p++ = 0x18; *p++ = 1;
	see(0xababababababababULL, 0xababababababababULL, 512, b, (uint8_t)(p - b));
}

static bool
suid(struct bytes b, uint64_t *lo, uint64_t *hi)
{
	struct field f;

	*lo = *hi = 0;
	while (next(&b, &f)) {
		*(f.no == 1 ? lo : hi) = f.v;
	}
	return *lo || *hi;
}

static void
event(uint64_t lo, uint64_t hi, uint32_t id, struct bytes pay)
{
	struct field f;

	if (id == 768) {	/* answer to a lookup: name, list of suids */
		struct bytes name = { 0 };
		uint64_t a = 0, b = 0;
		while (next(&pay, &f)) {
			if (f.no == 1) {
				name = f.b;
			} else if (f.no == 2 && !a && !b) {
				(void)suid(f.b, &a, &b);
			}
		}
		for (unsigned i = 0; i < NSEN; i++) {
			if (name.n >= strlen(sen[i].name) && !memcmp(name.p, sen[i].name, strlen(sen[i].name)) && (a || b) && !sen[i].lo) {
				sen[i].lo = a;
				sen[i].hi = b;
				say("sensor %s: %016llx%016llx", sen[i].name, (unsigned long long)b, (unsigned long long)a);
			}
		}
		return;
	}
	for (unsigned i = 0; i < NSEN; i++) {
		if (sen[i].lo != lo || sen[i].hi != hi) {
			continue;
		}
		if (id != 1025) {
			say("sensor %s: event %u", sen[i].name, id);
			return;
		}
		float v[8] = { 0 };
		unsigned n = 0;
		while (next(&pay, &f)) {
			for (uint32_t o = 0; f.no == 1 && (f.wire == 2 || f.wire == 5) && o + 4 <= f.b.n && n < 8; o += 4) {
				memcpy(&v[n++], f.b.p + o, 4);
			}
		}
		if (sen[i].samples++ < 40) {
			say("sensor %s: %u values: %d %d %d %d (thousandths)", sen[i].name, n, (int)(v[0] * 1000), (int)(v[1] * 1000), (int)(v[2] * 1000), (int)(v[3] * 1000));
		}
		if (i == 0 && n) {	/* the file only when it matters: flash wear */
			float d = v[0] > lux ? v[0] - lux : lux - v[0];
			if (lux < 0 || d >= 1 + lux / 16) {
				lux = v[0];
				lux_ms = now_ms();
				state();
			}
		}
	}
}

static void
see_in(const uint8_t *d, uint32_t n)		/* QMI: answer 0x20, reports 0x21 and 0x22 */
{
	uint16_t op, len;

	if (n < 7) {
		return;
	}
	memcpy(&op, d + 3, 2);
	for (uint32_t i = 7; i + 3 <= n; i += 3u + len) {
		memcpy(&len, d + i + 1, 2);
		if (len > n - i - 3) {
			return;
		}
		const uint8_t *p = d + i + 3;
		if (d[0] == 2 && d[i] == 2 && len == 4 && w32(p)) {
			say("sensor service refuses request %u: %08x", d[1] | d[2] << 8, w32(p));
		} else if (d[0] == 4 && d[i] == 2 && len > 2) {
			struct bytes all = { p + 2, len - 2u }, b = all;
			struct field f, g;
			uint64_t lo = 0, hi = 0;
			while (next(&b, &f)) {
				if (f.no == 1 && f.wire == 2) {
					(void)suid(f.b, &lo, &hi);
				}
			}
			b = all;
			while (next(&b, &f)) {
				uint32_t id = 0;
				struct bytes e = f.b, pay = { 0 };
				if (f.no != 2 || f.wire != 2) {
					continue;
				}
				while (next(&e, &g)) {
					if (g.no == 1) {
						id = (uint32_t)g.v;
					} else if (g.no == 3) {
						pay = g.b;
					}
				}
				event(lo, hi, id, pay);
			}
		}
	}
}

static void
qrtr_in(const uint8_t *p, uint32_t n)
{
	uint32_t h[8], c[5] = { 0 }, at = 32;

	if (n < 32) {
		return;
	}
	memcpy(h, p, 32);
	if (p[0] == 3) {		/* version 2 header: version, type, flags, options length, size, 16-bit addresses */
		uint16_t s[4];
		memcpy(s, p + 8, 8);
		h[1] = p[1];
		h[4] = p[2] & 1;
		h[5] = w32(p + 4);
		h[2] = s[0]; h[3] = s[1]; h[6] = s[2]; h[7] = s[3];
		if (h[3] == 0xfffe) h[3] = CTRL;
		if (h[7] == 0xfffe) h[7] = CTRL;
		at = 16u + p[3] * 4u;
	}
	if (at > n || h[5] > n - at) {
		return;
	}
	if (h[4]) {
		uint32_t r[5] = { 7, h[6], h[7] };
		qsend(7, h[7], h[2], h[3], r, 20);
	}
	if (h[1] == 1 && h[7] == MYPORT) {
		see_in(p + at, h[5]);
		return;
	}
	memcpy(c, p + at, h[5] < 20 ? h[5] : 20);
	if (c[0] == 2 && !node) {
		uint32_t hello[5] = { 2 };
		node = h[2];
		say("qrtr: hello from node %u", node);
		qsend(2, CTRL, node, CTRL, hello, 20);
	} else if (c[0] == 4 && c[4]) {
		say("qrtr: service %u version %u at %u:%u", c[1], c[2] & 255, c[3], c[4]);
		if (c[1] == 400) {
			see_node = c[3];
			see_port = c[4];
		}
	} else if (c[0] == 10) {	/* a lookup: we have no servers */
		uint32_t end[5] = { 4 };
		qsend(4, CTRL, h[2], h[3], end, 20);
	}
}

static void
soc_files(void)			/* what the registry reads to tell phones apart */
{
	uint64_t pa;
	uint32_t n, v;
	char t[6][32];
	static const char *const name[] = { "hw_platform", "platform_subtype", "platform_subtype_id", "platform_version", "soc_id", "revision" };

	if (smem_init_adsp() || smem_get_item(SMEM_HOST_GLOBAL, 137, &pa, &n) || n < 68) {
		say("no socinfo");
		return;
	}
	v = rd32(pa + 8);
	say("socinfo: chip %u, version %u.%u, platform %u, board %x, subtype %u", rd32(pa + 4), v >> 16, v & 0xffff, rd32(pa + 52), rd32(pa + 56), rd32(pa + 64));
	snprintf(t[0], 32, "CEPHEUS\n");
	snprintf(t[1], 32, "Unknown\n");
	snprintf(t[2], 32, "%u\n", rd32(pa + 64));
	snprintf(t[3], 32, "%u\n", rd32(pa + 56));
	snprintf(t[4], 32, "%u\n", rd32(pa + 4));
	snprintf(t[5], 32, "%u.%u\n", v >> 16, v & 0xffff);
	mkdir(ROOT "/sys", 0755);
	mkdir(ROOT "/sys/devices", 0755);
	mkdir(ROOT "/sys/devices/soc0", 0755);
	for (int i = 0; i < 6; i++) {
		char p[128];
		snprintf(p, sizeof(p), ROOT "/sys/devices/soc0/%s", name[i]);
		FILE *f = fopen(p, "w");
		if (f) {
			fputs(t[i], f);
			fclose(f);
		}
	}
}

static bool
poll_all(void)
{
	smp2p_adsp_service();
	glink_poll();
	while (qn && !broken && sendto_hub(QRTR, q[qh].d, q[qh].n)) {
		qh = (qh + 1) % 32;
		qn--;
	}
	rpc_poll();
	return !broken;
}

static void
crash_reason(void)
{
	uint64_t pa;
	uint32_t n;
	char t[132] = "";

	if (smem_get_item(SMEM_HOST_GLOBAL, 424, &pa, &n) == 0 && n) {
		(void)pm_rd(pa, t, n < 128 ? n & ~3u : 128);
		say("hub's own reason: %s", t);
	}
}

/* As a service: first let the audio DSP (which itself waits for the modem) come up; at most five minutes. */
static void
wait_for_audio(void)
{
	struct timeval bt = { 0 };
	size_t n = sizeof(bt);

	(void)sysctlbyname("kern.boottime", &bt, &n, NULL, 0);
	for (int i = 0; i < 150; i++, delay_ms(2000)) {
		struct stat st;
		char b[256] = "";
		int fd = open("/private/var/local/adsp-status.json", O_RDONLY);
		if (fd < 0) {
			continue;
		}
		bool now = fstat(fd, &st) == 0 && STAT_TIMES(st)[1].tv_sec > bt.tv_sec + 20 && read(fd, b, sizeof(b) - 1) > 0;
		close(fd);
		if (now && strstr(b, "\"streaming\"")) {
			delay_ms(5000);
			return;
		}
	}
	say("audio did not come up in five minutes: starting anyway");
}

struct limits { int32_t active; uint32_t active_attr; int32_t inactive; uint32_t inactive_attr; };
int memorystatus_control(uint32_t, int32_t, uint32_t, void *, size_t);

int
main(int argc, char **argv)
{
	struct limits none = { 256, 0, 256, 0 };	/* MB, far more than it uses */
	uint64_t t0, asked = 0;
	bool stream = false;

	signal(SIGPIPE, SIG_IGN);
	(void)unlink("/private/var/local/slpid.txt");	/* the last session's light */
	(void)ftruncate(1, 0);
	(void)memorystatus_control(7, getpid(), 0, &none, sizeof(none));	/* the hub cannot be restarted: keep it off the memory killer's list */
	if (argc > 1 && !strcmp(argv[1], "usluga")) {
		wait_for_audio();
	}
	if (pm_open_dev()) {
		return 1;
	}
	soc_files();
	if (adsp_pas_boot()) {
		crash_reason();
		return 1;
	}
	if (slpi_share(POOL, POOL_SIZE)) {	/* only now: a second time in one boot would be refused */
		return 1;
	}
	for (int i = 0; i < 250 && smem_get_item(SMEM_HOST_ADSP, 480, &rxf, &rxn); i++) {
		if (i == 0) {
			cmd(G_VERSION, 1, 1, NULL, 0);
		}
		delay_ms(20);
	}
	if (rxn < 4096) {
		say("glink: the hub made no ring");
		return 1;
	}
	if (!rd32(desc + 4)) {
		cmd(G_VERSION, 1, 1, NULL, 0);
	}
	for (t0 = now_ms(); poll_all(); delay_ms(stream ? 80 : 2)) {
		uint64_t t = now_ms() - t0;
		if (see_port && !asked) {
			for (unsigned i = 0; i < NSEN; i++) {
				lookup(sen[i].name);
			}
			asked = now_ms();
		}
		if (sen[0].lo && !stream) {
			see(sen[0].lo, sen[0].hi, 514, NULL, 0);	/* on change */
			stream = true;
		}
		if (!stream && t > 90000) {
			say("no light sensor after 90 s (step %d, service %u)", step, see_port);
			t0 = now_ms();
		}
	}
	say("link to the hub lost");
	crash_reason();
	return 1;
}
