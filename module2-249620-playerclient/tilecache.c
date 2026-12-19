#include "tilecache.h"

void tc_init(TileCache *c, int policy, int size)
{
    c->policy = policy;
    c->size = size < 1 ? 1 : (size > TC_MAX ? TC_MAX : size);
    for (int i = 0; i < TC_MAX; i++) { c->tile[i] = -1; c->stamp[i] = 0; }
    c->clock = c->hits = c->misses = 0;
}

uint32_t tc_get(TileCache *c, int tile, uint32_t (*load)(int))
{
    c->clock++;
    for (int i = 0; i < c->size; i++)
        if (c->tile[i] == tile) {
            c->hits++;
            if (c->policy == TC_LRU) c->stamp[i] = c->clock;   /* FIFO does not care about reuse */
            return c->color[i];
        }
    c->misses++;
    int victim = 0;                                           /* empty slot first, otherwise the oldest stamp */
    for (int i = 0; i < c->size; i++) {
        if (c->tile[i] < 0) { victim = i; break; }
        if (c->stamp[i] < c->stamp[victim]) victim = i;
    }
    c->tile[victim] = tile;
    c->color[victim] = load(tile);
    c->stamp[victim] = c->clock;                              /* FIFO: time of loading; LRU: time of use */
    return c->color[victim];
}
