/* Shared by both modules: FIFO names and the data that goes through them. */
#ifndef G7_PROTOCOL_H
#define G7_PROTOCOL_H
#include <stdint.h>

#define G7_INPUT_FIFO "/tmp/g7_input_fifo"   /* client -> server: InputCmd   */
/* One state FIFO and one event FIFO per player (a FIFO with 4 readers would split the data between them):
 *   /tmp/g7_state_fifo.<id>   server -> client: Snapshot of the player's room, one per tick
 *   /tmp/g7_event_fifo.<id>   server -> client: RoomEvent for the player's room */
#define G7_STATE_FIFO_FMT "/tmp/g7_state_fifo.%d"
#define G7_EVENT_FIFO_FMT "/tmp/g7_event_fifo.%d"

#define ARENA_W      60
#define ARENA_H      30
#define MAX_PLAYERS  32
#define MAX_HUMAN_PLAYERS 24
#define AI_FIRST_ID 24
#define AI_COUNT 3
#define MAX_BULLETS  48
#define MAX_POWER    6
#define MAX_ROOMS    8
#define WIN_SCORE    5          /* kills needed to win a match */
#define TICK_MS      50         /* 20 ticks per second         */

enum { CMD_JOIN = 1, CMD_UP, CMD_DOWN, CMD_LEFT, CMD_RIGHT, CMD_SHOOT, CMD_LEAVE, CMD_WEAPON_NEXT, CMD_WEAPON_PREV };
typedef struct { int32_t player; int32_t cmd; } InputCmd;

enum { EV_PAUSED = 1, EV_RESUMED, EV_MATCH_OVER, EV_ENDED, EV_CLOSED };
typedef struct { int32_t type; int32_t room; int32_t winner; } RoomEvent;

enum { ROOM_IDLE = 0, ROOM_RUNNING, ROOM_PAUSED, ROOM_OVER };

typedef struct { int32_t id, x, y, health, score, dir, weapon, is_ai; } PlayerState;  /* id -1 = unused */
typedef struct { int32_t x, y, dx, dy, owner, damage, weapon; } BulletState;           /* owner -1 = unused */

/* one snapshot per room per tick; smaller than PIPE_BUF so one write is atomic */
typedef struct {
    int64_t stamp_us;
    int32_t room, tick, state, nplayers;
    PlayerState p[MAX_PLAYERS];
    BulletState b[MAX_BULLETS];
    int32_t px[MAX_POWER], py[MAX_POWER];   /* power-ups, -1 = none */
} Snapshot;

/* folder with match_worker, pickup_spawner, replay_recorder (env G7_BIN, default ./bin) */
#include <stdlib.h>
static inline const char *g7_bin_dir(void) {
    const char *d = getenv("G7_BIN");
    return d ? d : "./bin";
}
#endif
