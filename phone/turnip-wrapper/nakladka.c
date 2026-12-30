/*
 * Nakładka na Turnipa (Vulkan): leży w HotMetal2.bundle jako libvulkan_freedreno.dylib, a prawdziwy sterownik obok jako
 * libturnip.dylib. Przepuszcza wszystko, tylko kod shaderów odchudza po drodze (popraw.h).
 * Wyłącznik: plik /private/var/local/bez-szybkich-shaderow (sprawdzany przy starcie procesu).
 */
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include "popraw.h"
#include "skrot.h"
typedef unsigned long ul;
extern void *dlopen(const char *, int), *dlsym(void *, const char *), *malloc(ul), free(void *), *memcpy(void *, const void *, ul);
extern int strcmp(const char *, const char *), snprintf(char *, ul, const char *, ...), open(const char *, int, ...), close(int), access(const char *, int), getpid(void);
extern long write(int, const void *, ul); extern ul strlen(const char *); extern char *strrchr(const char *, int); extern const char *getprogname(void);
typedef struct { const char *fname; void *fbase; const char *sname; void *saddr; } Dl_info; extern int dladdr(const void *, Dl_info *);
#define EKS __attribute__((visibility("default")))
static PFN_vkGetInstanceProcAddr r_gipa; static PFN_vkGetDeviceProcAddr r_gdpa;
static PFN_vkCreateShaderModule r_mod; static PFN_vkCreateGraphicsPipelines r_gfx; static PFN_vkCreateComputePipelines r_cmp;
static int wlaczone; static unsigned ile, zm; static unsigned long long s_z, s_k, s_d;

