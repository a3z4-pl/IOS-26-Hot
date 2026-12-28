/* Stand-in for daemons this hardware cannot run (DeviceAccess, Bluetooth, see tools/sweet-root-tweaks.py).
 *
 * Every message that expects an answer gets an empty one. It used to sleep in pause(): launchd then queued the
 * messages for it, and whoever asked synchronously waited forever. On the Mi 9 chronod hung that way in
 * +[DASession getDevicesWithFlags:session:error:], and SpringBoard's main thread hung on chronod (2026-12-28).
 *
 * Installed as the BlastDoor XPC services too: there it only idles, as before (no crash and respawn every 10 s).
 * The service names are launchd's MachServices of the job org.iosonpixel.idlexpc. No SDK is needed to build it.
 */
#define PEER_IS_CONNECTION(o) (xpc_get_type(o) == &_xpc_type_connection)
typedef void *xpc_object_t;
struct xpc_type;
extern const struct xpc_type _xpc_type_connection, _xpc_type_dictionary;
typedef void (^handler_t)(xpc_object_t);
extern const struct xpc_type *xpc_get_type(xpc_object_t);
extern xpc_object_t xpc_connection_create_mach_service(const char *, void *, unsigned long long);
extern void xpc_connection_set_event_handler(xpc_object_t, handler_t);
extern void xpc_connection_resume(xpc_object_t);
extern void xpc_connection_send_message(xpc_object_t, xpc_object_t);
extern xpc_object_t xpc_dictionary_create_reply(xpc_object_t);
extern xpc_object_t xpc_dictionary_get_remote_connection(xpc_object_t);
extern void xpc_release(xpc_object_t);
extern char *getenv(const char *);
extern char *strstr(const char *, const char *);
extern void dispatch_main(void) __attribute__((noreturn));

#define LISTENER 1ULL   /* XPC_CONNECTION_MACH_SERVICE_LISTENER */

static const char *const services[] = {
	"com.apple.BTAudioHALPlugin.xpc", "com.apple.DeviceAccess.xpc", "com.apple.bluetooth.xpc",
};

int
main(void)
{
	const char *me = getenv("XPC_SERVICE_NAME");
	if (me && strstr(me, "BlastDoor")) {
		dispatch_main();
	}
	for (unsigned i = 0; i < sizeof(services) / sizeof(services[0]); i++) {
		xpc_object_t l = xpc_connection_create_mach_service(services[i], 0, LISTENER);
		if (!l) {
			continue;
		}
		xpc_connection_set_event_handler(l, ^(xpc_object_t peer) {
			if (!PEER_IS_CONNECTION(peer)) {
				return;                 /* an error: the name is not ours */
			}
			xpc_connection_set_event_handler(peer, ^(xpc_object_t msg) {
				if (xpc_get_type(msg) != &_xpc_type_dictionary) {
					return;
				}
				xpc_object_t reply = xpc_dictionary_create_reply(msg);
				if (reply) {
					xpc_connection_send_message(xpc_dictionary_get_remote_connection(msg), reply);
					xpc_release(reply);
				}
			});
			xpc_connection_resume(peer);
		});
		xpc_connection_resume(l);
	}
	dispatch_main();
}
