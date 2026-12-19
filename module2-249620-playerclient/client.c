#define _GNU_SOURCE
#include "client.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define RING 64
static InputCmd ring[RING];                 /* input ring buffer */
static int r_head, r_tail;
static sem_t items, slots;                  /* M5 semaphores: used and free places of the ring */
static pthread_mutex_t prod_lock = PTHREAD_MUTEX_INITIALIZER;   /* several threads may send */
static pthread_mutex_t view_lock = PTHREAD_MUTEX_INITIALIZER;   /* M5 mutex: local snapshot copy */

static volatile sig_atomic_t running;
static volatile sig_atomic_t recording;
static int my_id, in_fd = -1, st_fd = -1, ev_fd = -1;
static int rec_fd = -1;
static pid_t rec_pid;
static pthread_t t_recv, t_send;
static Snapshot cur;
static int have_snap, connected, in_room, server_lost, ping_ms;
static RoomEvent last_ev;
static int ev_seq;
static TileCache cache;
static int my_room = -1;

/* ---------------------------------------------------------------- M3: SIGUSR1 */
static void on_usr1(int s) { (void)s; recording = !recording; }

/* ---------------------------------------------------------------- helpers */
void client_send(int cmd)
{
    pthread_mutex_lock(&prod_lock);
    if (sem_trywait(&slots) == 0) {         /* drop the command when the ring is full */
        ring[r_tail].player = my_id; ring[r_tail].cmd = cmd;
        r_tail = (r_tail + 1) % RING;
        sem_post(&items);
    }
    pthread_mutex_unlock(&prod_lock);
}

void client_join(void) { client_send(CMD_JOIN); }

void client_toggle_recording(void) { kill(getpid(), SIGUSR1); }

static int64_t now_us(void)
{
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

static void record(char kind, const void *data, size_t len)
{
    if (!recording || rec_fd < 0) return;
    char head = kind;
    if (write(rec_fd, &head, 1) < 0 || write(rec_fd, data, len) < 0) { close(rec_fd); rec_fd = -1; }
}

/* read exactly len bytes into buf (the fd is non-blocking); returns 1 = got them, 0 = not yet, -1 = end of file */
static int read_full(int fd, void *buf, size_t len, size_t *have)
{
    ssize_t n = read(fd, (char *)buf + *have, len - *have);
    if (n == 0) return -1;
    if (n < 0) return 0;
    *have += n;
    if (*have < len) return 0;
    *have = 0;
    return 1;
}

/* ---------------------------------------------------------------- M4: threads */
static void *receiver_thread(void *arg)          /* created with a 256 KB stack */
{
    (void)arg;
    Snapshot s; size_t sh = 0;
    RoomEvent e; size_t eh = 0;
    int got_first = 0;
    int64_t last_join = 0;
    while (running) {
        struct pollfd pf[2] = { { st_fd, POLLIN, 0 }, { ev_fd, POLLIN, 0 } };
        poll(pf, 2, 100);
        if (!running) break;

        for (;;) {
            int r = read_full(st_fd, &s, sizeof s, &sh);
            if (r < 0) {
                if (got_first) {                  /* server closed its end after talking to us */
                    pthread_mutex_lock(&view_lock); server_lost = 1; pthread_mutex_unlock(&view_lock);
                    running = 0;
                    return NULL;
                }
                break;                            /* server not started yet */
            }
            if (r == 0) break;
            got_first = 1;
            int mine = 0;
            for (int i = 0; i < MAX_PLAYERS; i++) if (s.p[i].id == my_id) mine = 1;
            if (mine || (in_room && s.room == my_room)) {
                pthread_mutex_lock(&view_lock);
                cur = s; have_snap = 1; connected = 1; in_room = mine; my_room = mine ? s.room : -1;
                ping_ms = (int)((now_us() - s.stamp_us) / 1000);
                pthread_mutex_unlock(&view_lock);
                record('S', &s, sizeof s);
            }
        }
        for (;;) {
            int r = read_full(ev_fd, &e, sizeof e, &eh);
            if (r <= 0) break;
            pthread_mutex_lock(&view_lock);
            if (e.room == my_room || e.room == -1) {
                last_ev = e; ev_seq++;
                if (e.type == EV_MATCH_OVER || e.type == EV_ENDED || e.type == EV_CLOSED) { in_room = 0; my_room = -1; }
            }
            pthread_mutex_unlock(&view_lock);
            if (e.room == my_room || my_room == -1) record('M', &e, sizeof e);   /* replay marker */
        }
        /* not in a room yet: ask again once a second */
        if (!in_room && got_first && now_us() - last_join > 1000000) { client_join(); last_join = now_us(); }
    }
    return NULL;
}

static void *sender_thread(void *arg)
{
    (void)arg;
    while (running) {
        struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_nsec += 100000000;
        if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
        if (sem_timedwait(&items, &ts) < 0) continue;
        InputCmd c = ring[r_head];
        r_head = (r_head + 1) % RING;
        sem_post(&slots);
        if (write(in_fd, &c, sizeof c) < 0 && errno != EAGAIN) { /* server gone: receiver will notice */ }
    }
    return NULL;
}

/* ---------------------------------------------------------------- M1: replay_recorder child */
static int start_recorder(void)
{
    int p[2];
    char path[256], file[128];
    if (pipe2(p, O_CLOEXEC) < 0) return -1;
    const char *dir = getenv("G7_REPLAY_DIR");
    snprintf(file, sizeof file, "%s/g7_replay_p%d_%ld.bin", dir ? dir : "/tmp", my_id, (long)time(NULL));
    snprintf(path, sizeof path, "%s/replay_recorder", g7_bin_dir());
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        dup2(p[0], 0);
        execl(path, "replay_recorder", file, (char *)NULL);
        _exit(127);
    }
    close(p[0]);
    rec_fd = p[1]; rec_pid = pid;
    return 0;
}

