/*
 * Podsłuch przebiegów rysowania jednego programu: plik /private/var/local/przebiegi-NAZWA włącza zapis do /private/var/local/przebiegi.log
 * (cel, formaty, próbki, wczytanie/zapis, rozwiązanie, liczba rysowań). Tylko do diagnostyki; włącza go #include w nakladka.c.
 */
static int pz_stan; static int pz_fd = -1; static unsigned pz_ile;
#ifndef PZ_MAX
#define PZ_MAX 6000
#endif
static int pz(void)
{
	if (pz_stan) return pz_stan == 1;
	char p[200]; snprintf(p, sizeof(p), "/private/var/local/przebiegi-%s", getprogname());
	if (access(p, 0)) { pz_stan = 2; return 0; }
	snprintf(p, sizeof(p), "/private/var/local/przebiegi.log");
	pz_fd = open(p, 0x601, 0666); char b[260]; snprintf(b, sizeof(b), "przebiegi: %s fd %d", p, pz_fd); dziennik(b);
	pz_stan = pz_fd >= 0 ? 1 : 2; return pz_stan == 1;
}
static int pz_pisz = 1;	/* -DPZ_CHWILA: tylko gdy istnieje plik /private/var/local/pz-teraz, sprawdzany przy zgłoszeniach */
#define PZ(...) do { if (pz() && pz_pisz && __atomic_fetch_add(&pz_ile, 1, __ATOMIC_RELAXED) < PZ_MAX) { char pb[400]; int pn = snprintf(pb, sizeof(pb), __VA_ARGS__); if (pn > 399) pn = 399; write(pz_fd, pb, (ul)pn); } } while (0)
typedef struct { u64 k; unsigned f, w, h, s, u, z; } pz_o; static pz_o pz_t[4096]; static unsigned pz_tn;
static void pz_dod(u64 k, pz_o o) { o.k = k; pz_t[__atomic_fetch_add(&pz_tn, 1, __ATOMIC_RELAXED) & 4095] = o; }
static pz_o pz_zn(u64 k) { for (unsigned i = 1; i <= 4096; i++) { pz_o *o = &pz_t[(pz_tn - i) & 4095]; if (o->k == k) return *o; } return (pz_o){ 0 }; }
static PFN_vkCreateImage z_ci; static VkResult VKAPI_CALL q_ci(VkDevice d, const VkImageCreateInfo *i, const VkAllocationCallbacks *a, VkImage *m)
{ VkResult r = z_ci(d, i, a, m); if (pz()) { if (r) PZ("OBRAZ ODMOWA %d fmt %d %ux%u s%d u%x\n", r, i->format, i->extent.width, i->extent.height, i->samples, i->usage); else pz_dod((u64)*m, (pz_o){ .f = i->format, .w = i->extent.width, .h = i->extent.height, .s = i->samples, .u = i->usage, .z = i->tiling }); } return r; }
static PFN_vkCreateImageView z_cv; static VkResult VKAPI_CALL q_cv(VkDevice d, const VkImageViewCreateInfo *i, const VkAllocationCallbacks *a, VkImageView *v)
{ VkResult r = z_cv(d, i, a, v); if (pz() && !r) { pz_o o = pz_zn((u64)i->image); o.f = i->format; o.z |= (unsigned)((u64)i->image >> 4) << 4; pz_dod((u64)*v, o); } return r; }
typedef struct { u64 c; unsigned d, v, p, vp; } pz_b; static pz_b pz_bt[64];
static pz_b *pz_bz(VkCommandBuffer c) { pz_b *w = 0; for (unsigned i = 0; i < 64; i++) { if (pz_bt[i].c == (u64)c) return &pz_bt[i]; if (!pz_bt[i].c && !w) w = &pz_bt[i]; } if (!w) w = &pz_bt[(u64)c >> 6 & 63]; w->c = (u64)c; w->d = w->v = w->p = 0; return w; }
static void pz_at(const char *n, const VkRenderingAttachmentInfo *a)
{
	if (!a || !a->imageView) return; pz_o o = pz_zn((u64)a->imageView), q = pz_zn((u64)a->resolveImageView);
	PZ("   %s %x fmt %u %ux%u s%u u%x lin%u | L%d S%d R%d->%x fmt %u %ux%u | czysc %.2f %.2f %.2f %.2f\n", n, o.z >> 4, o.f, o.w, o.h, o.s, o.u, o.z & 1, a->loadOp, a->storeOp, a->resolveMode, q.z >> 4, q.f, q.w, q.h,
	   (double)a->clearValue.color.float32[0], (double)a->clearValue.color.float32[1], (double)a->clearValue.color.float32[2], (double)a->clearValue.color.float32[3]);
}
static PFN_vkCmdBeginRendering z_br; static void VKAPI_CALL q_br(VkCommandBuffer c, const VkRenderingInfo *i)
{
	if (pz()) { PZ("PRZEBIEG %x flagi %x %dx%d+%d+%d warstw %u\n", (unsigned)((u64)c >> 4), i->flags, i->renderArea.extent.width, i->renderArea.extent.height, i->renderArea.offset.x, i->renderArea.offset.y, i->layerCount);
		for (unsigned k = 0; k < i->colorAttachmentCount; k++) pz_at("kolor", i->pColorAttachments + k); pz_at("glebia", i->pDepthAttachment); pz_b *b = pz_bz(c); b->d = b->v = b->p = 0; }
	z_br(c, i);
}
static PFN_vkCmdEndRendering z_er; static void VKAPI_CALL q_er(VkCommandBuffer c) { if (pz()) { pz_b *b = pz_bz(c); PZ("   KONIEC %x rysowan %u, wierzcholkow %u, potokow %u\n", (unsigned)((u64)c >> 4), b->d, b->v, b->p); } z_er(c); }
typedef struct { u64 k; unsigned n; struct { unsigned f, s, l, z, il, fl; } a[8]; unsigned nc, c[8], r[8], g; } pz_rp; static pz_rp pz_r[128]; static unsigned pz_rn;
static pz_rp *pz_rz(u64 k) { for (unsigned i = 0; i < 128; i++) if (pz_r[i].k == k) return &pz_r[i]; return 0; }
static PFN_vkCreateRenderPass z_crp; static VkResult VKAPI_CALL q_crp(VkDevice d, const VkRenderPassCreateInfo *i, const VkAllocationCallbacks *a, VkRenderPass *m)
{
	VkResult r = z_crp(d, i, a, m); if (r || !pz()) return r; pz_rp *q = &pz_r[pz_rn++ & 127]; *q = (pz_rp){ 0 }; q->k = (u64)*m; q->n = i->attachmentCount > 8 ? 8 : i->attachmentCount;
	for (unsigned k = 0; k < q->n; k++) { q->a[k].f = i->pAttachments[k].format; q->a[k].s = i->pAttachments[k].samples; q->a[k].l = i->pAttachments[k].loadOp; q->a[k].z = i->pAttachments[k].storeOp; q->a[k].il = i->pAttachments[k].initialLayout; q->a[k].fl = i->pAttachments[k].finalLayout; }
	const VkSubpassDescription *p = i->pSubpasses; q->nc = p->colorAttachmentCount > 8 ? 8 : p->colorAttachmentCount; q->g = p->pDepthStencilAttachment ? p->pDepthStencilAttachment->attachment : 99;
	for (unsigned k = 0; k < q->nc; k++) { q->c[k] = p->pColorAttachments[k].attachment; q->r[k] = p->pResolveAttachments ? p->pResolveAttachments[k].attachment : 99; }
	return r;
}
static PFN_vkCreateRenderPass2 z_crp2; static VkResult VKAPI_CALL q_crp2(VkDevice d, const VkRenderPassCreateInfo2 *i, const VkAllocationCallbacks *a, VkRenderPass *m)
{
	VkResult r = z_crp2(d, i, a, m); if (r || !pz()) return r; pz_rp *q = &pz_r[pz_rn++ & 127]; *q = (pz_rp){ 0 }; q->k = (u64)*m; q->n = i->attachmentCount > 8 ? 8 : i->attachmentCount;
	for (unsigned k = 0; k < q->n; k++) { q->a[k].f = i->pAttachments[k].format; q->a[k].s = i->pAttachments[k].samples; q->a[k].l = i->pAttachments[k].loadOp; q->a[k].z = i->pAttachments[k].storeOp; q->a[k].il = i->pAttachments[k].initialLayout; q->a[k].fl = i->pAttachments[k].finalLayout; }
	const VkSubpassDescription2 *p = i->pSubpasses; q->nc = p->colorAttachmentCount > 8 ? 8 : p->colorAttachmentCount; q->g = p->pDepthStencilAttachment ? p->pDepthStencilAttachment->attachment : 99;
	for (unsigned k = 0; k < q->nc; k++) { q->c[k] = p->pColorAttachments[k].attachment; q->r[k] = p->pResolveAttachments ? p->pResolveAttachments[k].attachment : 99; }
	return r;
}
typedef struct { u64 k, v[8]; unsigned n; } pz_f; static pz_f pz_ft[512]; static unsigned pz_fn;
static PFN_vkCreateFramebuffer z_cf; static VkResult VKAPI_CALL q_cf(VkDevice d, const VkFramebufferCreateInfo *i, const VkAllocationCallbacks *a, VkFramebuffer *m)
{
	VkResult r = z_cf(d, i, a, m); if (r) PZ("FRAMEBUFFER ODMOWA %d\n", r); if (r || !pz()) return r; pz_f *q = &pz_ft[pz_fn++ & 511]; q->k = (u64)*m; q->n = i->attachmentCount > 8 ? 8 : i->attachmentCount;
	for (unsigned k = 0; k < q->n; k++) q->v[k] = i->flags & 1 ? 0 : (u64)i->pAttachments[k]; return r;
}
static void pz_rpz(VkCommandBuffer c, const VkRenderPassBeginInfo *i)
{
	if (!pz()) return; pz_b *b = pz_bz(c); b->d = b->v = b->p = 0; pz_rp *q = pz_rz((u64)i->renderPass); pz_f *f = 0; for (unsigned k = 0; k < 512; k++) if (pz_ft[(pz_fn - 1 - k) & 511].k == (u64)i->framebuffer) { f = &pz_ft[(pz_fn - 1 - k) & 511]; break; }
	PZ("PRZEBIEG %x %ux%u\n", (unsigned)((u64)c >> 4), i->renderArea.extent.width, i->renderArea.extent.height); if (!q) return;
	for (unsigned k = 0; k < q->n; k++) { char rola[24] = "?"; for (unsigned j = 0; j < q->nc; j++) { if (q->c[j] == k) snprintf(rola, sizeof(rola), "kolor%u", j); if (q->r[j] == k) snprintf(rola, sizeof(rola), "wynik%u", j); } if (q->g == k) snprintf(rola, sizeof(rola), "glebia");
		pz_o o = f ? pz_zn(f->v[k]) : (pz_o){ 0 }; const float *z = k < i->clearValueCount ? i->pClearValues[k].color.float32 : (float[4]){ 0 };
		PZ("   %s %x fmt %u %ux%u s%u u%x lin%u L%u S%u uklad %u->%u czysc %.2f %.2f %.2f %.2f\n", rola, o.z >> 4, q->a[k].f, o.w, o.h, q->a[k].s, o.u, o.z & 1, q->a[k].l, q->a[k].z, q->a[k].il, q->a[k].fl, (double)z[0], (double)z[1], (double)z[2], (double)z[3]); }
}
static PFN_vkCmdBeginRenderPass z_rp; static void VKAPI_CALL q_rp(VkCommandBuffer c, const VkRenderPassBeginInfo *i, VkSubpassContents s) { pz_rpz(c, i); z_rp(c, i, s); }
static PFN_vkCmdBeginRenderPass2 z_rp2; static void VKAPI_CALL q_rp2(VkCommandBuffer c, const VkRenderPassBeginInfo *i, const VkSubpassBeginInfo *s) { pz_rpz(c, i); z_rp2(c, i, s); }
static PFN_vkCmdEndRenderPass z_erp; static void VKAPI_CALL q_erp(VkCommandBuffer c) { if (pz()) { pz_b *b = pz_bz(c); PZ("   KONIEC %x rysowan %u, wierzcholkow %u, potokow %u\n", (unsigned)((u64)c >> 4), b->d, b->v, b->p); } z_erp(c); }
static PFN_vkCmdEndRenderPass2 z_erp2; static void VKAPI_CALL q_erp2(VkCommandBuffer c, const VkSubpassEndInfo *i) { if (pz()) { pz_b *b = pz_bz(c); PZ("   KONIEC %x rysowan %u, wierzcholkow %u, potokow %u\n", (unsigned)((u64)c >> 4), b->d, b->v, b->p); } z_erp2(c, i); }
static PFN_vkCmdCopyImage z_ki; static void VKAPI_CALL q_ki(VkCommandBuffer c, VkImage a, VkImageLayout l, VkImage b, VkImageLayout m, uint32_t n, const VkImageCopy *r) { pz_o x = pz_zn((u64)a), y = pz_zn((u64)b); PZ("KOPIA %x fmt %u %ux%u -> %x fmt %u %ux%u\n", (unsigned)((u64)a >> 4) & 0xfffffff, x.f, x.w, x.h, (unsigned)((u64)b >> 4) & 0xfffffff, y.f, y.w, y.h); z_ki(c, a, l, b, m, n, r); }
static PFN_vkCmdBlitImage z_kb; static void VKAPI_CALL q_kb(VkCommandBuffer c, VkImage a, VkImageLayout l, VkImage b, VkImageLayout m, uint32_t n, const VkImageBlit *r, VkFilter f) { pz_o x = pz_zn((u64)a), y = pz_zn((u64)b); PZ("BLIT fmt %u %ux%u -> fmt %u %ux%u\n", x.f, x.w, x.h, y.f, y.w, y.h); z_kb(c, a, l, b, m, n, r, f); }
static PFN_vkCmdDispatch z_dp; static void VKAPI_CALL q_dp(VkCommandBuffer c, uint32_t x, uint32_t y, uint32_t z) { PZ("OBLICZENIA %u %u %u\n", x, y, z); z_dp(c, x, y, z); }
typedef struct { u64 k; unsigned h, n; } pz_sh; static pz_sh pz_m[4096], pz_pp[4096]; static unsigned pz_mn, pz_ppn;
static unsigned pz_szukaj(pz_sh *t, unsigned n, u64 k, unsigned *r) { for (unsigned i = 1; i <= 4096; i++) { pz_sh *o = &t[(n - i) & 4095]; if (o->k == k) { if (r) *r = o->n; return o->h; } } return 0; }
static PFN_vkCreateShaderModule z_sm; static VkResult VKAPI_CALL q_sm(VkDevice d, const VkShaderModuleCreateInfo *i, const VkAllocationCallbacks *a, VkShaderModule *m)
{ VkResult r = z_sm(d, i, a, m); if (!r) { unsigned h = 2166136261u; for (ul k = 0; k < i->codeSize / 4; k++) h = (h ^ i->pCode[k]) * 16777619u; pz_m[__atomic_fetch_add(&pz_mn, 1, __ATOMIC_RELAXED) & 4095] = (pz_sh){ (u64)*m, h, (unsigned)i->codeSize }; } return r; }
static __thread unsigned pz_fs, pz_fr; static __thread VkRect2D pz_nc;
static PFN_vkCmdSetScissor z_sc; static void VKAPI_CALL q_sc(VkCommandBuffer c, uint32_t f, uint32_t n, const VkRect2D *r) { if (n) pz_nc = r[0]; z_sc(c, f, n, r); }
#define PZD(v, n) PZ("     r %u x%u wyc %dx%d+%d+%d fs %08x/%u\n", v, n, pz_nc.extent.width, pz_nc.extent.height, pz_nc.offset.x, pz_nc.offset.y, pz_fs, pz_fr)
static PFN_vkCmdDraw z_d; static void VKAPI_CALL q_d(VkCommandBuffer c, uint32_t v, uint32_t n, uint32_t f, uint32_t g) { if (pz()) { pz_b *b = pz_bz(c); b->d++; b->v += v * n; } PZD(v, n); z_d(c, v, n, f, g); }
static PFN_vkCmdDrawIndexed z_di; static void VKAPI_CALL q_di(VkCommandBuffer c, uint32_t v, uint32_t n, uint32_t f, int32_t o, uint32_t g) { if (pz()) { pz_b *b = pz_bz(c); b->d++; b->v += v * n; } PZD(v, n); z_di(c, v, n, f, o, g); }
static PFN_vkCmdDrawIndexedIndirect z_dii; static void VKAPI_CALL q_dii(VkCommandBuffer c, VkBuffer u, VkDeviceSize o, uint32_t n, uint32_t s) { if (pz()) { pz_bz(c)->d++; } PZD(0, 0); z_dii(c, u, o, n, s); }
static PFN_vkCmdDrawIndirect z_dn; static void VKAPI_CALL q_dn(VkCommandBuffer c, VkBuffer u, VkDeviceSize o, uint32_t n, uint32_t s) { if (pz()) { pz_bz(c)->d++; } z_dn(c, u, o, n, s); }
static PFN_vkCmdBindPipeline z_bp; static void VKAPI_CALL q_bp(VkCommandBuffer c, VkPipelineBindPoint q, VkPipeline p) { if (pz() && !q) { pz_bz(c)->p++; pz_fs = pz_szukaj(pz_pp, pz_ppn, (u64)p, &pz_fr); } z_bp(c, q, p); }
static PFN_vkQueueSubmit z_qs; static VkResult VKAPI_CALL q_qs(VkQueue q, uint32_t n, const VkSubmitInfo *s, VkFence f) { VkResult r = z_qs(q, n, s, f);
#ifdef PZ_CHWILA
	pz_pisz = !access("/private/var/local/pz-teraz", 0);
#endif
	PZ("ZGLOSZENIE %u -> %d\n", n, r); return r; }
