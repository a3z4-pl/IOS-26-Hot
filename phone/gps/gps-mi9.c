/*
 * gps-mi9: GNSS from the Snapdragon modem (QMI LOC, service 0x10) over wland's /var/run/hot-qrtr.sock.
 *
 *   gps-mi9 proba [SECONDS]     engine state, satellites and fixes
 *   gps-mi9 usluga              the same, while an app uses the location; fixes go to locationd (CLSimulationManager)
 *   gps-mi9 sprawdz [SECONDS]   what CoreLocation gives an app
 *   gps-mi9 stan [SECONDS]      the arrow in the status bar: 2 = an app uses the location
 *   gps-mi9 test [SECONDS]      a made-up position (Warsaw) for iOS, without the modem
 * Coordinates are never printed. Needs the entitlement com.apple.locationd.simulation (tools/podpisz.py).
 *
 * Message layout after libqmi's qmi-service-loc.json (field ids only, no code taken).
 */
#include <stdint.h>
#include <stddef.h>

int printf(const char *, ...) __attribute__((format(printf, 1, 2)));
int socket(int, int, int), connect(int, const void *, unsigned), close(int), atoi(const char *);
long read(int, void *, size_t), write(int, const void *, size_t), time(long *);
int poll(void *, unsigned, int), strcmp(const char *, const char *), setvbuf(void *, char *, int, size_t);
void *memcpy(void *, const void *, size_t), *memset(void *, int, size_t);
extern void *__stdoutp;
void *dlopen(const char *, int), *dlsym(void *, const char *);

/* --- Objective-C without an SDK --- */
typedef void *id;
static id (*cls)(const char *);
static void *(*sel)(const char *), *send_;
static void *(*pool_push)(void);
static void (*pool_pop)(void *);
#define M(ret, ...) ((ret (*)(id, void *, ##__VA_ARGS__))send_)
#define S(name) sel(name)
static id sim;
static int (*icon)(void *);
static int on;			/* the simulation runs */
static int push;			/* 1: clear the queue first, 2: start again */

static int objc_up(void)
{
	void *o = dlopen("/usr/lib/libobjc.A.dylib", 2);
	void *cl = dlopen("/System/Library/Frameworks/CoreLocation.framework/CoreLocation", 2);
	if (!o || !cl)
		return -1;
	icon = dlsym(cl, "CLGetStatusBarIconState");
	cls = dlsym(o, "objc_getClass"); sel = dlsym(o, "sel_registerName"); send_ = dlsym(o, "objc_msgSend");
	pool_push = dlsym(o, "objc_autoreleasePoolPush"); pool_pop = dlsym(o, "objc_autoreleasePoolPop");
	return 0;
}

/* the arrow in the status bar: 1 = nobody, 2 = an app uses the location (and for some seconds after) */
static int wanted(void)
{
	long out[8] = { 0 };
	return icon && icon(out) == 2;
}

static void ios_begin(void)
{
	sim = M(id)(M(id)(cls("CLSimulationManager"), S("alloc")), S("init"));
	M(void)(sim, S("stopLocationSimulation"));
	M(void)(sim, S("clearSimulatedLocations"));
	M(void, uint8_t)(sim, S("setLocationDeliveryBehavior:"), 0);	/* hand it on at once */
	M(void, uint8_t)(sim, S("setLocationRepeatBehavior:"), 1);	/* keep the last one */
}

static void ios_end(void)			/* back to what iOS finds by itself */
{
	if (on)
		M(void)(sim, S("stopLocationSimulation"));
	M(void)(sim, S("clearSimulatedLocations"));
	on = 0;
}

static void ios_fix(double la, double lo, double alt, double h, double v, double course, double speed)
{
	static unsigned n;
	void *p = pool_push();
	id now = M(id)(cls("NSDate"), S("date"));
	id l = M(id)(cls("CLLocation"), S("alloc"));
	l = ((id (*)(id, void *, double, double, double, double, double, double, double, id))send_)(l,
		S("initWithCoordinate:altitude:horizontalAccuracy:verticalAccuracy:course:speed:timestamp:"), la, lo, alt, h, v, course, speed, now);
	if (++n % 300 == 0 || push & 1)			/* the played ones stay in locationd's list */
		M(void)(sim, S("clearSimulatedLocations"));
	M(void, id)(sim, S("appendSimulatedLocation:"), l);
	M(void)(sim, S("flush"));
	if (!on++ || n % 300 == 0 || push & 2)
		M(void)(sim, S("startLocationSimulation"));
	M(void)(l, S("release"));
	pool_pop(p);
}
struct tval { long s; int us; int pad; };
int gettimeofday(struct tval *, void *);