/* ---------------------------------------------------------------- public API */
static uint32_t load_tile(int tile)
{
    int x = tile % ARENA_W, y = tile / ARENA_W;
    uint32_t v = ((x * 7 + y * 13) % 5 == 0) ? 0x3a4a3a : (((x + y) & 1) ? 0x2c3a2c : 0x324232);
    return v;
}

uint32_t client_tile_color(int x, int y)
{
    return tc_get(&cache, y * ARENA_W + x, load_tile);
}

int client_start(int player_id)
{
    if (running) return -1;
    my_id = player_id;
    signal(SIGPIPE, SIG_IGN);
    struct sigaction sa; memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_usr1; sa.sa_flags = SA_RESTART; sigemptyset(&sa.sa_mask);
    sigaction(SIGUSR1, &sa, NULL);

    const char *pol = getenv("G7_CACHE");
    const char *sz = getenv("G7_CACHE_SIZE");
    tc_init(&cache, (pol && !strcmp(pol, "fifo")) ? TC_FIFO : TC_LRU, sz ? atoi(sz) : 64);

    for (int i = 0; i < 40 && in_fd < 0; i++) {            /* the server may start a little later */
        in_fd = open(G7_INPUT_FIFO, O_WRONLY | O_NONBLOCK);
        if (in_fd < 0) usleep(100000);
    }
    if (in_fd < 0) { fprintf(stderr, "client: server is not running (no %s)\n", G7_INPUT_FIFO); return -1; }
    char sp[64], ep[64];
    snprintf(sp, sizeof sp, G7_STATE_FIFO_FMT, player_id);
    snprintf(ep, sizeof ep, G7_EVENT_FIFO_FMT, player_id);
    mkfifo(sp, 0666); mkfifo(ep, 0666);                    /* the server removes them when it stops */
    st_fd = open(sp, O_RDONLY | O_NONBLOCK);
    ev_fd = open(ep, O_RDONLY | O_NONBLOCK);
    if (st_fd < 0 || ev_fd < 0) { fprintf(stderr, "client: cannot open state/event FIFO\n"); return -1; }

    sem_init(&items, 0, 0); sem_init(&slots, 0, RING);
    r_head = r_tail = 0; have_snap = connected = in_room = server_lost = 0; ev_seq = 0; my_room = -1;
    recording = 0;
    if (start_recorder() < 0) fprintf(stderr, "client: replay_recorder not started (recording disabled)\n");

    running = 1;
    pthread_attr_t at; pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 256 * 1024);             /* receiver thread has a 256 KB stack */
    pthread_create(&t_recv, &at, receiver_thread, NULL);
    pthread_attr_destroy(&at);
    pthread_create(&t_send, NULL, sender_thread, NULL);
    client_join();
    return 0;
}

void client_stop(void)
{
    if (in_fd < 0 && st_fd < 0) return;
    client_send(CMD_LEAVE);
    usleep(150000);                                          /* let the sender write it */
    running = 0;
    pthread_join(t_recv, NULL);
    pthread_join(t_send, NULL);
    if (in_fd >= 0) close(in_fd);
    if (st_fd >= 0) close(st_fd);
    if (ev_fd >= 0) close(ev_fd);
    in_fd = st_fd = ev_fd = -1;
    if (rec_fd >= 0) { close(rec_fd); rec_fd = -1; }       /* recorder sees end of file and exits */
    if (rec_pid > 0) { waitpid(rec_pid, NULL, 0); rec_pid = 0; }   /* waitpid when it exits */
}

void client_get_view(ClientView *v)
{
    memset(v, 0, sizeof *v);
    pthread_mutex_lock(&view_lock);
    v->connected = connected; v->in_room = in_room; v->server_lost = server_lost;
    v->recording = recording; v->my_id = my_id; v->ping_ms = ping_ms;
    v->snap = cur; v->have_snap = have_snap; v->last_event = last_ev; v->event_seq = ev_seq;
    pthread_mutex_unlock(&view_lock);
    v->cache_hits = cache.hits; v->cache_misses = cache.misses;
}