static PFN_vkCreateGraphicsPipelines z_gp; static VkResult VKAPI_CALL q_gp(VkDevice d, VkPipelineCache pc, uint32_t n, const VkGraphicsPipelineCreateInfo *ci, const VkAllocationCallbacks *a, VkPipeline *p) { VkResult r = z_gp(d, pc, n, ci, a, p); PZ("POTOK %u -> %d\n", n, r); for (uint32_t k = 0; !r && k < n; k++) for (uint32_t j = 0; j < ci[k].stageCount; j++) if (ci[k].pStages[j].stage == VK_SHADER_STAGE_FRAGMENT_BIT) { pz_sh o = { (u64)p[k], 0, 0 }; o.h = pz_szukaj(pz_m, pz_mn, (u64)ci[k].pStages[j].module, &o.n); pz_pp[__atomic_fetch_add(&pz_ppn, 1, __ATOMIC_RELAXED) & 4095] = o; } return r; }
#define H(nazwa, z, q) if (!strcmp(n, nazwa) || !strcmp(n, nazwa "KHR")) { z = (typeof(z))f; return (PFN_vkVoidFunction)q; }
static PFN_vkVoidFunction pz_podmien(const char *n, PFN_vkVoidFunction f)
{
	if (!f || !pz()) return f;
	H("vkCreateImage", z_ci, q_ci) H("vkCreateImageView", z_cv, q_cv) H("vkCmdBeginRendering", z_br, q_br) H("vkCmdEndRendering", z_er, q_er) H("vkCmdBeginRenderPass", z_rp, q_rp) H("vkCmdBeginRenderPass2", z_rp2, q_rp2) H("vkCmdEndRenderPass", z_erp, q_erp) H("vkCmdEndRenderPass2", z_erp2, q_erp2) H("vkCreateRenderPass", z_crp, q_crp) H("vkCreateRenderPass2", z_crp2, q_crp2) H("vkCreateFramebuffer", z_cf, q_cf)
	H("vkCreateShaderModule", z_sm, q_sm) H("vkCmdSetScissor", z_sc, q_sc) H("vkCmdCopyImage", z_ki, q_ki) H("vkCmdBlitImage", z_kb, q_kb) H("vkCmdDispatch", z_dp, q_dp) H("vkCmdDraw", z_d, q_d) H("vkCmdDrawIndexed", z_di, q_di)
	H("vkCmdDrawIndexedIndirect", z_dii, q_dii) H("vkCmdDrawIndirect", z_dn, q_dn) H("vkCmdBindPipeline", z_bp, q_bp) H("vkQueueSubmit", z_qs, q_qs) H("vkCreateGraphicsPipelines", z_gp, q_gp)
	return f;
}
