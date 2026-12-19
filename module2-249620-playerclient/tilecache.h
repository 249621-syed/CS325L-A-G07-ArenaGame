/* M6 (Member 2): map-tile cache with two page replacement policies, FIFO and LRU. */
#ifndef TILECACHE_H
#define TILECACHE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { TC_FIFO = 0, TC_LRU = 1 };
#define TC_MAX 512
typedef struct {
    int policy, size;
    int tile[TC_MAX];          /* tile id stored in the slot, -1 = empty        */
    uint32_t color[TC_MAX];    /* the "loaded" tile data (its color)            */
    long stamp[TC_MAX];        /* LRU: last use time; FIFO: load time           */
    long clock, hits, misses;
} TileCache;
void tc_init(TileCache *c, int policy, int size);
uint32_t tc_get(TileCache *c, int tile, uint32_t (*load)(int tile));   /* counts hit or miss */
#ifdef __cplusplus
}
#endif
#endif
