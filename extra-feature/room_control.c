#include "room_control.h"
#include <signal.h>
#include <unistd.h>

int rc_join_group(pid_t pid, pid_t leader) { return setpgid(pid, leader); }
int rc_pause(pid_t pgid)  { return killpg(pgid, SIGSTOP); }
int rc_resume(pid_t pgid) { return killpg(pgid, SIGCONT); }
int rc_end(pid_t pgid)
{
    int r = killpg(pgid, SIGTERM);
    killpg(pgid, SIGCONT);     /* a stopped process only sees SIGTERM after SIGCONT */
    return r;
}