struct msg { uint32_t type, node, port, service, instance, len; };	/* hot_qrtr.h */
enum { DATA = 1, NEW_SERVER = 4, DEL_SERVER = 5, LOC = 0x10 };

static int fd = -1;
static uint32_t node, port;
static uint16_t txn;
static uint8_t in[65536];
static size_t have;

static uint64_t ms(void) { struct tval t; gettimeofday(&t, 0); return (uint64_t)t.s * 1000 + (uint64_t)t.us / 1000; }

static int put(const void *p, size_t n)
{
	const uint8_t *b = p;
	while (n) {
		long k = write(fd, b, n);
		if (k <= 0)
			return -1;
		b += k; n -= (size_t)k;
	}
	return 0;
}

/* one QMI request: id, then (tag, size, value) triples already packed in tlv */
static void req(uint16_t id, const uint8_t *tlv, uint16_t n)
{
	uint8_t b[sizeof(struct msg) + 7 + 256];
	struct msg m = { DATA, node, port, 0, 0, 7u + n };
	memcpy(b, &m, sizeof(m));
	uint8_t *q = b + sizeof(m);
	txn++;
	q[0] = 0; memcpy(q + 1, &txn, 2); memcpy(q + 3, &id, 2); memcpy(q + 5, &n, 2); memcpy(q + 7, tlv, n);
	if (put(b, sizeof(m) + 7 + n))
		printf("gps: send failed\n");
}

static uint16_t tl(uint8_t *b, uint16_t o, uint8_t tag, const void *v, uint16_t n)
{
	b[o] = tag; memcpy(b + o + 1, &n, 2); memcpy(b + o + 3, v, n);
	return (uint16_t)(o + 3 + n);
}

static const uint8_t *get(const uint8_t *t, unsigned n, uint8_t tag, unsigned want)
{
	for (unsigned o = 0; o + 3 <= n; ) {
		unsigned l = t[o + 1] | (unsigned)t[o + 2] << 8;
		if (o + 3 + l > n)
			break;
		if (t[o] == tag && l >= want)
			return t + o + 3;
		o += 3 + l;
	}
	return 0;
}

static uint32_t u32(const uint8_t *p) { uint32_t v = 0; if (p) memcpy(&v, p, 4); return v; }
static double f32d(const uint8_t *p, double none) { float v; if (!p) return none; memcpy(&v, p, 4); return (double)v; }
static float f32(const uint8_t *p) { float v = -1; if (p) memcpy(&v, p, 4); return v; }

static void inject_time(void)
{
	uint8_t b[64]; uint16_t o = 0;
	uint64_t now = ms(); uint32_t unc = 1000;
	o = tl(b, o, 0x01, &now, 8);
	o = tl(b, o, 0x02, &unc, 4);
	req(0x38, b, o);
}

static void begin(void)
{
	uint8_t b[64]; uint16_t o;
	uint64_t ev = 0x1 | 0x2 | 0x10 | 0x20 | 0x40 | 0x80 | 0x100;	/* fixes, satellites, requests, engine, session */
	uint8_t ses = 1; uint32_t one = 1, high = 3, iv = 1000;
	o = tl(b, 0, 0x01, &ev, 8); req(0x21, b, o);
	req(0x4b, b, 0);			/* operation mode? */
	req(0x3b, b, 0);			/* engine lock? */
	inject_time();
	o = tl(b, 0, 0x01, &ses, 1);
	o = tl(b, o, 0x10, &one, 4);		/* periodic */
	o = tl(b, o, 0x11, &high, 4);
	o = tl(b, o, 0x12, &one, 4);		/* intermediate reports */
	o = tl(b, o, 0x13, &iv, 4);
	req(0x22, b, o);
}

static uint64_t t0, first;
static int verbose;
static double lasth = -1;
static int fixes, sent;

