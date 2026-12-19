/* Extra feature experiment: x = rooms running (1..8), y = time to stop all rooms (ms).
 * Each room = 2 processes (like match_worker + pickup_spawner) in their own process group.
 * "killpg": one killpg per room.  "kill": one kill per process.  Median of 15 runs. CSV on stdout. */
#define _GNU_SOURCE
#include "room_control.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAXR 8
static pid_t leader[MAXR], member[MAXR];

static void start_rooms(int n)
{
    for (int i = 0; i < n; i++) {
        leader[i] = fork();
        if (leader[i] == 0) { setpgid(0, 0); execlp("sleep", "sleep", "60", (char *)NULL); _exit(127); }
        member[i] = fork();
        if (member[i] == 0) { setpgid(0, leader[i]); execlp("sleep", "sleep", "60", (char *)NULL); _exit(127); }
        rc_join_group(leader[i], leader[i]); rc_join_group(member[i], leader[i]);
    }
    usleep(50000);      /* let them start */
}

static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static int cmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

static double stop_all(int n, int group)
{
    double t0 = now_ms();
    for (int i = 0; i < n; i++) {
        if (group) rc_end(leader[i]);
        else { kill(leader[i], SIGTERM); kill(member[i], SIGTERM); }
    }
    for (int i = 0; i < n; i++) { waitpid(leader[i], NULL, 0); waitpid(member[i], NULL, 0); }
    return now_ms() - t0;
}

int main(void)
{
    printf("rooms,killpg_ms,kill_ms\n");
    for (int n = 1; n <= MAXR; n++) {
        double res[2][15];
        for (int run = 0; run < 15; run++)
            for (int g = 0; g < 2; g++) { start_rooms(n); res[g][run] = stop_all(n, g); }
        qsort(res[0], 15, sizeof(double), cmp); qsort(res[1], 15, sizeof(double), cmp);
        printf("%d,%.3f,%.3f\n", n, res[1][7], res[0][7]);
    }
    return 0;
}
