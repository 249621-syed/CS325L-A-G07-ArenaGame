/* Member 2: Player Client core (used by the Qt Player tab and by the g7_client program). */
#ifndef CLIENT_H
#define CLIENT_H
#include "protocol.h"
#include "tilecache.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    int connected, in_room, server_lost, recording;
    int my_id, ping_ms;
    Snapshot snap;
    int have_snap;
    RoomEvent last_event;
    int event_seq;                 /* grows with every room event, the GUI shows a banner when it changes */
    long cache_hits, cache_misses;
} ClientView;

int  client_start(int player_id);  /* 0 = ok: opens the FIFOs, starts threads, starts replay_recorder */
void client_stop(void);
void client_send(int cmd);         /* puts a command in the ring buffer (sender thread writes it) */
void client_join(void);
void client_toggle_recording(void);/* raises SIGUSR1 */
void client_get_view(ClientView *v);
uint32_t client_tile_color(int x, int y);   /* goes through the tile cache */
#ifdef __cplusplus
}
#endif
#endif
