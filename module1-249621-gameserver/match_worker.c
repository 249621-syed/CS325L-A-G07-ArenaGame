/* One per room (fork + exec from the server). Reads hit events from the pipe on stdin:
 *   "H <attacker> <victim> <kill>\n"
 * and counts kills. When a player reaches WIN_SCORE kills it exits with status 100 + player id.
 * End of file (the server closed the pipe) means the room was closed: exit 0. */
#include "protocol.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int room = argc > 1 ? atoi(argv[1]) : 0;
    int kills[MAX_PLAYERS] = {0};
    char path[64], buf[256];
    snprintf(path, sizeof path, "/tmp/g7_room%d.log", room);
    FILE *log = fopen(path, "w");
    int len = 0;
    for (;;) {
        ssize_t n = read(0, buf + len, sizeof buf - len - 1);
        if (n <= 0) return 0;
        len += (int)n;
        buf[len] = 0;
        char *nl;
        char *line = buf;
        while ((nl = strchr(line, '\n'))) {
            *nl = 0;
            int a, v, k;
            if (sscanf(line, "H %d %d %d", &a, &v, &k) == 3 && a >= 0 && a < MAX_PLAYERS) {
                if (log) { fprintf(log, "hit: %d -> %d kill=%d\n", a, v, k); fflush(log); }
                if (k && ++kills[a] >= WIN_SCORE) {
                    if (log) { fprintf(log, "winner: %d\n", a); fclose(log); }
                    return 100 + a;
                }
            }
            line = nl + 1;
        }
        len = (int)strlen(line);
        memmove(buf, line, len);
    }
}
