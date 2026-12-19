/* M6 experiment (Member 1): x = number of players (4..32), y = average command wait (ms).
 * Round Robin vs Shortest Job First over 2000 ticks. Output: CSV on stdout. */
#include "cmdsched.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    srand(325);
    printf("players,rr_wait_ms,sjf_wait_ms\n");
    for (int players = 4; players <= 32; players += 4) {
        double sum[2] = {0, 0};
        int ticks = 2000;
        for (int t = 0; t < ticks; t++) {
            QCmd in[256], out[256];
            int n = 0;
            for (int p = 0; p < players; p++) {
                int k = 1 + rand() % 3;                      /* 1 to 3 commands per player per tick */
                for (int j = 0; j < k && n < 256; j++) {
                    int r = rand() % 10, cmd = r < 6 ? CMD_UP + rand() % 4 : (r < 9 ? CMD_SHOOT : CMD_JOIN);
                    in[n].c.player = p; in[n].c.cmd = cmd; in[n].cost = cmd_cost(cmd); n++;
                }
            }
            for (int pol = 0; pol < 2; pol++) sum[pol] += sched_order(pol, in, n, out);
        }
        printf("%d,%.3f,%.3f\n", players, sum[0] / ticks, sum[1] / ticks);
    }
    return 0;
}
