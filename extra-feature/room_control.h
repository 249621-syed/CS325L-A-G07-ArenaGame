/* Extra feature: Room Control with Process Groups. */
#ifndef ROOM_CONTROL_H
#define ROOM_CONTROL_H
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
int rc_join_group(pid_t pid, pid_t leader);  /* put pid in the group led by leader (leader==pid makes a new group) */
int rc_pause(pid_t pgid);                     /* killpg SIGSTOP */
int rc_resume(pid_t pgid);                    /* killpg SIGCONT */
int rc_end(pid_t pgid);                       /* killpg SIGTERM + SIGCONT so stopped members can die */
#ifdef __cplusplus
}
#endif
#endif