static void dziennik(const char *co)
{
	char b[256]; int n = snprintf(b, sizeof(b), "%s %d: %s, shaderow %u, zmienionych %u, zaokraglen %llu, konwersji %llu, denorm %llu\n", getprogname(), getpid(), co, ile, zm, s_z, s_k, s_d);
	int f = open("/private/var/local/szybkie-shadery.log", 0x209, 0666);	/* O_WRONLY | O_APPEND | O_CREAT */
	if (f >= 0) { write(f, b, (ul)n); close(f); }
}
/* poprawiona kopia kodu albo 0, gdy nic do zmiany; zwalnia wołający */
static unsigned *popraw(const unsigned *kod, ul bajtow)
{
	ul n = bajtow / 4;
	if (!wlaczone || !kod || n < 5 || kod[0] != 0x07230203u || kod[3] > 1u << 22) return 0;
	unsigned *w = malloc(bajtow), *def = malloc((ul)kod[3] * 4); struct popraw_wynik r = { 0, 0, 0 }; int k = 0;
	if (w && def) { memcpy(w, kod, bajtow); k = popraw_spirv(w, n, def, kod[3], &r); }
	free(def);
	unsigned i = __atomic_add_fetch(&ile, 1, __ATOMIC_RELAXED);
	if (k) { __atomic_add_fetch(&zm, 1, __ATOMIC_RELAXED); __atomic_add_fetch(&s_z, r.zaokr, __ATOMIC_RELAXED); __atomic_add_fetch(&s_k, r.konw, __ATOMIC_RELAXED); __atomic_add_fetch(&s_d, r.denorm, __ATOMIC_RELAXED); }
	if (i == 1 || i == 20 || i == 100 || i == 400) dziennik("stan");
	if (!k) { free(w); return 0; }
	return w;
}
static VkResult VKAPI_CALL m_mod(VkDevice d, const VkShaderModuleCreateInfo *ci, const VkAllocationCallbacks *a, VkShaderModule *m)
{
	unsigned *w = popraw(ci->pCode, ci->codeSize);
	if (!w) return r_mod(d, ci, a, m);
	VkShaderModuleCreateInfo c = *ci; c.pCode = w; VkResult r = r_mod(d, &c, a, m); free(w); return r;
}
/* kod wpięty wprost w etap potoku (maintenance5): płytka podmiana etapu, gdy moduł jest pierwszy w łańcuchu */
static unsigned *etap(VkPipelineShaderStageCreateInfo *s, VkShaderModuleCreateInfo *ci)
{
	const VkShaderModuleCreateInfo *o = s->pNext;
	if (s->module || !o || o->sType != VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO) return 0;
	unsigned *w = popraw(o->pCode, o->codeSize);
	if (w) { *ci = *o; ci->pCode = w; s->pNext = ci; }
	return w;
}
static VkResult VKAPI_CALL m_gfx(VkDevice d, VkPipelineCache pc, uint32_t n, const VkGraphicsPipelineCreateInfo *ci, const VkAllocationCallbacks *a, VkPipeline *p)
{
	if (n != 1 || !ci->stageCount || ci->stageCount > 5) return r_gfx(d, pc, n, ci, a, p);
	VkGraphicsPipelineCreateInfo c = *ci; VkPipelineShaderStageCreateInfo s[5]; VkShaderModuleCreateInfo m[5]; unsigned *w[5];
	for (unsigned i = 0; i < c.stageCount; i++) { s[i] = ci->pStages[i]; w[i] = etap(&s[i], &m[i]); }
	c.pStages = s; VkResult r = r_gfx(d, pc, 1, &c, a, p);
	for (unsigned i = 0; i < c.stageCount; i++) free(w[i]);
	return r;
}
static VkResult VKAPI_CALL m_cmp(VkDevice d, VkPipelineCache pc, uint32_t n, const VkComputePipelineCreateInfo *ci, const VkAllocationCallbacks *a, VkPipeline *p)
{
	if (n != 1) return r_cmp(d, pc, n, ci, a, p);
	VkComputePipelineCreateInfo c = *ci; VkShaderModuleCreateInfo m; unsigned *w = etap(&c.stage, &m);
	VkResult r = r_cmp(d, pc, 1, &c, a, p); free(w); return r;
}
/*
 * --- powtórne kopie obrazków ---
 * iOS trzyma obrazki (tapeta, podpisy, ikony) w wierszach co 16 bajtów, Adreno czyta obraz liniowy tylko co 64, więc mostek kopiuje
 * je do obrazu przed każdym użyciem, w każdej klatce od nowa. Tu kopia całego obrazu odpada, gdy KOPII ostatnich miało tę samą
 * zawartość (skrót liczony procesorem z pamięci źródła), a obraz nie jest celem rysowania.
 * Obraz zapisany przez shader mostek odsyła do pamięci (vkCmdCopyImageToBuffer): taki wypada na stałe.
 * Przejście z UNDEFINED, inny zapis do obrazu albo nowy obraz zaczyna liczenie od nowa. Czego nakładka nie rozumie, kopiuje się jak dotąd.
 * Wyłącznik: /private/var/local/bez-pomijania-kopii
 */
typedef struct { unsigned v; } zamek; extern void os_unfair_lock_lock(zamek *), os_unfair_lock_unlock(zamek *);
#define KOPII 3
#define DUZY (256u << 10)	/* od tylu bajtów sprawdzanie po ćwiartce */
static int pomijaj; static zamek z_m; static u64 k_ile, k_pom, k_b, k_bp;
enum { PAM, BUF, OBR };
typedef struct wpis { struct wpis *n; u64 k; int rodz; u64 a, b;			/* PAM: a = adres; BUF: a = pamięć, b = przesunięcie */
	unsigned w, h, bpp, faza, razy; u64 skr, cw[4]; } wpis;				/* OBR: rozmiar, bajty na piksel (0 = nie ruszać), ostatnia kopia */
static wpis *kub[4096];
static unsigned gdzie(int r, u64 k) { return (unsigned)((k ^ (u64)r << 60) * 0x9e3779b97f4a7c15ull >> 52); }
static wpis *szukaj(int r, u64 k) { wpis *e = kub[gdzie(r, k)]; while (e && (e->k != k || e->rodz != r)) e = e->n; return e; }	/* pod zamkiem */
static void wstaw(wpis v) { os_unfair_lock_lock(&z_m); wpis *e = szukaj(v.rodz, v.k); if (e) { v.n = e->n; *e = v; } else if ((e = malloc(sizeof(*e)))) { *e = v; wpis **g = &kub[gdzie(v.rodz, v.k)]; e->n = *g; *g = e; } os_unfair_lock_unlock(&z_m); }
static void usun(int r, u64 k) { if (!k) return; os_unfair_lock_lock(&z_m); wpis **g = &kub[gdzie(r, k)], *e; while ((e = *g) && (e->k != k || e->rodz != r)) g = &e->n; if (e) *g = e->n; os_unfair_lock_unlock(&z_m); free(e); }
static void zapomnij(VkImage i) { os_unfair_lock_lock(&z_m); wpis *e = szukaj(OBR, (u64)i); if (e) e->razy = 0; os_unfair_lock_unlock(&z_m); }

