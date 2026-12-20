#define _GNU_SOURCE
#include "server.h"
#include "cmdsched.h"
#include "room_control.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* ---------------------------------------------------------------- data */
typedef struct {
    int state;
    pid_t worker, spawner, pgid;
    int hit_fd, pick_fd;
    char pbuf[64];
    int plen;
    int tick, winner;
    PlayerState pl[MAX_PLAYERS];
    int cooldown[MAX_PLAYERS];
    BulletState b[MAX_BULLETS];
    int px[MAX_POWER], py[MAX_POWER];
} Room;

static Room rooms[MAX_ROOMS];
static int  nrooms_cfg;
static int  player_room[MAX_PLAYERS];
static pthread_mutex_t world_lock = PTHREAD_MUTEX_INITIALIZER;   /* M5 mutex: world-state table */

#define QCAP 1024
static InputCmd cmdq[QCAP];
static int q_head, q_tail;
static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static sem_t cmd_sem;        /* M5 semaphore: counts queued player commands */
static sem_t tick_sem;       /* posted by the SIGALRM handler */
static sem_t snap_sem;       /* game loop -> broadcast thread */
static sem_t bcast_done;     /* broadcast thread (detached) says it has finished */

static Snapshot outbox[MAX_ROOMS];
static int      outbox_n;
typedef struct { RoomEvent e; uint32_t mask; } QEvent;   /* mask = players that get it */
static QEvent evq[64];
static int ev_head, ev_tail;

static volatile sig_atomic_t running;
static volatile sig_atomic_t tick_flag;
static int policy_cfg = POLICY_RR;
static int ai_enabled_cfg = 1;
static int ai_difficulty_cfg = 1;
static double avg_wait = 0;
static int tick_rate = 0;
static pthread_t t_input, t_game;
static int in_fd = -1;

/* children we wait for (written before the handler can need them) */
static volatile pid_t watch[MAX_ROOMS * 2];
static struct { volatile pid_t pid; volatile int status; } reaped[64];
static volatile unsigned rhead, rtail;

/* ---------------------------------------------------------------- signals (M3) */
static void on_alarm(int s) { (void)s; tick_flag = 1; sem_post(&tick_sem); }

/* SIGCHLD: reap only the workers of this server (the client may have its own child in the same process) */
static void on_chld(int s)
{
    (void)s;
    int saved = errno;
    for (int i = 0; i < MAX_ROOMS * 2; i++) {
        pid_t pid = watch[i];
        int st;
        if (pid > 0 && waitpid(pid, &st, WNOHANG) == pid) {
            watch[i] = 0;
            unsigned h = rhead;
            reaped[h % 64].pid = pid;
            reaped[h % 64].status = st;
            rhead = h + 1;
        }
    }
    errno = saved;
}

/* ---------------------------------------------------------------- rooms (M1) */
static void push_event(int type, int room, int winner)
{
    int next = (ev_head + 1) % 64;
    if (next == ev_tail) return;
    uint32_t mask = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) if (rooms[room].pl[i].id >= 0) mask |= 1u << i;
    evq[ev_head].e.type = type; evq[ev_head].e.room = room; evq[ev_head].e.winner = winner;
    evq[ev_head].mask = mask;
    ev_head = next;
}

static void reset_room(Room *r)
{
    memset(r->pl, 0, sizeof r->pl);
    for (int i = 0; i < MAX_PLAYERS; i++) { r->pl[i].id = -1; r->cooldown[i] = 0; }
    for (int i = 0; i < MAX_BULLETS; i++) r->b[i].owner = -1;
    for (int i = 0; i < MAX_POWER; i++) r->px[i] = r->py[i] = -1;
    r->tick = 0; r->winner = -1; r->plen = 0;
}

