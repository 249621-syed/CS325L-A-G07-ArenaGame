/* Member 1: Game Server core (used by the Qt Server tab and by the g7_server program). */
#ifndef SERVER_H
#define SERVER_H
#include "protocol.h"
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { int state, players, tick, winner; } RoomInfo;
typedef struct {
    int running, tick_rate, policy;
    double avg_wait_ms;                 /* average command wait in the last ticks */
    RoomInfo room[MAX_ROOMS];
    Snapshot snap[MAX_ROOMS];
} ServerView;

int  server_start(int nrooms, int policy);   /* 0 = ok */
void server_stop(void);                      /* stops threads, kills + reaps rooms, removes FIFOs */
void server_get_view(ServerView *v);
void server_set_policy(int policy);
void server_set_game_mode(int bots_enabled, int difficulty); /* 0 easy, 1 normal, 2 hard */
int  server_room_pause(int room);
int  server_room_resume(int room);
int  server_room_end(int room);
#ifdef __cplusplus
}
#endif
#endif