static PFN_vkAllocateMemory r_am; static PFN_vkFreeMemory r_fm; static PFN_vkMapMemory r_mm; static PFN_vkMapMemory2KHR r_mm2; static PFN_vkUnmapMemory r_um; static PFN_vkUnmapMemory2KHR r_um2;
static PFN_vkBindBufferMemory r_bbm; static PFN_vkBindBufferMemory2 r_bbm2; static PFN_vkDestroyBuffer r_db; static PFN_vkCreateImage r_ci; static PFN_vkDestroyImage r_dim;
static PFN_vkCmdPipelineBarrier r_pb; static PFN_vkCmdPipelineBarrier2 r_pb2; static PFN_vkCmdCopyBufferToImage r_cbi; static PFN_vkCmdCopyBufferToImage2 r_cbi2;
static PFN_vkCmdCopyImage r_cii; static PFN_vkCmdCopyImage2 r_cii2; static PFN_vkCmdBlitImage r_bl; static PFN_vkCmdBlitImage2 r_bl2; static PFN_vkCmdClearColorImage r_cc;

/* Pamięć iOS podpięta do grafiki: iOS może ją zwolnić, zanim wątek mostu policzy skrót, więc skrót czyta własny widok tych samych stron (PAM: b = długość widoku). */
extern int vm_remap(unsigned, u64 *, u64, u64, int, unsigned, u64, int, int *, int *, int), vm_deallocate(unsigned, ul, ul); extern unsigned mach_task_self_;
static void pam(u64 m, u64 a) { os_unfair_lock_lock(&z_m); wpis *e = szukaj(PAM, m); int widok = e && e->b; os_unfair_lock_unlock(&z_m); if (widok) return; if (a) wstaw((wpis){ .k = m, .rodz = PAM, .a = a }); else usun(PAM, m); }
static VkResult VKAPI_CALL m_am(VkDevice d, const VkMemoryAllocateInfo *i, const VkAllocationCallbacks *a, VkDeviceMemory *m)
{
	VkResult r = r_am(d, i, a, m); if (r) return r;
	for (const VkBaseInStructure *p = i->pNext; p; p = p->pNext) if (p->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT) {
		u64 z = (u64)((const VkImportMemoryHostPointerInfoEXT *)p)->pHostPointer, n = (i->allocationSize + 16383) & ~16383ull, w = 0; int c, x;
		if (!(z & 16383) && !vm_remap(mach_task_self_, &w, n, 0, 1 /* gdziekolwiek */, mach_task_self_, z, 0, &c, &x, 2 /* nie dziedziczyć */)) wstaw((wpis){ .k = (u64)*m, .rodz = PAM, .a = w, .b = n });
	}
	return r;
}
static void VKAPI_CALL m_fm(VkDevice d, VkDeviceMemory m, const VkAllocationCallbacks *a)
{
	os_unfair_lock_lock(&z_m); wpis *e = szukaj(PAM, (u64)m); u64 w = e ? e->a : 0, n = e ? e->b : 0; os_unfair_lock_unlock(&z_m);
	usun(PAM, (u64)m); if (n) vm_deallocate(mach_task_self_, w, n); r_fm(d, m, a);
}
static VkResult VKAPI_CALL m_mm(VkDevice d, VkDeviceMemory m, VkDeviceSize o, VkDeviceSize s, VkMemoryMapFlags f, void **p) { VkResult r = r_mm(d, m, o, s, f, p); if (!r) pam((u64)m, (u64)*p - o); return r; }
static VkResult VKAPI_CALL m_mm2(VkDevice d, const VkMemoryMapInfoKHR *i, void **p) { VkResult r = r_mm2(d, i, p); if (!r) pam((u64)i->memory, (u64)*p - i->offset); return r; }
static void VKAPI_CALL m_um(VkDevice d, VkDeviceMemory m) { pam((u64)m, 0); r_um(d, m); }
static VkResult VKAPI_CALL m_um2(VkDevice d, const VkMemoryUnmapInfoKHR *i) { pam((u64)i->memory, 0); return r_um2(d, i); }
static VkResult VKAPI_CALL m_bbm(VkDevice d, VkBuffer b, VkDeviceMemory m, VkDeviceSize o) { wstaw((wpis){ .k = (u64)b, .rodz = BUF, .a = (u64)m, .b = o }); return r_bbm(d, b, m, o); }
static VkResult VKAPI_CALL m_bbm2(VkDevice d, uint32_t n, const VkBindBufferMemoryInfo *i) { for (unsigned k = 0; k < n; k++) wstaw((wpis){ .k = (u64)i[k].buffer, .rodz = BUF, .a = (u64)i[k].memory, .b = i[k].memoryOffset }); return r_bbm2(d, n, i); }
static void VKAPI_CALL m_db(VkDevice d, VkBuffer b, const VkAllocationCallbacks *a) { usun(BUF, (u64)b); r_db(d, b, a); }
static unsigned bajty(VkFormat f)
{
	switch ((int)f) {
	case VK_FORMAT_R8_UNORM: case VK_FORMAT_A8_UNORM_KHR: return 1;
	case VK_FORMAT_R8G8_UNORM: case VK_FORMAT_R16_SFLOAT: return 2;
	case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_R8G8B8A8_SRGB: case VK_FORMAT_B8G8R8A8_UNORM: case VK_FORMAT_B8G8R8A8_SRGB: case VK_FORMAT_A2B10G10R10_UNORM_PACK32: case VK_FORMAT_A2R10G10B10_UNORM_PACK32: return 4;
	case VK_FORMAT_R16G16B16A16_SFLOAT: case VK_FORMAT_R32G32_UINT: return 8;
	}
	return 0;
}
static VkResult VKAPI_CALL m_ci(VkDevice d, const VkImageCreateInfo *i, const VkAllocationCallbacks *a, VkImage *m)
{
	VkResult r = r_ci(d, i, a, m); if (r) return r;
	int czyt = !(i->usage & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT));
	if (czyt && i->mipLevels == 1 && i->arrayLayers == 1 && i->imageType == VK_IMAGE_TYPE_2D && bajty(i->format)) wstaw((wpis){ .k = (u64)*m, .rodz = OBR, .w = i->extent.width, .h = i->extent.height, .bpp = bajty(i->format) });
	else usun(OBR, (u64)*m);
	return r;
}
static void VKAPI_CALL m_dim(VkDevice d, VkImage i, const VkAllocationCallbacks *a) { usun(OBR, (u64)i); r_dim(d, i, a); }
static void VKAPI_CALL m_pb(VkCommandBuffer c, VkPipelineStageFlags a, VkPipelineStageFlags b, VkDependencyFlags f, uint32_t n, const VkMemoryBarrier *m, uint32_t nb, const VkBufferMemoryBarrier *bb, uint32_t ni, const VkImageMemoryBarrier *i)
{ for (unsigned k = 0; k < ni; k++) if (i[k].oldLayout != i[k].newLayout) zapomnij(i[k].image); r_pb(c, a, b, f, n, m, nb, bb, ni, i); }
static void VKAPI_CALL m_pb2(VkCommandBuffer c, const VkDependencyInfo *q) { for (unsigned k = 0; k < q->imageMemoryBarrierCount; k++) if (q->pImageMemoryBarriers[k].oldLayout != q->pImageMemoryBarriers[k].newLayout) zapomnij(q->pImageMemoryBarriers[k].image); r_pb2(c, q); }
static void VKAPI_CALL m_cii(VkCommandBuffer c, VkImage a, VkImageLayout l, VkImage b, VkImageLayout l2, uint32_t n, const VkImageCopy *r) { zapomnij(b); r_cii(c, a, l, b, l2, n, r); }
static void VKAPI_CALL m_cii2(VkCommandBuffer c, const VkCopyImageInfo2 *i) { zapomnij(i->dstImage); r_cii2(c, i); }
static void VKAPI_CALL m_bl(VkCommandBuffer c, VkImage a, VkImageLayout l, VkImage b, VkImageLayout l2, uint32_t n, const VkImageBlit *r, VkFilter f) { zapomnij(b); r_bl(c, a, l, b, l2, n, r, f); }
static void VKAPI_CALL m_bl2(VkCommandBuffer c, const VkBlitImageInfo2 *i) { zapomnij(i->dstImage); r_bl2(c, i); }
static void VKAPI_CALL m_cc(VkCommandBuffer c, VkImage i, VkImageLayout l, const VkClearColorValue *v, uint32_t n, const VkImageSubresourceRange *r) { zapomnij(i); r_cc(c, i, l, v, n, r); }

