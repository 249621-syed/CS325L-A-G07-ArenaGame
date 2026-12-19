/* g7_client <player id> [seconds] : a bot player without the Qt window.
 * Prints one line per second. Prints "Server lost" and exits when the server closes the state FIFO. */
#include "client.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stop;
static void on_int(int s) { (void)s; stop = 1; }

int main(int argc, char **argv)
{
    int id = argc > 1 ? atoi(argv[1]) : 0;
    int secs = argc > 2 ? atoi(argv[2]) : 0;
    struct sigaction sa; memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_int; sigaction(SIGINT, &sa, NULL);
    if (client_start(id) < 0) return 1;
    srand(id * 7919 + (unsigned)time(NULL));
    int last_seq = 0;
    for (int t = 0; !stop && (secs == 0 || t < secs * 10); t++) {
        client_send(CMD_UP + rand() % 4);
        if (rand() % 3 == 0) client_send(CMD_SHOOT);
        usleep(100000);
        ClientView v; client_get_view(&v);
        if (v.server_lost) { printf("Server lost\n"); client_stop(); return 0; }
        if (v.event_seq != last_seq) { last_seq = v.event_seq; printf("event %d room %d winner %d\n", v.last_event.type, v.last_event.room, v.last_event.winner); }
        if (t % 10 == 0 && v.have_snap) {
            int hp = 0, sc = 0;
            for (int i = 0; i < MAX_PLAYERS; i++) if (v.snap.p[i].id == id) { hp = v.snap.p[i].health; sc = v.snap.p[i].score; }
            printf("player %d: room %d tick %d state %d players %d health %d score %d ping %d ms\n", id, v.snap.room, v.snap.tick, v.snap.state, v.snap.nplayers, hp, sc, v.ping_ms);
            fflush(stdout);
        }
    }
    client_stop();
    return 0;
}
