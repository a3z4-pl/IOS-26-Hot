/*
 * limit PID MB        set a process's memory limit (active and inactive, not fatal), print the result
 * limit PID           print it
 * limit MB PROGRAM... set our own limit and exec PROGRAM (for launchd jobs; launchd gives daemons 64 MB)
 */
#include <stdint.h>
#include <stddef.h>
int printf(const char *, ...); int atoi(const char *); int getpid(void); int execv(const char *, char *const *);
int memorystatus_control(uint32_t, int32_t, uint32_t, void *, size_t);
struct ml { int32_t active; uint32_t aattr; int32_t inactive; uint32_t iattr; };

static int show(int pid)
{
	struct ml g = { 0 };
	int r = memorystatus_control(8, pid, 0, &g, sizeof(g));
	printf("pid %d: %d, limit %d/%d MB attr %u/%u\n", pid, r, g.active, g.inactive, g.aattr, g.iattr);
	return r < 0;
}
static int set(int pid, int mb)
{
	struct ml m = { mb, 0, mb, 0 };
	return memorystatus_control(7, pid, 0, &m, sizeof(m));
}
int main(int c, char **v)
{
	if (c == 2) return show(atoi(v[1]));
	if (c < 3) return 2;
	if (v[2][0] == '/') { int mb = atoi(v[1]); if (mb < 64) return 2; (void)set(getpid(), mb); execv(v[2], v + 2); return 1; }
	int pid = atoi(v[1]), mb = atoi(v[2]);
	if (pid < 2 || mb < 64) return 2;
	printf("set -> %d\n", set(pid, mb));
	return show(pid);
}
