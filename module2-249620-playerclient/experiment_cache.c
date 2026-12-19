/* M6 experiment (Member 2): x = cache size (tiles), y = cache misses. FIFO vs LRU.
 * Trace: a player walks around the map and every frame the 9x7 tiles around it are read. CSV on stdout. */
#include "tilecache.h"
#include "protocol.h"
#include <stdio.h>
#include <stdlib.h>

static uint32_t load(int tile) { return (uint32_t)tile; }

int main(void)
{
    int sizes[] = {16, 32, 48, 64, 80, 96, 128, 192, 256};
    printf("cache_size,fifo_misses,lru_misses\n");
    for (unsigned s = 0; s < sizeof sizes / sizeof *sizes; s++) {
        long miss[2];
        for (int pol = 0; pol < 2; pol++) {
            TileCache c; tc_init(&c, pol == 0 ? TC_FIFO : TC_LRU, sizes[s]);
            srand(249620);                                   /* same walk for both policies */
            int x = ARENA_W / 2, y = ARENA_H / 2, dir = 0;
            for (int frame = 0; frame < 20000; frame++) {
                if (rand() % 5 == 0) dir = rand() % 4;       /* keeps a direction for a while */
                if (dir == 0 && y > 0) y--; else if (dir == 1 && y < ARENA_H - 1) y++;
                else if (dir == 2 && x > 0) x--; else if (dir == 3 && x < ARENA_W - 1) x++;
                if (rand() % 400 == 0) { x = rand() % ARENA_W; y = rand() % ARENA_H; }   /* respawn */
                for (int dy = -3; dy <= 3; dy++)
                    for (int dx = -4; dx <= 4; dx++) {
                        int tx = x + dx, ty = y + dy;
                        if (tx < 0 || ty < 0 || tx >= ARENA_W || ty >= ARENA_H) continue;
                        tc_get(&c, ty * ARENA_W + tx, load);
                    }
            }
            miss[pol] = c.misses;
        }
        printf("%d,%ld,%ld\n", sizes[s], miss[0], miss[1]);
    }
    return 0;
}
