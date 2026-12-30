/*
 * SpringBoard: lżejsza Biblioteka aplikacji i Centrum sterowania. Pomysły z ios27-s9plus-exynos (s9sb.m, punkty 1, 9 i 11, licencja MIT),
 * przepisane w C pod iOS 26.5.2.
 *  t: pełnoekranowe tło z rozmyciem (MTMaterialLayer) brane w 1/4 rozdzielczości,
 *  p: Centrum trzyma pasek stanu między otwarciami, k: jego okno przejmuje klawiaturę dopiero po 1,2 s.
 * Wyłącznik: plik /private/var/local/bez-centrum; litery w środku wyłączają pojedyncze punkty, pusty plik wszystko (działa od razu).
 */
typedef struct { double x, y, w, h; } prost; typedef struct { double a, b, c, d, tx, ty; } przek;
typedef void *ob; static ob (*c_kl)(const char *), (*c_sel)(const char *), (*c_ret)(ob), (*c_met)(ob, ob); static void (*c_rel)(ob); static ob c_msg; static ob (*c_imp)(ob), (*c_ust)(ob, ob); static char *(*c_typ)(ob); static signed char (*c_dod)(ob, ob, ob, const char *);
static void (*c_po)(u64, ob, void *, void (*)(void *)); static u64 (*c_czas)(u64, long long); static ob c_gl; static int (*c_watek)(void);
static ob s_bounds, s_super, s_trans, s_frame, s_alpha, s_hid, s_ishid, s_key, s_frame_g;
static ob k_pas, k_wew; static int c_poz, c_wpas; static long c_kier = 1; static unsigned c_n[6];
static int bez(char l)
{
	char b[8] = { 0 }; int f = open("/private/var/local/bez-centrum", 0); if (f < 0) return 0;
	extern long read(int, void *, ul); long n = read(f, b, 7); close(f); if (n <= 0 || b[0] == '\n') return 1;
	for (int i = 0; i < n; i++) if (b[i] == l) return 1;
	return 0;
}
static void c_log(const char *co)
{
	char b[200]; int n = snprintf(b, sizeof(b), "centrum: %s | tlo %u, pasek %u/%u, wewn %u/%u, okno %u\n", co, c_n[0], c_n[1], c_n[2], c_n[3], c_n[4], c_n[5]);
	int f = open("/private/var/local/centrum.log", 0x209, 0666); if (f >= 0) { write(f, b, (ul)n); close(f); }
}
static void podepnij(const char *kl, const char *m, ob nowa, void *gdzie)
{
	ob k = c_kl(kl), s = c_sel(m), t = k ? c_met(k, s) : 0; if (!t) { char b[120]; snprintf(b, sizeof(b), "brak %s %s", kl, m); c_log(b); return; }
	*(ob *)gdzie = c_imp(t); __atomic_thread_fence(__ATOMIC_SEQ_CST); if (!c_dod(k, s, nowa, c_typ(t))) c_ust(t, nowa);	/* metoda odziedziczona: tylko dla tej klasy */
}
/* t */
#include "drzewo.h"
static void (*o_ska)(ob, ob, double);
static void n_ska(ob l, ob c, double v)
{
	d_sprawdz();
	if (v > .25) { prost r = ((prost (*)(ob, ob))c_msg)(l, s_bounds); if (r.w >= 370 && r.h >= 700 && !bez('t')) { v = .25; c_n[0]++; } }
	o_ska(l, c, v);
}
/* p */
static int znowu(ob k, prost f)
{
	if (!k || c_kier != 1 || ((ob (*)(ob, ob))c_msg)(k, s_super) || bez('p')) return 0;
	((void (*)(ob, ob, przek))c_msg)(k, s_trans, (przek){ 1, 0, 0, 1, 0, 0 }); ((void (*)(ob, ob, prost))c_msg)(k, s_frame, f);
	((void (*)(ob, ob, double))c_msg)(k, s_alpha, 1); ((void (*)(ob, ob, int))c_msg)(k, s_hid, 0); return 1;
}
static void trzymaj(ob *gdzie, ob r) { if (c_kier != 1 || !r || *gdzie == r) return; ob st = *gdzie; *gdzie = c_ret(r); if (st) c_rel(st); }
static ob (*o_pas)(ob, ob, prost, ob);
static ob n_pas(ob s, ob c, prost f, ob ekran)
{
	c_n[2]++; if (znowu(k_pas, f)) { c_n[1]++; c_rel(s); return c_ret(k_pas); }
	c_wpas++; ob r = o_pas(s, c, f, ekran); c_wpas--; trzymaj(&k_pas, r); return r;
}
static ob (*o_wew)(ob, ob, prost, int, int, ob);
static ob n_wew(ob s, ob c, prost f, int a, int b, ob p)
{
	int moj = c_poz && !c_wpas && c_watek(); if (moj) { c_n[4]++; if (znowu(k_wew, f)) { c_n[3]++; c_rel(s); return c_ret(k_wew); } }
	ob r = o_wew(s, c, f, a & 255, b & 255, p); if (moj) trzymaj(&k_wew, r); return r;
}
static void (*o_tryb)(ob, ob, ul, long); static void n_tryb(ob s, ob c, ul m, long o) { if (m) c_kier = o; o_tryb(s, c, m, o); }
#include "lekkie.h"
static ob (*o_poc)(ob, ob, int, int); static ob n_poc(ob s, ob c, int a, int i) { c_poz++; ob r = o_poc(s, c, a & 255, i & 255); c_poz--; c_log("otwarcie"); drzewo(s); lekkie(s); return r; }
/* k */
static void (*o_okno)(ob, ob);
static void okno_potem(void *w) { if (!((signed char (*)(ob, ob))c_msg)(w, s_ishid) && !((signed char (*)(ob, ob))c_msg)(w, s_key)) o_okno(w, c_sel("makeKeyAndVisible")); c_rel(w); }
static void n_okno(ob w, ob c) { c_n[5]++; if (bez('k')) { o_okno(w, c); return; } ((void (*)(ob, ob, int))c_msg)(w, s_hid, 0); c_po(c_czas(0, 1200000000ll), c_gl, c_ret(w), okno_potem); }
#include "karty.h"
#include "glosnosc.h"
#include "szukaj.h"
#include "zlap.h"
#include "latarka.h"
#include "ikona.h"
__attribute__((constructor)) static void centrum_start(void)
{
	int szuk = !strcmp(getprogname(), "Spotlight"); if (!szuk && strcmp(getprogname(), "SpringBoard")) return;
	void *g = (void *)-2;
#define D(z, n) *(void **)&z = dlsym(g, n); if (!z) { c_log("brak " n); return; }
	D(c_kl, "objc_getClass") D(c_sel, "sel_registerName") D(c_ret, "objc_retain") D(c_rel, "objc_release") D(c_met, "class_getInstanceMethod") D(c_msg, "objc_msgSend") D(c_imp, "method_getImplementation") D(c_ust, "method_setImplementation")
	D(c_typ, "method_getTypeEncoding") D(c_dod, "class_addMethod") D(c_po, "dispatch_after_f") D(c_czas, "dispatch_time") D(c_gl, "_dispatch_main_q") D(c_watek, "pthread_main_np")
	s_bounds = c_sel("bounds"); s_super = c_sel("superview"); s_trans = c_sel("setTransform:"); s_frame = c_sel("setFrame:"); s_alpha = c_sel("setAlpha:"); s_hid = c_sel("setHidden:"); s_ishid = c_sel("isHidden"); s_key = c_sel("isKeyWindow"); s_frame_g = c_sel("frame");
	if (szuk) { podepnij("SPUITextField", "selectAll:", (ob)n_zazn, &o_zazn); c_log("szukaj: start"); return; }
	if (!c_kl("SBControlCenterWindow")) { c_log("brak okna Centrum"); return; }
	karty(); zlap(); latarka(); ikona();
	podepnij("MTMaterialLayer", "setScale:", (ob)n_ska, &o_ska);
	podepnij("CCUIStatusBar", "initWithFrame:screen:", (ob)n_pas, &o_pas);
	podepnij("STUIStatusBar_Wrapper", "_initWithFrame:showForegroundView:wantsServer:inProcessStateProvider:", (ob)n_wew, &o_wew);
	podepnij("CCUIHeaderPocketView", "setMode:orientationHint:", (ob)n_tryb, &o_tryb);
	podepnij("CCUIMainViewController", "_beginPresentationAnimated:interactive:", (ob)n_poc, &o_poc);
	podepnij("SBControlCenterWindow", "makeKeyAndVisible", (ob)n_okno, &o_okno);
	podepnij("_TtC5UIKitP33_ACD4A08F4BE9D00246F2A9C24A80CA8817UISDFBackdropView", "layoutSubviews", (ob)n_ukl1, &o_ukl1);
	podepnij("UIKit.UISDFView", "layoutSubviews", (ob)n_ukl2, &o_ukl2);
	podepnij("SBHLibraryCategoryPodIconListView", "layoutSubviews", (ob)n_kat, &o_kat);
	podepnij("SBHSearchTextField", "layoutSubviews", (ob)n_pole, &o_pole);
	podepnij("SBElasticValueViewController", "centerForState:sliderSize:bounds:", (ob)n_srodek, &o_srodek);
	c_log("start");
}
