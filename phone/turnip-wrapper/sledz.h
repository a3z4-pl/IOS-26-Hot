/*
 * Oś czasu klatki na żądanie: plik /private/var/local/sledz-start włącza zapis SLADOW zdarzeń (czas ns, wątek, rodzaj, liczba), wynik w sledz.bin.
 * b = początek nagrywania bufora, p = początek przebiegu, s/S = zgłoszenie (przed/po), w = powrót z udanego czekania na grafikę
 */
#define SLADOW 24000
typedef struct { u64 t; unsigned w; unsigned short r, n; } slad; extern u64 clock_gettime_nsec_np(int);
static slad *sl; static unsigned sl_n; static int sl_stan;
static void zdarzenie(char r, unsigned n)
{
	if (__atomic_load_n(&sl_stan, __ATOMIC_ACQUIRE) != 1) return;
	unsigned i = __atomic_fetch_add(&sl_n, 1, __ATOMIC_RELAXED); if (i >= SLADOW) return;
	u64 ja; __asm__ volatile ("mrs %0, tpidrro_el0" : "=r"(ja)); sl[i] = (slad){ clock_gettime_nsec_np(8), (unsigned)(ja >> 3), (unsigned short)r, (unsigned short)n };
	if (i != SLADOW - 1) return;
	__atomic_store_n(&sl_stan, 0, __ATOMIC_RELEASE); int f = open("/private/var/local/sledz.bin", 0x601, 0666); if (f >= 0) { write(f, sl, sizeof(slad) * (SLADOW - 64)); close(f); }
}
static void sledz_start(void)
{
	static unsigned l; if (sl_stan || (__atomic_fetch_add(&l, 1, __ATOMIC_RELAXED) & 15) || strcmp(getprogname(), "backboardd")) return;
	if (access("/private/var/local/sledz-start", 0) || unlink("/private/var/local/sledz-start")) return;
	if (!sl) sl = calloc(SLADOW, sizeof(slad)); if (!sl) return;
	sl_n = 0; __atomic_store_n(&sl_stan, 1, __ATOMIC_RELEASE);
}
static PFN_vkBeginCommandBuffer r_bcb; static VkResult VKAPI_CALL m_bcb(VkCommandBuffer c, const VkCommandBufferBeginInfo *i) { zdarzenie('b', 0); return r_bcb(c, i); }
static PFN_vkCmdBeginRenderPass r_brp; static void VKAPI_CALL m_brp(VkCommandBuffer c, const VkRenderPassBeginInfo *i, VkSubpassContents s) { zdarzenie('p', i->renderArea.extent.width * i->renderArea.extent.height >> 10); r_brp(c, i, s); }
static PFN_vkCmdBeginRenderPass2 r_brp2; static void VKAPI_CALL m_brp2(VkCommandBuffer c, const VkRenderPassBeginInfo *i, const VkSubpassBeginInfo *s) { zdarzenie('p', i->renderArea.extent.width * i->renderArea.extent.height >> 10); r_brp2(c, i, s); }
static PFN_vkCmdBeginRendering r_brg; static void VKAPI_CALL m_brg(VkCommandBuffer c, const VkRenderingInfo *i) { zdarzenie('p', i->renderArea.extent.width * i->renderArea.extent.height >> 10); r_brg(c, i); }
static PFN_vkQueueSubmit r_qs; static VkResult VKAPI_CALL m_qs(VkQueue q, uint32_t n, const VkSubmitInfo *s, VkFence f)
{
	sledz_start(); unsigned k = 0; for (uint32_t i = 0; i < n; i++) k += s[i].commandBufferCount; zdarzenie('s', k); VkResult r = r_qs(q, n, s, f); zdarzenie('S', k); return r;
}
static PFN_vkWaitForFences r_wf; static VkResult VKAPI_CALL m_wf(VkDevice d, uint32_t n, const VkFence *f, VkBool32 a, uint64_t t) { VkResult r = r_wf(d, n, f, a, t); if (r == VK_SUCCESS && t) zdarzenie('w', n); return r; }
static PFN_vkWaitSemaphores r_ws; static VkResult VKAPI_CALL m_ws(VkDevice d, const VkSemaphoreWaitInfo *i, uint64_t t) { VkResult r = r_ws(d, i, t); if (r == VK_SUCCESS) zdarzenie('w', 100); return r; }
#define SLEDZ P("vkBeginCommandBuffer", r_bcb, m_bcb) P("vkCmdBeginRenderPass", r_brp, m_brp) P2("vkCmdBeginRenderPass2", "KHR", r_brp2, m_brp2) P2("vkCmdBeginRendering", "KHR", r_brg, m_brg) P("vkQueueSubmit", r_qs, m_qs) P("vkWaitForFences", r_wf, m_wf) P2("vkWaitSemaphores", "KHR", r_ws, m_ws)