/* fork + exec match_worker and pickup_spawner; both go into one process group (extra feature) */
static int spawn_room(int idx)
{
    Room *r = &rooms[idx];
    int hp[2], pp[2];
    char num[8];
    char path[256];
    snprintf(num, sizeof num, "%d", idx);
    if (pipe2(hp, O_CLOEXEC) < 0) return -1;
    if (pipe2(pp, O_CLOEXEC) < 0) { close(hp[0]); close(hp[1]); return -1; }

    sigset_t blk, old;
    sigemptyset(&blk); sigaddset(&blk, SIGCHLD);
    pthread_sigmask(SIG_BLOCK, &blk, &old);

    pid_t w = fork();
    if (w == 0) {
        rc_join_group(0, 0);                          /* new process group, leader = worker */
        dup2(hp[0], 0);
        snprintf(path, sizeof path, "%s/match_worker", g7_bin_dir());
        execl(path, "match_worker", num, (char *)NULL);
        _exit(127);
    }
    pid_t s = fork();
    if (s == 0) {
        rc_join_group(0, w);                          /* join the worker's group */
        dup2(pp[1], 1);
        snprintf(path, sizeof path, "%s/pickup_spawner", g7_bin_dir());
        execl(path, "pickup_spawner", num, (char *)NULL);
        _exit(127);
    }
    rc_join_group(w, w);                              /* parent also sets it: no race */
    rc_join_group(s, w);
    close(hp[0]); close(pp[1]);
    fcntl(hp[1], F_SETFL, O_NONBLOCK);
    fcntl(pp[0], F_SETFL, O_NONBLOCK);

    reset_room(r);
    r->worker = w; r->spawner = s; r->pgid = w;
    r->hit_fd = hp[1]; r->pick_fd = pp[0];
    r->state = ROOM_RUNNING;
    watch[idx * 2] = w; watch[idx * 2 + 1] = s;
    pthread_sigmask(SIG_SETMASK, &old, NULL);
    kill(getpid(), SIGCHLD);                          /* in case a child died before it was watched */
    return 0;
}

static void finish_room(int idx, int winner, int evtype)
{
    Room *r = &rooms[idx];
    if (r->state == ROOM_OVER || r->state == ROOM_IDLE) return;
    r->state = ROOM_OVER;
    r->winner = winner;
    if (r->hit_fd >= 0) close(r->hit_fd);
    if (r->pick_fd >= 0) close(r->pick_fd);
    r->hit_fd = r->pick_fd = -1;
    if (r->pgid > 0) { killpg(r->pgid, SIGKILL); }    /* nobody of this room may stay alive */
    push_event(evtype, idx, winner);                  /* before the players are removed: it tells who gets it */
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (r->pl[i].id >= 0) { player_room[i] = -1; r->pl[i].id = -1; }
}

static void handle_reaped(void)
{
    while (rtail != rhead) {
        pid_t pid = reaped[rtail % 64].pid;
        int st = reaped[rtail % 64].status;
        rtail++;
        for (int i = 0; i < MAX_ROOMS; i++) {
            Room *r = &rooms[i];
            if (r->worker == pid) {
                r->worker = 0;
                if (WIFEXITED(st) && WEXITSTATUS(st) >= 100)
                    finish_room(i, WEXITSTATUS(st) - 100, EV_MATCH_OVER);
                else
                    finish_room(i, -1, EV_CLOSED);        /* killed or crashed: room closes, server goes on */
            } else if (r->spawner == pid) {
                r->spawner = 0;
            }
        }
    }
}

/* ---------------------------------------------------------------- game rules */
static int rnd(int n) { return rand() % n; }