static void qmi(const uint8_t *q, unsigned n)
{
	if (n < 7)
		return;
	uint16_t id, len; memcpy(&id, q + 3, 2); memcpy(&len, q + 5, 2);
	const uint8_t *t = q + 7;
	if (7u + len > n)
		return;
	double s = (double)(ms() - t0) / 1000;
	if (q[0] == 2) {
		const uint8_t *r = get(t, len, 0x02, 4);
		if (verbose)
			printf("[%5.1f] resp %#x: result %u error %u\n", s, id, r ? r[0] : 9, r ? r[2] | r[3] << 8 : 9);
		return;
	}
	if (id == 0x24) {
		uint32_t st = u32(get(t, len, 0x01, 4));
		const uint8_t *c = get(t, len, 0x2c, 1);
		int pos = get(t, len, 0x10, 8) && get(t, len, 0x11, 8);
		fixes += st == 0 && pos;
		double h = f32d(get(t, len, 0x12, 4), -1);
		if (h < 0 && get(t, len, 0x14, 4))
			h = f32d(get(t, len, 0x14, 4), -1);		/* the long axis of the ellipse */
		if (pos && sim && h > 0 && h < 5000) {
			double la, lo, sp = f32d(get(t, len, 0x18, 4), -1);
			memcpy(&la, get(t, len, 0x10, 8), 8); memcpy(&lo, get(t, len, 0x11, 8), 8);
			if (la != 0 || lo != 0) {
				ios_fix(la, lo, f32d(get(t, len, 0x1b, 4), 0), h, f32d(get(t, len, 0x1c, 4), -1),
				        sp > 0.5 ? f32d(get(t, len, 0x20, 4), -1) : -1, sp);
				sent++;
				lasth = h;
				if (!first)
					first = ms();
			}
		}
		if (verbose)
			printf("[%5.1f] fix: status %u, position %s, accuracy %.0f m, satellites %u, technology %#x\n", s, st, pos ? "yes" : "no",
		       h, c ? c[0] : 0, u32(get(t, len, 0x23, 4)));
	} else if (id == 0x25) {
		const uint8_t *v = 0; unsigned l = 0, seen = 0, track = 0; float best = 0;
		for (unsigned o = 0; o + 3 <= len; o += 3 + (t[o + 1] | (unsigned)t[o + 2] << 8))
			if (t[o] == 0x10) { v = t + o + 3; l = t[o + 1] | (unsigned)t[o + 2] << 8; }
		for (unsigned i = 0; v && i < v[0] && 1 + 28 * (i + 1) <= l; i++) {
			float snr = f32(v + 1 + 28 * i + 24);
			seen++;
			if (snr > 0) track++;
			if (snr > best) best = snr;
		}
		if (verbose)
			printf("[%5.1f] satellites: %u listed, %u with signal, best %.0f dB-Hz\n", s, seen, track, (double)best);
	} else if (id == 0x28) {
		if (verbose)
			printf("[%5.1f] modem asks for the time\n", s);
		inject_time();
	} else {
		if (verbose)
			printf("[%5.1f] indication %#x (%u bytes), first value %u, tag 0x10 = %u\n", s, id, len, u32(get(t, len, 0x01, 4)), u32(get(t, len, 0x10, 4)));
	}
}

static int pump(int wait, int *started)
{
	struct { int fd; short ev, re; } p = { fd, 1, 0 };
	if (poll(&p, 1, wait) <= 0)
		return 0;
	long k = read(fd, in + have, sizeof(in) - have);
	if (k <= 0)
		return -1;
	have += (size_t)k;
	size_t o = 0;
	while (have - o >= sizeof(struct msg)) {
		struct msg m; memcpy(&m, in + o, sizeof(m));
		if (m.len > 16384)
			return -1;
		if (have - o < sizeof(m) + m.len)
			break;
		if (m.type == NEW_SERVER && m.service == LOC && m.node == 0 && !*started) {
			node = m.node; port = m.port; *started = 1;
			if (verbose)
				printf("gps: LOC service, instance %#x\n", m.instance);
			begin();
		} else if (m.type == DATA && *started && m.port == port && m.node == node) {
			qmi(in + o + sizeof(m), m.len);
		}
		o += sizeof(m) + m.len;
	}
	for (size_t i = o; i < have; i++)
		in[i - o] = in[i];
	have -= o;
	return 0;
}

static int link_up(void)
{
	struct { uint8_t len, fam; char path[104]; } a = { sizeof(a), 1, "/var/run/hot-qrtr.sock" };
	have = 0;
	fd = socket(1, 1, 0);
	if (fd >= 0 && !connect(fd, &a, sizeof(a)))
		return 0;
	close(fd);
	return -1;
}

