/* Podsłuch wywołań Metala (ObjC) dla programu z przebiegi.h: opisy przebiegów, potoki, rysowania, odmowy. */
typedef void *mo; static mo (*mz_kl)(const char *), (*mz_sel)(const char *), (*mz_met)(mo, mo), (*mz_ust)(mo, mo), (*mz_imp)(mo), (*mz_okl)(mo); static mo mz_msg;
#define MM(r, ...) ((r (*)(mo, mo, ##__VA_ARGS__))mz_msg)
static const char *mz_op(mo o) { if (!o) return "nil"; mo d = MM(mo)(o, mz_sel("description")); const char *c = d ? MM(const char *)(d, mz_sel("UTF8String")) : 0; return c ? c : "?"; }
static void mz_dl(const char *t, const char *c) { if (__atomic_fetch_add(&pz_ile, 1, __ATOMIC_RELAXED) >= PZ_MAX) return; static int l; while (__atomic_exchange_n(&l, 1, __ATOMIC_ACQUIRE)) ; write(pz_fd, t, strlen(t)); ul n = strlen(c); write(pz_fd, c, n > 3500 ? 3500 : n); write(pz_fd, "\n", 1); __atomic_store_n(&l, 0, __ATOMIC_RELEASE); }
static int mz_hak(const char *kl, const char *m, void *n, void **o) { mo k = mz_kl(kl), t = k ? mz_met(k, mz_sel(m)) : 0; if (!t) { PZ("BRAK HAKA %s %s\n", kl, m); return 0; } if (mz_imp(t) == n) return 0; *o = mz_imp(t); mz_ust(t, n); return 1; }
static mo (*mo_rce)(mo, mo, mo); static unsigned mz_n[6];
static void mz_zal(const char *n, mo a)
{
	if (!a) return; mo t = MM(mo)(a, mz_sel("texture")), r = MM(mo)(a, mz_sel("resolveTexture")); if (!t && !r) return;
#define TL(o, m) (o ? MM(ul)(o, mz_sel(m)) : 0)
	PZ("   %s tekst %p fmt %lu %lux%lu s%lu tryb%lu | L%lu S%lu | wynik %p fmt %lu %lux%lu\n", n, t, TL(t, "pixelFormat"), TL(t, "width"), TL(t, "height"), TL(t, "sampleCount"), TL(t, "storageMode"), TL(a, "loadAction"), TL(a, "storeAction"), r, TL(r, "pixelFormat"), TL(r, "width"), TL(r, "height"));
}
static mo mn_rce(mo s, mo c, mo d)
{
	mo r = mo_rce(s, c, d); PZ("METAL PRZEBIEG %p\n", r); mo k = MM(mo)(d, mz_sel("colorAttachments"));
	for (ul i = 0; i < 4; i++) { char n[10]; snprintf(n, sizeof(n), "kolor%lu", i); mz_zal(n, MM(mo, ul)(k, mz_sel("objectAtIndexedSubscript:"), i)); }
	mz_zal("glebia", MM(mo)(d, mz_sel("depthAttachment"))); mz_zal("szablon", MM(mo)(d, mz_sel("stencilAttachment"))); return r;
}
static void (*mo_srp)(mo, mo, mo); static void mn_srp(mo s, mo c, mo p) { PZ("  m-potok %p %p\n", s, p); mo_srp(s, c, p); }
static void (*mo_dp)(mo, mo, ul, ul, ul, ul, ul); static void mn_dp(mo s, mo c, ul t, ul a, ul n, ul i, ul b) { PZ("  m-rysuj %p %lu x%lu\n", s, n, i); mo_dp(s, c, t, a, n, i, b); }
static void (*mo_di)(mo, mo, ul, ul, ul, mo, ul, ul, long, ul); static void mn_di(mo s, mo c, ul t, ul n, ul k, mo b, ul o, ul i, long v, ul e) { PZ("  m-rysuj-ind %p %lu x%lu\n", s, n, i); mo_di(s, c, t, n, k, b, o, i, v, e); }
static void (*mo_end)(mo, mo); static void mn_end(mo s, mo c) { PZ("  m-koniec %p\n", s); mo_end(s, c); }
static void (*mo_ref)(mo, mo, mo); static void mn_ref(mo s, mo c, mo w) { mz_dl("METAL ODMOWA ", mz_op(w)); mo_ref(s, c, w); }
static mo (*mo_err)(mo, mo, mo, long, mo); static mo mn_err(mo s, mo c, mo d, long k, mo i) { const char *n = mz_op(d); if (!strstr(n, "POSIX") && !strstr(n, "Cocoa")) { mz_dl("BLAD ", n); mz_dl("     ", mz_op(i)); } return mo_err(s, c, d, k, i); }
static mo (*mo_fn)(mo, mo, mo); static mo mn_fn(mo s, mo c, mo n) { mo r = mo_fn(s, c, n); if (!r) mz_dl("BRAK FUNKCJI ", mz_op(n)); return r; }
static mo (*mo_ps)(mo, mo, mo, mo *); static mo mn_ps(mo s, mo c, mo d, mo *e) { mo r = mo_ps(s, c, d, e); PZ("M-POTOK %p\n", r); if (!r) mz_dl("POTOK NIEUDANY ", mz_op(d)); return r; }
static void mz_start(void)
{
	static int raz; if (raz) return; raz = 1; if (!pz()) return;
	void *h = dlopen("/usr/lib/libobjc.A.dylib", 2); mz_kl = dlsym(h, "objc_getClass"); mz_sel = dlsym(h, "sel_registerName"); mz_met = dlsym(h, "class_getInstanceMethod"); mz_ust = dlsym(h, "method_setImplementation"); mz_imp = dlsym(h, "method_getImplementation"); mz_okl = dlsym(h, "object_getClass"); mz_msg = dlsym(h, "objc_msgSend");
	mz_hak("NBCommandBuffer", "renderCommandEncoderWithDescriptor:", mn_rce, (void **)&mo_rce); mz_hak("NBCommandBuffer", "refuse:", mn_ref, (void **)&mo_ref);
	mz_hak("NBRenderEncoder", "setRenderPipelineState:", mn_srp, (void **)&mo_srp); mz_hak("NBRenderEncoder", "drawPrimitives:vertexStart:vertexCount:instanceCount:baseInstance:", mn_dp, (void **)&mo_dp);
	mz_hak("NBRenderEncoder", "drawIndexedPrimitives:indexCount:indexType:indexBuffer:indexBufferOffset:instanceCount:baseVertex:baseInstance:", mn_di, (void **)&mo_di); mz_hak("NBEncoder", "endEncoding", mn_end, (void **)&mo_end);
	mz_hak("NBLibrary", "newFunctionWithName:", mn_fn, (void **)&mo_fn);

}