/* Fixed cover layout shared with the renderer: rectangular blocks are impassable. */
static const int cover[][4] = {
    {12, 6, 3, 7}, {25, 4, 4, 5}, {43, 7, 3, 7},
    {8, 19, 4, 5}, {27, 21, 5, 4}, {47, 18, 4, 6},
    {18, 13, 3, 3}, {39, 13, 3, 3}
};
static int blocked(int x, int y) {
    for (unsigned i=0; i<sizeof(cover)/sizeof(cover[0]); ++i)
        if (x>=cover[i][0] && x<cover[i][0]+cover[i][2] && y>=cover[i][1] && y<cover[i][1]+cover[i][3]) return 1;
    return 0;
}
static int clear_line(int x1,int y1,int x2,int y2) {
    if (x1!=x2 && y1!=y2) return 0;
    int dx=(x2>x1)-(x2<x1), dy=(y2>y1)-(y2<y1);
    for (x1+=dx,y1+=dy; x1!=x2 || y1!=y2; x1+=dx,y1+=dy) if (blocked(x1,y1)) return 0;
    return 1;
}
static void spawn_bots(Room *r) {
    if (!ai_enabled_cfg) return;
    for (int n=0; n<AI_COUNT; ++n) {
        int id=AI_FIRST_ID+n; PlayerState *b=&r->pl[id];
        if (b->id >= 0) continue; /* joining humans must not reset an active bot */
        b->id=id;
        static const int bx[AI_COUNT]={22,34,36}, by[AI_COUNT]={15,15,20};
        b->x=bx[n]; b->y=by[n];
        b->health=100; b->score=0; b->dir=(n%2)?1:0; b->weapon=n%3; b->is_ai=1;
    }
}
static void ai_step(Room *r) {
    if (!ai_enabled_cfg) return;
    int think_rate = ai_difficulty_cfg == 0 ? 8 : ai_difficulty_cfg == 1 ? 4 : 2;
    if (r->tick % think_rate) return;
    for (int id=AI_FIRST_ID; id<AI_FIRST_ID+AI_COUNT; ++id) {
        PlayerState *bot=&r->pl[id]; if (bot->id<0) continue;
        int target=-1, best=9999;
        for (int h=0; h<MAX_HUMAN_PLAYERS; ++h) if (r->pl[h].id>=0) {
            int d=abs(r->pl[h].x-bot->x)+abs(r->pl[h].y-bot->y);
            if(d<best){best=d;target=h;}
        }
        if(target<0) continue;
        PlayerState *t=&r->pl[target];
        if ((bot->x==t->x || bot->y==t->y) && clear_line(bot->x,bot->y,t->x,t->y)) {
            bot->dir=bot->x==t->x?(t->y<bot->y?0:1):(t->x<bot->x?2:3);
            if(r->cooldown[id]==0 && (ai_difficulty_cfg == 2 || (rand()%100) < (ai_difficulty_cfg == 1 ? 68 : 38))) {
                for(int k=0;k<MAX_BULLETS;k++) if(r->b[k].owner<0) {
                    static const int dx[4]={0,0,-1,1},dy[4]={-1,1,0,0};
                    r->b[k]=(BulletState){bot->x,bot->y,dx[bot->dir],dy[bot->dir],id,bot->weapon==2?40:bot->weapon==1?15:25,bot->weapon};
                    r->cooldown[id]=(bot->weapon==1?2:bot->weapon==2?8:4) * (ai_difficulty_cfg==0?2:ai_difficulty_cfg==1?1:1); break;
                }
            }
        } else {
            int dx=(t->x>bot->x)-(t->x<bot->x),dy=(t->y>bot->y)-(t->y<bot->y);
            int nx=bot->x,ny=bot->y;
            if(abs(t->x-bot->x)>=abs(t->y-bot->y)) nx+=dx; else ny+=dy;
            if(blocked(nx,ny) || nx<0 || nx>=ARENA_W || ny<0 || ny>=ARENA_H) { nx=bot->x; ny=bot->y; if(nx==bot->x) ny+=dy; if(blocked(nx,ny)) ny=bot->y; }
            if (ai_difficulty_cfg == 2 && (rand()%4)==0) { int tx=bot->x, ty=bot->y; if (blocked(tx,ty+1)==0 && ty+1<ARENA_H) ty++; if (!blocked(tx,ty)) { nx=tx; ny=ty; } }
            bot->x=nx;bot->y=ny;
        }
    }
}

