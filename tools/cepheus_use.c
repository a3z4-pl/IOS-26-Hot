/*
 * IOSurface use counts. IOSurface.framework calls traps 0 and 1 of the surface client when a process starts and stops
 * using a surface (its count per category goes from 0 to 1 and back), and IOSurfaceIsInUse() reads the sum over all
 * processes from the surface's shared page at +0x18. The ready-made kernel's traps do nothing, so every surface looked
 * free: CVPixelBufferPool gave the same one out twice, and Photos showed one picture in several tiles of its grid.
 *
 * Here the sum is kept. What a client has added is noted in its SweetSurfaceRef (+44, padding behind the count, zero
 * at the start) and taken back when that goes, so a process that dies leaves nothing behind. The two traps of a pair
 * may arrive in the wrong order from two threads, so the notes are signed and only their sum counts.
 *
 * cepuse=0: off, as before. Trap 15 (mode, 1 on, 0 off) switches on a running phone; restart the interface after it.
 *
 * Offsets checked against SweetSurface.cpp and by inject-touch.py: client: fLock +224; ref: surface +16, notes +44;
 * surface: state page descriptor +872.
 */
struct use_ref { uint8_t head[16]; uint8_t *surface; void *data, *state; uint32_t count; int8_t added[2]; };
_Static_assert(offsetof(struct use_ref, added) == 44, "SweetSurfaceRef");
typedef struct _IOLock_ IOLock;
void IOLockLock(IOLock *); void IOLockUnlock(IOLock *);
struct use_ref *use_find(void *client, uint32_t id, unsigned *index) __asm("__ZN23IOSurfaceRootUserClient7findRefEjPj");
void *use_bytes(void *descriptor) __asm("__ZN24IOBufferMemoryDescriptor14getBytesNoCopyEv");
void use_ref_free(struct use_ref *) __asm("__ZN15SweetSurfaceRef4freeEv");
static uint32_t use_off;

static void
use_add(struct use_ref *ref, int64_t by)
{
	uint8_t *page = use_bytes(*(void **)(ref->surface + 872));
	if (use_off) {
		__atomic_store_n((int64_t *)(page + 0x18), 0, __ATOMIC_RELAXED);
	} else {
		__atomic_fetch_add((int64_t *)(page + 0x18), by, __ATOMIC_ACQ_REL);
	}
}

static int
use_change(uint8_t *client, uintptr_t id, uintptr_t category, int by)
{
	IOLock *lock = *(IOLock **)(client + 224);
	if (category > 1) {
		return 0;       /* the framework only logs errors, and got 0 for everything so far */
	}
	IOLockLock(lock);
	struct use_ref *ref = use_find(client, (uint32_t)id, NULL);
	if (ref != NULL) {
		ref->added[category] += by;
		use_add(ref, by);
	}
	IOLockUnlock(lock);
	return 0;
}

int cepheus_use_inc(uint8_t *client, uintptr_t id, uintptr_t category) { return use_change(client, id, category, 1); }
int cepheus_use_dec(uint8_t *client, uintptr_t id, uintptr_t category) { return use_change(client, id, category, -1); }

/* In place of SweetSurfaceRef::free() in its vtable; nobody else has the ref any more. */
void
cepheus_use_ref_free(struct use_ref *ref)
{
	int left = ref->added[0] + ref->added[1];
	if (ref->surface != NULL && (left != 0 || use_off)) {
		use_add(ref, -left);
	}
	ref->added[0] = ref->added[1] = 0;
	use_ref_free(ref);
}

int
cepheus_use_mode(__unused void *client, uintptr_t on)
{
	use_off = !on;
	printf("cepheus: surface use counts %s\n", on ? "on" : "off");
	return 0;
}

static void
cepheus_use_init(void)
{
	uint32_t on = 1;
	PE_parse_boot_argn("cepuse", &on, sizeof(on));
	use_off = !on;
}