static void link_down(int started)
{
	if (started) {
		uint8_t b[8], ses = 1;
		req(0x23, b, tl(b, 0, 0x01, &ses, 1));
		pump(500, &started);
	}
	close(fd);
}

static int check(int sec, const char *bundle)
{
	if (objc_up())
		return 1;
	void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", 2);
	int (*run)(id, double, uint8_t) = dlsym(cf, "CFRunLoopRunInMode");
	id mode = *(id *)dlsym(cf, "kCFRunLoopDefaultMode");
	id path = M(id, const char *)(cls("NSString"), S("stringWithUTF8String:"), bundle);
	id m = M(id, id)(M(id)(cls("CLLocationManager"), S("alloc")), S("initWithEffectiveBundlePath:"), path);
	M(void, double)(m, S("setDesiredAccuracy:"), -1);
	M(void)(m, S("startUpdatingLocation"));
	for (int i = 0; i < sec; i++) {
		run(mode, 1, 0);
		id l = M(id)(m, S("location"));
		int st = M(int)(m, S("authorizationStatus"));
		if (!l) {
			printf("  %2d s: authorization %d, no location\n", i, st);
			continue;
		}
		double age = -M(double)(M(id)(l, S("timestamp")), S("timeIntervalSinceNow"));
		printf("  %2d s: authorization %d, accuracy %.0f m, %.0f s old\n", i, st, M(double)(l, S("horizontalAccuracy")), age);
	}
	return 0;
}

int main(int argc, char **argv)
{
	int sec = argc > 2 ? atoi(argv[2]) : 40, started = 0;
	setvbuf(__stdoutp, 0, 1, 0);
	if (argc > 1 && !strcmp(argv[1], "sprawdz"))
		return check(sec, argc > 3 ? argv[3] : "/System/Library/LocationBundles/TimeZone.bundle");
	if (argc > 1 && !strcmp(argv[1], "stan")) {		/* the arrow, every second */
		if (objc_up())
			return 1;
		for (int i = 0; i < sec; i++, poll(0, 0, 1000)) {
			long out[8] = { 0 };
			printf("%d ", icon(out));
		}
		printf("\n");
		return 0;
	}
	if (argc > 1 && !strcmp(argv[1], "test")) {		/* no modem: the middle of Warsaw */
		if (objc_up())
			return 1;
		ios_begin();
		for (int i = 0; i < sec; i++, poll(0, 0, 1000))
			ios_fix(52.2297, 21.0122, 100, 10, 10, -1, 0);
		ios_end();
		poll(0, 0, 500);
		return 0;
	}
	if (argc < 2 || (strcmp(argv[1], "proba") && strcmp(argv[1], "usluga"))) {
		printf("gps-mi9 proba|usluga|sprawdz|stan|test [SECONDS]\n");
		return 2;
	}
	if (!strcmp(argv[1], "proba")) {
		verbose = 1;
		if (link_up())
			return printf("gps: no connection to wland\n"), 1;
		t0 = ms();
		while (ms() - t0 < (uint64_t)sec * 1000 && pump(500, &started) >= 0)
			;
		link_down(started);
		printf("gps: %d final fixes in %d s\n", fixes, sec);
		return 0;
	}
	/* usluga: the engine runs only while an app uses the location */
	if (objc_up() || !icon)
		return printf("gps: no CoreLocation\n"), 1;
	ios_begin();
	for (;;) {
		while (!wanted())
			poll(0, 0, 2000);
		if (link_up()) {			/* the modem is not up yet */
			printf("gps: wanted, but wland does not answer\n");
			poll(0, 0, 5000);
			continue;
		}
		uint64_t seen, asked;
		printf("gps: on\n");
		t0 = seen = asked = ms();
		started = fixes = sent = 0; first = 0;
		while (ms() - seen < 20000) {
			if (pump(1000, &started) < 0)
				break;
			if (ms() - asked >= 2000) {
				asked = ms();
				if (wanted())
					seen = asked;
			}
		}
		link_down(started);
		ios_end();
		printf("gps: off after %d s, first position after %.0f s, %d given to iOS, last accuracy %.0f m\n",
		       (int)((ms() - t0) / 1000), first ? (double)(first - t0) / 1000 : -1, sent, lasth);
	}
}