static int pick_room(void)
{
    int best = -1, bestn = 99;
    for (int i = 0; i < nrooms_cfg; i++) {
        Room *r = &rooms[i];
        if (r->state != ROOM_RUNNING) continue;
        int n = 0;
        for (int k = 0; k < MAX_PLAYERS; k++) if (r->pl[k].id >= 0) n++;
        if (n < 12 && n < bestn) { best = i; bestn = n; }
    }
    if (best >= 0) return best;
    for (int i = 0; i < nrooms_cfg; i++)                  /* all rooms stopped: open a finished one again */
        if ((rooms[i].state == ROOM_OVER || rooms[i].state == ROOM_IDLE) && !rooms[i].worker && !rooms[i].spawner && spawn_room(i) == 0) return i;
    return -1;
}

static void place(Room *r, int id)
{
    PlayerState *p = &r->pl[id];
    /* Spawn new players in a compact opening formation so a fresh match is immediately visible. */
    p->id = id;
    p->x = ARENA_W / 2 + (id % 5) - 2;
    p->y = ARENA_H / 2 + ((id / 5) % 5) - 2;
    p->health = 100; p->dir = 3; p->weapon = 0; p->is_ai = 0;
}

static void apply_cmd(const InputCmd *c)
{
    int id = c->player;
    if (id < 0 || id >= MAX_PLAYERS) return;
    if (c->cmd == CMD_JOIN) {
        if (id >= MAX_HUMAN_PLAYERS) return;
        if (player_room[id] < 0) {
            int ri = pick_room();
            if (ri >= 0) { player_room[id] = ri; place(&rooms[ri], id); rooms[ri].pl[id].score = 0; spawn_bots(&rooms[ri]); }
        }
        return;
    }
    int ri = player_room[id];
    if (ri < 0) return;
    Room *r = &rooms[ri];
    if (c->cmd == CMD_LEAVE) { r->pl[id].id = -1; player_room[id] = -1; return; }
    if (r->state != ROOM_RUNNING) return;
    PlayerState *p = &r->pl[id];
    switch (c->cmd) {
    case CMD_UP:    if (p->y > 0 && !blocked(p->x,p->y-1)) p->y--; p->dir = 0; break;
    case CMD_DOWN:  if (p->y < ARENA_H - 1 && !blocked(p->x,p->y+1)) p->y++; p->dir = 1; break;
    case CMD_LEFT:  if (p->x > 0 && !blocked(p->x-1,p->y)) p->x--; p->dir = 2; break;
    case CMD_RIGHT: if (p->x < ARENA_W - 1 && !blocked(p->x+1,p->y)) p->x++; p->dir = 3; break;
    case CMD_WEAPON_NEXT: p->weapon=(p->weapon+1)%3; break;
    case CMD_WEAPON_PREV: p->weapon=(p->weapon+2)%3; break;
    case CMD_SHOOT:
        if (r->cooldown[id] == 0) {
            static const int dx[4] = {0, 0, -1, 1}, dy[4] = {-1, 1, 0, 0};
            for (int i = 0; i < MAX_BULLETS; i++)
                if (r->b[i].owner < 0) {
                    r->b[i].x = p->x; r->b[i].y = p->y;
                    r->b[i].dx = dx[p->dir]; r->b[i].dy = dy[p->dir];
                    r->b[i].owner = id; r->cooldown[id] = 4;
                    break;
                }
        }
        break;
    }
}

static void send_hit(Room *r, int a, int v, int kill)
{
    char line[48];
    int n = snprintf(line, sizeof line, "H %d %d %d\n", a, v, kill);
    if (r->hit_fd >= 0) { ssize_t w = write(r->hit_fd, line, n); (void)w; }   /* server -> match_worker pipe */
}

