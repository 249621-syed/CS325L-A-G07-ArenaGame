/* One per room (fork + exec from the server). Every 2 seconds it writes a new power-up
 * position "P <x> <y>\n" to stdout, which the server made a pipe. Stops when the pipe closes. */
#include "protocol.h"
#include <stdio.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int room = argc > 1 ? atoi(argv[1]) : 0;
    srand((unsigned)(time(NULL) ^ (getpid() * 2654435761u) ^ room));
    for (;;) {
        char line[32];
        int n = snprintf(line, sizeof line, "P %d %d\n", rand() % ARENA_W, rand() % ARENA_H);
        if (write(1, line, n) < 0) return 0;   /* server gone */
        struct timespec ts = {2, 0};
        nanosleep(&ts, NULL);
    }
}