static PFN_vkCmdCopyImageToBuffer r_cib; static PFN_vkCmdCopyImageToBuffer2 r_cib2;
static void zapisany(VkImage i) { os_unfair_lock_lock(&z_m); wpis *e = szukaj(OBR, (u64)i); if (e) e->bpp = 0; os_unfair_lock_unlock(&z_m); }
static void VKAPI_CALL m_cib(VkCommandBuffer c, VkImage i, VkImageLayout l, VkBuffer b, uint32_t n, const VkBufferImageCopy *r) { zapisany(i); r_cib(c, i, l, b, n, r); }
static void VKAPI_CALL m_cib2(VkCommandBuffer c, const VkCopyImageToBufferInfo2 *i) { zapisany(i->srcImage); r_cib2(c, i); }

#include "profil.h"
#include "strony.h"
#include "przelacznik.h"
#include "limity.h"
#include "zajete.h"
#include "warstwa.h"
#include "centrum.h"
#include "oddawanie.h"
#include "jasnosc.h"
/*
 * Wątek rysujący backboardd na najszybszy rdzeń (7: 2841 MHz, pozostałe szybkie 2419). Wymaga startu z enable_skstb i jądra, które
 * wpuszcza do kern.sched_thread_bind_cpu zwykłych użytkowników; bez tego nic nie zmienia. Włącznik (domyślnie nie): /private/var/local/rdzen
 */