static void step_room(int ri)
{
    Room *r = &rooms[ri];
    if (r->state != ROOM_RUNNING) return;
    r->tick++;
    for (int i = 0; i < MAX_PLAYERS; i++) if (r->cooldown[i] > 0) r->cooldown[i]--;

    /* power-ups from the pickup_spawner pipe */
    if (r->pick_fd >= 0) {
        ssize_t n = read(r->pick_fd, r->pbuf + r->plen, sizeof r->pbuf - r->plen - 1);
        if (n > 0) {
            r->plen += (int)n; r->pbuf[r->plen] = 0;
            char *line = r->pbuf, *nl;
            while ((nl = strchr(line, '\n'))) {
                *nl = 0;
                int x, y;
                if (sscanf(line, "P %d %d", &x, &y) == 2)
                    for (int k = 0; k < MAX_POWER; k++)
                        if (r->px[k] < 0) { r->px[k] = x; r->py[k] = y; break; }
                line = nl + 1;
            }
            r->plen = (int)strlen(line);
            memmove(r->pbuf, line, r->plen + 1);
        }
    }
    /* Server-driven bots choose targets and fire; they occupy reserved IDs 24-26. */
    ai_step(r);
    /* bullets: two cells per tick */
    for (int i = 0; i < MAX_BULLETS; i++) {
        BulletState *b = &r->b[i];
        if (b->owner < 0) continue;
        for (int step = 0; step < 2 && b->owner >= 0; step++) {
            b->x += b->dx; b->y += b->dy;
            if (b->x < 0 || b->x >= ARENA_W || b->y < 0 || b->y >= ARENA_H || blocked(b->x,b->y)) { b->owner = -1; break; }
            for (int k = 0; k < MAX_PLAYERS; k++) {
                PlayerState *p = &r->pl[k];
                if (p->id < 0 || k == b->owner || p->x != b->x || p->y != b->y) continue;
                p->health -= b->damage > 0 ? b->damage : 25;
                int kill = p->health <= 0;
                if (kill) {
                    if (r->pl[b->owner].id >= 0) r->pl[b->owner].score++;
                    p->health = 100; p->x = rnd(ARENA_W); p->y = rnd(ARENA_H);
                }
                send_hit(r, b->owner, k, kill);
                b->owner = -1;
                break;
            }
        }
    }
    /* players take power-ups */
    for (int k = 0; k < MAX_PLAYERS; k++) {
        PlayerState *p = &r->pl[k];
        if (p->id < 0) continue;
        for (int j = 0; j < MAX_POWER; j++)
            if (r->px[j] == p->x && r->py[j] == p->y) {
                p->health += 30; if (p->health > 100) p->health = 100;
                r->px[j] = r->py[j] = -1;
            }
    }
}

