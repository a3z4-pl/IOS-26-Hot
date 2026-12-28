/*
 * Xiaomi Mi 9: more memory for the GPU pool (bsd/dev/sweet_gpu.c: 944 MB between 0xc4000000 and 4 GB). iOS 26's live
 * glass needs more: with Control Center open backboardd alone held 581 MB, the pool ran dry and the screen stood still
 * (2026-12-28). XNU's own RAM starts at 4 GB here, so plain RAM below it lies idle: these are "System RAM" in the phone's
 * /proc/iomem under Android's kernel, outside every reserved region of the firmware. All lie below the pool's own
 * ranges, so the free list stays sorted if this runs before the pool's first allocation. gpool_used starts below zero by
 * what is added, which makes sweet_gpu_pool_avail() right (it counts in unsigned arithmetic); only the "peak" lines of
 * the log lose their meaning. gpoolextra=0: none of it.
 */
void sweet_gpu_pool_free(uint64_t pa, uint64_t bytes);

static void
cepheus_pool_init(void)
{
	static const struct { uint64_t pa, end; } ram[] = {
		{ 0x09f800000ULL, 0x0a4c00000ULL },     /* 84 MB */
		{ 0x0a8800000ULL, 0x0af000000ULL },     /* 104 MB */
		{ 0x0b0000000ULL, 0x0bcc00000ULL },     /* 204 MB */
	};
	uint32_t on = 1;

	PE_parse_boot_argn("gpoolextra", &on, sizeof(on));
	for (unsigned i = 0; on && i < sizeof(ram) / sizeof(ram[0]); i++) {
		sweet_gpu_pool_free(ram[i].pa, ram[i].end - ram[i].pa);
	}
	printf("cepheus: %s MB of RAM added to the GPU pool\n", on ? "392" : "no");
}