extern int sysctlbyname(const char *, void *, ul *, void *, ul);
static void rdzen(void)
{
	static int stan = -1; static __thread unsigned moje;
	if (!stan || ++moje != 200) return;			/* 200 kopii z tego samego wątku = to on rysuje */
	if (stan < 0) stan = !strcmp(getprogname(), "backboardd") && !access("/private/var/local/rdzen", 0);
	if (!stan) return;
	int r = 7, e = sysctlbyname("kern.sched_thread_bind_cpu", 0, 0, &r, sizeof(r)); char b[80];
	snprintf(b, sizeof(b), "rdzen 7: %d, errno %d", e, e ? *__error() : 0); dziennik(b);
}
/* wołane przez sterownik Relish (relish/przejscie.c.in) z jego wątku odtwarzającego: tam przez nakładkę nie idzie żadna kopia Vulkana */
__attribute__((visibility("default"))) void mi9_klatka(void) { zaj_start(); wa_start(); for (int k = 0; k < (CZEKANIE ? 64 : 1); k++) profil(); rdzen(); }
#include "rdzen-sb.h"
#include "przerwa.h"
/* 1 = obraz ma już dokładnie tę zawartość */
static int zbedna(VkBuffer b, VkImage i, u64 off, unsigned rl, unsigned rh, VkOffset3D o, VkExtent3D e)
{
	(void)rh; profil(); rdzen(); u64 adr = 0; unsigned bpp = 0;
	os_unfair_lock_lock(&z_m);
	wpis *w = szukaj(OBR, (u64)i), *q, *m;
	if (w && w->bpp && !o.x && !o.y && !o.z && e.width == w->w && e.height == w->h && (q = szukaj(BUF, (u64)b)) && (m = szukaj(PAM, q->a)) && m->a) { adr = m->a + q->b + off; bpp = w->bpp; }
	else if (w) w->razy = 0;
	os_unfair_lock_unlock(&z_m);
	__atomic_add_fetch(&k_ile, 1, __ATOMIC_RELAXED);
	if (!adr) return 0;
	if (!rl) rl = e.width;
	const unsigned char *p = (const unsigned char *)adr; ul wiersz = (ul)rl * bpp, n = wiersz * (e.height - 1) + (ul)e.width * bpp, spr = n; int z = 0;
	if (n >= DUZY) {
		os_unfair_lock_lock(&z_m); unsigned f = 4; u64 cw = 0; if ((w = szukaj(OBR, (u64)i)) && w->razy >= KOPII && w->skr == rl) { f = w->faza++ & 3; cw = w->cw[f]; } os_unfair_lock_unlock(&z_m);
		if (f < 4 && skrot4(p, wiersz, e.height, e.width * bpp, f) == cw) { z = 1; spr = n / 4; }
		else {									/* nowa zawartość albo jeszcze nie KOPII razy */
			u64 c[4]; for (unsigned k = 0; k < 4; k++) c[k] = skrot4(p, wiersz, e.height, e.width * bpp, k);
			os_unfair_lock_lock(&z_m);
			if ((w = szukaj(OBR, (u64)i))) { int te = w->razy && w->skr == rl && w->cw[0] == c[0] && w->cw[1] == c[1] && w->cw[2] == c[2] && w->cw[3] == c[3];
				if (te) w->razy++; else { w->razy = 1; w->skr = rl; memcpy(w->cw, c, sizeof(c)); } }
			os_unfair_lock_unlock(&z_m);
		}
	} else {
		u64 s = skrot(p, n) ^ rl;
		os_unfair_lock_lock(&z_m);
		if ((w = szukaj(OBR, (u64)i))) { if (w->razy && w->skr == s) { if (w->razy >= KOPII) z = 1; else w->razy++; } else { w->skr = s; w->razy = 1; } }
		os_unfair_lock_unlock(&z_m);
	}
	__atomic_add_fetch(&k_b, spr, __ATOMIC_RELAXED);
	if (z) { __atomic_add_fetch(&k_pom, 1, __ATOMIC_RELAXED); __atomic_add_fetch(&k_bp, n, __ATOMIC_RELAXED); }
	return z;
}
static void licznik(void)
{
	u64 i = k_ile; static u64 nast = 1000; if (i < nast) return;
	nast = i + 4000; char b[200]; int n = snprintf(b, sizeof(b), "%s %d: kopii %llu, pominietych %llu; MB sprawdzonych %llu, oszczedzonych %llu\n", getprogname(), getpid(), i, k_pom, k_b >> 20, k_bp >> 20);
	int f = open("/private/var/local/szybkie-shadery.log", 0x209, 0666); if (f >= 0) { write(f, b, (ul)n); close(f); }
}
static void VKAPI_CALL m_cbi(VkCommandBuffer c, VkBuffer b, VkImage i, VkImageLayout l, uint32_t n, const VkBufferImageCopy *r)
{
	if (n != 1) zapomnij(i);
	else if (zbedna(b, i, r->bufferOffset, r->bufferRowLength, r->bufferImageHeight, r->imageOffset, r->imageExtent)) return;
	licznik(); r_cbi(c, b, i, l, n, r);
}
static void VKAPI_CALL m_cbi2(VkCommandBuffer c, const VkCopyBufferToImageInfo2 *q)
{
	const VkBufferImageCopy2 *r = q->pRegions;
	if (q->regionCount != 1) zapomnij(q->dstImage);
	else if (zbedna(q->srcBuffer, q->dstImage, r->bufferOffset, r->bufferRowLength, r->bufferImageHeight, r->imageOffset, r->imageExtent)) return;
	licznik(); r_cbi2(c, q);
}
#include "sledz.h"
#define P(nazwa, r, m) if (!strcmp(n, nazwa)) { r = (typeof(r))f; return (PFN_vkVoidFunction)m; }
#define P2(nazwa, kon, r, m) P(nazwa, r, m) P(nazwa kon, r, m)
static PFN_vkVoidFunction podmien(const char *n, PFN_vkVoidFunction f)
{
	if (!f) return f;
	zaj_start(); wa_start();
	if (pomijaj) {
		P("vkAllocateMemory", r_am, m_am) P("vkFreeMemory", r_fm, m_fm) P("vkMapMemory", r_mm, m_mm) P2("vkMapMemory2", "KHR", r_mm2, m_mm2) P("vkUnmapMemory", r_um, m_um) P2("vkUnmapMemory2", "KHR", r_um2, m_um2)
		P("vkBindBufferMemory", r_bbm, m_bbm) P2("vkBindBufferMemory2", "KHR", r_bbm2, m_bbm2) P("vkDestroyBuffer", r_db, m_db) P("vkCreateImage", r_ci, m_ci) P("vkDestroyImage", r_dim, m_dim)
		P("vkCmdPipelineBarrier", r_pb, m_pb) P2("vkCmdPipelineBarrier2", "KHR", r_pb2, m_pb2) P("vkCmdCopyBufferToImage", r_cbi, m_cbi) P2("vkCmdCopyBufferToImage2", "KHR", r_cbi2, m_cbi2)
		P("vkCmdCopyImageToBuffer", r_cib, m_cib) P2("vkCmdCopyImageToBuffer2", "KHR", r_cib2, m_cib2)
		P("vkCmdCopyImage", r_cii, m_cii) P2("vkCmdCopyImage2", "KHR", r_cii2, m_cii2) P("vkCmdBlitImage", r_bl, m_bl) P2("vkCmdBlitImage2", "KHR", r_bl2, m_bl2) P("vkCmdClearColorImage", r_cc, m_cc)
	}
	SLEDZ
	if (!wlaczone) return f;
	if (!strcmp(n, "vkCreateShaderModule")) { r_mod = (PFN_vkCreateShaderModule)f; return (PFN_vkVoidFunction)m_mod; }
	if (!strcmp(n, "vkCreateGraphicsPipelines")) { r_gfx = (PFN_vkCreateGraphicsPipelines)f; return (PFN_vkVoidFunction)m_gfx; }
	if (!strcmp(n, "vkCreateComputePipelines")) { r_cmp = (PFN_vkCreateComputePipelines)f; return (PFN_vkVoidFunction)m_cmp; }
	return f;
}
static PFN_vkVoidFunction VKAPI_CALL m_gdpa(VkDevice d, const char *n)
{
	if (!strcmp(n, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)m_gdpa;
	return podmien(n, r_gdpa(d, n));
}
static void wczytaj(void)
{
	Dl_info i; char p[1024];
	if (r_gipa || !dladdr((void *)wczytaj, &i)) return;
	ul n = strlen(i.fname); if (n > 900) return;
	memcpy(p, i.fname, n + 1); char *k = strrchr(p, '/'); if (!k) return;
	memcpy(k + 1, "libturnip.dylib", 16);
	void *h = dlopen(p, 2 | 4);						/* RTLD_NOW | RTLD_LOCAL */
	wlaczone = access("/private/var/local/bez-szybkich-shaderow", 0) != 0;
	pomijaj = access("/private/var/local/bez-pomijania-kopii", 0) != 0;
	if (h) r_gipa = (PFN_vkGetInstanceProcAddr)dlsym(h, "vkGetInstanceProcAddr");
	if (!r_gipa) dziennik("BRAK libturnip.dylib");
}
EKS PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance in, const char *n)
{
	wczytaj();
	if (!r_gipa) return 0;
	if (!strcmp(n, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
	PFN_vkVoidFunction f = r_gipa(in, n);
	if (f && !strcmp(n, "vkGetDeviceProcAddr")) { r_gdpa = (PFN_vkGetDeviceProcAddr)f; return (PFN_vkVoidFunction)m_gdpa; }
	return podmien(n, f);
}
EKS PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance in, const char *n) { return vkGetInstanceProcAddr(in, n); }