/* ---------------------------------------------------------------- threads (M4) */
static int64_t now_us(void)
{
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

static void *input_thread(void *arg)
{
    (void)arg;
    struct pollfd pf = { in_fd, POLLIN, 0 };
    InputCmd buf[64];
    while (running) {
        if (poll(&pf, 1, 100) <= 0) continue;
        ssize_t n = read(in_fd, buf, sizeof buf);
        if (n <= 0) continue;
        int cnt = (int)(n / sizeof(InputCmd));
        for (int i = 0; i < cnt; i++) {
            if (buf[i].player < 0 || buf[i].player >= MAX_PLAYERS) continue;
            pthread_mutex_lock(&q_lock);
            int next = (q_tail + 1) % QCAP;
            if (next != q_head) { cmdq[q_tail] = buf[i]; q_tail = next; sem_post(&cmd_sem); }
            pthread_mutex_unlock(&q_lock);
        }
    }
    return NULL;
}

static void *game_thread(void *arg)
{
    (void)arg;
    struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
    int ticks = 0;
    while (running) {
        while (sem_wait(&tick_sem) < 0 && errno == EINTR) ;
        if (!running) break;
        tick_flag = 0;

        /* take the queued commands (each one was counted by cmd_sem) */
        QCmd batch[256], ordered[256];
        int n = 0;
        while (n < 256 && sem_trywait(&cmd_sem) == 0) {
            pthread_mutex_lock(&q_lock);
            batch[n].c = cmdq[q_head]; q_head = (q_head + 1) % QCAP;
            pthread_mutex_unlock(&q_lock);
            batch[n].cost = cmd_cost(batch[n].c.cmd);
            n++;
        }
        double w = sched_order(policy_cfg, batch, n, ordered);

        pthread_mutex_lock(&world_lock);
        if (n > 0) avg_wait = 0.9 * avg_wait + 0.1 * w;
        for (int i = 0; i < n; i++) apply_cmd(&ordered[i].c);
        handle_reaped();
        outbox_n = 0;
        for (int i = 0; i < nrooms_cfg; i++) {
            step_room(i);
            Room *r = &rooms[i];
            if (r->state == ROOM_RUNNING || r->state == ROOM_PAUSED) {
                Snapshot *s = &outbox[outbox_n++];
                memset(s, 0, sizeof *s);
                s->stamp_us = now_us(); s->room = i; s->tick = r->tick; s->state = r->state;
                for (int k = 0; k < MAX_PLAYERS; k++) { s->p[k] = r->pl[k]; if (r->pl[k].id >= 0) s->nplayers++; }
                memcpy(s->b, r->b, sizeof s->b);
                memcpy(s->px, r->px, sizeof s->px); memcpy(s->py, r->py, sizeof s->py);
            }
        }
        pthread_mutex_unlock(&world_lock);
        sem_post(&snap_sem);

        if (++ticks % 20 == 0) kill(getpid(), SIGCHLD);     /* safety net for the reaping */
        if (ticks % 20 == 0) {
            struct timespec t1; clock_gettime(CLOCK_MONOTONIC, &t1);
            double el = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
            tick_rate = (int)(20 / el + 0.5);
            t0 = t1;
        }
    }
    return NULL;
}

/* write one record to the FIFO of player id; the FIFO is opened when the player's client has it open */
static void send_to(int *fds, const char *fmt, int id, const void *buf, size_t len)
{
    if (fds[id] < 0) {
        char path[64]; snprintf(path, sizeof path, fmt, id);
        fds[id] = open(path, O_WRONLY | O_NONBLOCK);   /* ENXIO until the client has the FIFO open */
        if (fds[id] < 0) return;
    }
    if (write(fds[id], buf, len) < 0 && errno == EPIPE) { close(fds[id]); fds[id] = -1; }   /* client closed */
}

static void *broadcast_thread(void *arg)         /* detached */
{
    (void)arg;
    int sfd[MAX_PLAYERS], efd[MAX_PLAYERS];
    for (int i = 0; i < MAX_PLAYERS; i++) sfd[i] = efd[i] = -1;
    Snapshot local[MAX_ROOMS];
    while (running) {
        struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_nsec += 200000000;
        if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
        sem_timedwait(&snap_sem, &ts);
        if (!running) break;
        QEvent ev[16]; int nev = 0;
        pthread_mutex_lock(&world_lock);
        int n = outbox_n;
        memcpy(local, outbox, sizeof(Snapshot) * n);
        while (ev_tail != ev_head && nev < 16) { ev[nev++] = evq[ev_tail]; ev_tail = (ev_tail + 1) % 64; }
        pthread_mutex_unlock(&world_lock);

        for (int i = 0; i < nev; i++)
            for (int id = 0; id < MAX_PLAYERS; id++)
                if (ev[i].mask & (1u << id)) send_to(efd, G7_EVENT_FIFO_FMT, id, &ev[i].e, sizeof ev[i].e);
        for (int i = 0; i < n; i++)
            for (int id = 0; id < MAX_PLAYERS; id++)
                if (local[i].p[id].id >= 0) send_to(sfd, G7_STATE_FIFO_FMT, id, &local[i], sizeof local[i]);
    }
    for (int i = 0; i < MAX_PLAYERS; i++) { if (sfd[i] >= 0) close(sfd[i]); if (efd[i] >= 0) close(efd[i]); }
    sem_post(&bcast_done);
    return NULL;
}

static void unlink_fifos(void)
{
    char path[64];
    unlink(G7_INPUT_FIFO);
    for (int id = 0; id < MAX_PLAYERS; id++) {
        snprintf(path, sizeof path, G7_STATE_FIFO_FMT, id); unlink(path);
        snprintf(path, sizeof path, G7_EVENT_FIFO_FMT, id); unlink(path);
    }
}

/* ---------------------------------------------------------------- public API */
void server_set_game_mode(int bots_enabled, int difficulty) { ai_enabled_cfg = bots_enabled ? 1 : 0; ai_difficulty_cfg = difficulty < 0 ? 0 : difficulty > 2 ? 2 : difficulty; }

int server_start(int nrooms, int policy)
{
    if (running) return -1;
    if (nrooms < 1) nrooms = 1;
    if (nrooms > MAX_ROOMS) nrooms = MAX_ROOMS;
    nrooms_cfg = nrooms; policy_cfg = policy;
    signal(SIGPIPE, SIG_IGN);

    unlink_fifos();
    if (mkfifo(G7_INPUT_FIFO, 0666) < 0) {
        perror("mkfifo"); return -1;
    }
    in_fd = open(G7_INPUT_FIFO, O_RDWR | O_NONBLOCK);     /* O_RDWR: never sees end-of-file */
    if (in_fd < 0) { perror("open input fifo"); return -1; }

    sem_init(&cmd_sem, 0, 0); sem_init(&tick_sem, 0, 0); sem_init(&snap_sem, 0, 0); sem_init(&bcast_done, 0, 0);
    q_head = q_tail = 0; ev_head = ev_tail = 0; rhead = rtail = 0; avg_wait = 0; tick_rate = 0;
    memset(rooms, 0, sizeof rooms);
    for (int i = 0; i < MAX_PLAYERS; i++) player_room[i] = -1;
    for (int i = 0; i < MAX_ROOMS; i++) { rooms[i].hit_fd = rooms[i].pick_fd = -1; reset_room(&rooms[i]); }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_chld; sa.sa_flags = SA_RESTART | SA_NOCLDSTOP; sigemptyset(&sa.sa_mask);
    sigaction(SIGCHLD, &sa, NULL);
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_alarm; sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);

    srand((unsigned)time(NULL));
    pthread_mutex_lock(&world_lock);
    for (int i = 0; i < nrooms; i++) if (spawn_room(i) < 0) { pthread_mutex_unlock(&world_lock); return -1; }
    pthread_mutex_unlock(&world_lock);

    running = 1;
    pthread_create(&t_input, NULL, input_thread, NULL);
    pthread_create(&t_game, NULL, game_thread, NULL);
    pthread_t tb; pthread_attr_t at;
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_create(&tb, &at, broadcast_thread, NULL);
    pthread_attr_destroy(&at);

    struct itimerval it = { {0, TICK_MS * 1000}, {0, TICK_MS * 1000} };   /* SIGALRM every 50 ms */
    setitimer(ITIMER_REAL, &it, NULL);
    return 0;
}

