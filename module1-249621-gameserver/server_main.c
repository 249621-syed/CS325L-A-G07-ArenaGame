/* g7_server [rooms] [rr|sjf] : the Game Server without the Qt window (Ctrl+C stops it cleanly). */
#include "server.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <poll.h>
#include <unistd.h>

static volatile sig_atomic_t stop;
static void on_int(int s) { (void)s; stop = 1; }

int main(int argc, char **argv)
{
    int rooms = argc > 1 ? atoi(argv[1]) : 2;
    int pol = (argc > 2 && !strcmp(argv[2], "sjf")) ? 1 : 0;
    struct sigaction sa; memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_int; sigaction(SIGINT, &sa, NULL); sigaction(SIGTERM, &sa, NULL);
    if (server_start(rooms, pol) < 0) { fprintf(stderr, "server_start failed\n"); return 1; }
    printf("server: %d rooms, policy %s. Ctrl+C to stop. Type: pause N | resume N | end N\n", rooms, pol ? "SJF" : "RR");
    while (!stop) {
        struct pollfd pf = { 0, POLLIN, 0 };                /* typed commands: pause N / resume N / end N */
        if (poll(&pf, 1, 1000) > 0) {
            char line[64], cmd[16]; int n;
            if (fgets(line, sizeof line, stdin) && sscanf(line, "%15s %d", cmd, &n) == 2) {
                if (!strcmp(cmd, "pause")) server_room_pause(n);
                else if (!strcmp(cmd, "resume")) server_room_resume(n);
                else if (!strcmp(cmd, "end")) server_room_end(n);
            }
        }
        ServerView v; server_get_view(&v);
        printf("tick rate %d/s, avg wait %.2f ms |", v.tick_rate, v.avg_wait_ms);
        for (int i = 0; i < rooms; i++) printf(" room%d: state %d players %d tick %d;", i, v.room[i].state, v.room[i].players, v.room[i].tick);
        printf("\n"); fflush(stdout);
    }
    server_stop();
    printf("server: stopped, children reaped, FIFOs removed.\n");
    return 0;
}
