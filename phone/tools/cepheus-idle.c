/*
 * Stands in for a Mach service whose daemon cannot run here (lskdd, FairPlay streaming keys): the real one dies at start and is
 * restarted every second. This one takes each request and throws it away; destroying it tells the caller at once that there is
 * no answer, so the caller goes on without protected content instead of waiting for ever.
 */
#include <stdint.h>
typedef uint32_t port_t;
typedef struct { uint32_t bits, size; port_t remote, local, voucher; int32_t id; } head_t;
extern port_t bootstrap_port;
int bootstrap_check_in(port_t, const char *, port_t *);
int mach_msg(head_t *, int32_t, uint32_t, uint32_t, port_t, uint32_t, port_t);
void mach_msg_destroy(head_t *);
unsigned sleep(unsigned);
static union { head_t h; uint8_t b[65536]; } m;

int main(void)
{
	port_t p = 0;
	if (bootstrap_check_in(bootstrap_port, "com.apple.lskdd", &p))
		for (;;) sleep(3600);
	for (;;) {
		int r = mach_msg(&m.h, 2 /* MACH_RCV_MSG */, 0, sizeof(m), p, 0, 0);
		if (r) { sleep(1); continue; }
		mach_msg_destroy(&m.h);	/* also releases the reply right: the caller gets a "send once" notice */
	}
}