void server_stop(void)
{
    if (!running) return;
    struct itimerval off = { {0, 0}, {0, 0} };
    setitimer(ITIMER_REAL, &off, NULL);
    running = 0;
    sem_post(&tick_sem); sem_post(&snap_sem);
    pthread_join(t_game, NULL);
    pthread_join(t_input, NULL);
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 2;
    sem_timedwait(&bcast_done, &ts);                   /* detached thread: wait for its signal */

    pthread_mutex_lock(&world_lock);
    for (int i = 0; i < MAX_ROOMS; i++)
        if (rooms[i].pgid > 0 && (rooms[i].worker || rooms[i].spawner)) rc_end(rooms[i].pgid);
    pthread_mutex_unlock(&world_lock);
    for (int w = 0; w < 100; w++) {                    /* wait until the SIGCHLD handler reaped everything */
        int alive = 0;
        for (int i = 0; i < MAX_ROOMS * 2; i++) if (watch[i] > 0) alive = 1;
        if (!alive) break;
        usleep(20000);
        kill(getpid(), SIGCHLD);
        if (w == 50)
            for (int i = 0; i < MAX_ROOMS; i++) if (rooms[i].pgid > 0) killpg(rooms[i].pgid, SIGKILL);
    }
    for (int i = 0; i < MAX_ROOMS; i++) {
        if (rooms[i].hit_fd >= 0) close(rooms[i].hit_fd);
        if (rooms[i].pick_fd >= 0) close(rooms[i].pick_fd);
        rooms[i].hit_fd = rooms[i].pick_fd = -1;
        rooms[i].state = ROOM_IDLE;
    }
    if (in_fd >= 0) close(in_fd);
    in_fd = -1;
    unlink_fifos();
}

void server_get_view(ServerView *v)
{
    memset(v, 0, sizeof *v);
    pthread_mutex_lock(&world_lock);
    v->running = running; v->tick_rate = tick_rate; v->policy = policy_cfg; v->avg_wait_ms = avg_wait;
    for (int i = 0; i < MAX_ROOMS; i++) {
        Room *r = &rooms[i];
        v->room[i].state = r->state; v->room[i].tick = r->tick; v->room[i].winner = r->winner;
        for (int k = 0; k < MAX_PLAYERS; k++) if (r->pl[k].id >= 0) v->room[i].players++;
        Snapshot *s = &v->snap[i];
        s->room = i; s->state = r->state; s->tick = r->tick;
        memcpy(s->p, r->pl, sizeof s->p); memcpy(s->b, r->b, sizeof s->b);
        memcpy(s->px, r->px, sizeof s->px); memcpy(s->py, r->py, sizeof s->py);
        s->nplayers = v->room[i].players;
    }
    pthread_mutex_unlock(&world_lock);
}

void server_set_policy(int policy) { policy_cfg = policy; }

/* ---------------------------------------------------------------- extra feature: room control */
int server_room_pause(int room)
{
    int ok = -1;
    pthread_mutex_lock(&world_lock);
    if (room >= 0 && room < MAX_ROOMS && rooms[room].state == ROOM_RUNNING && rc_pause(rooms[room].pgid) == 0) {
        rooms[room].state = ROOM_PAUSED; push_event(EV_PAUSED, room, -1); ok = 0;
    }
    pthread_mutex_unlock(&world_lock);
    return ok;
}

int server_room_resume(int room)
{
    int ok = -1;
    pthread_mutex_lock(&world_lock);
    if (room >= 0 && room < MAX_ROOMS && rooms[room].state == ROOM_PAUSED && rc_resume(rooms[room].pgid) == 0) {
        rooms[room].state = ROOM_RUNNING; push_event(EV_RESUMED, room, -1); ok = 0;
    }
    pthread_mutex_unlock(&world_lock);
    return ok;
}

int server_room_end(int room)
{
    int ok = -1;
    pthread_mutex_lock(&world_lock);
    if (room >= 0 && room < MAX_ROOMS && (rooms[room].state == ROOM_RUNNING || rooms[room].state == ROOM_PAUSED)) {
        rc_end(rooms[room].pgid);
        finish_room(room, -1, EV_ENDED);
        ok = 0;
    }
    pthread_mutex_unlock(&world_lock);
    return ok;
}
