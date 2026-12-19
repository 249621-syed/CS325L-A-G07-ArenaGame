# CS325L-A-G07-ArenaGame — Multiplayer Arena Game (G7)

Top-down shooter. **Member 1** (Syed Mrawet Hussain Shah, 249621): Game Server. **Member 2** (Muhammad Zakaullah Safdar, 249620): Player Client.
One Qt window with two tabs; the modules talk through pipes and FIFOs.

## Build
```
sudo apt install build-essential qtbase5-dev qt5-qmake    # once
make            # server, client, workers, experiments -> ./bin
make qt         # Qt window -> ./bin/g7_arena
```

## Run (from the repository root)
```
./bin/g7_arena          # Server tab: Start. Player tab: Connect. Ctrl+C in the terminal stops everything cleanly.
```
Without Qt: `./bin/g7_server 2` (type `pause 0`, `resume 0`, `end 0`) and, in other terminals, `./bin/g7_client 1`, `./bin/g7_client 2` ... (bot players).
Set `G7_BIN` if you run from another folder. `G7_CACHE=fifo|lru` and `G7_CACHE_SIZE=n` choose the client's tile cache.
Recording: press **Record** in the Player tab (or `kill -USR1 <pid>`); the replay is saved to `/tmp/g7_replay_p<id>_<time>.bin`.

## FIFOs
`/tmp/g7_input_fifo` (all clients -> server) and, **one pair per player**, `/tmp/g7_state_fifo.<id>` and `/tmp/g7_event_fifo.<id>` (server -> that client).
A FIFO read by 4 players would split the snapshots between them, so each player has its own. The server removes all of them on exit.

## Layout
| folder | content |
|---|---|
| `app/` | shared Qt main window (`arena.pro`), `protocol.h`, arena drawing |
| `module1-249621-gameserver/` | `server.c` (threads, signals, rooms, pipes), `cmdsched.c` (RR / SJF), `match_worker.c`, `pickup_spawner.c`, `server_tab.cpp`, `experiment_sched.c` |
| `module2-249620-playerclient/` | `client.c` (threads, semaphores), `tilecache.c` (FIFO / LRU), `replay_recorder.c`, `player_tab.cpp`, `experiment_cache.c` |
| `extra-feature/` | `room_control.c` (setpgid / killpg), `bench_roomstop.c` |
| `xv6/` | original xv6-riscv source (apply the patches below) |
| `patches/` | `member1.patch` (setprio + priority scheduler), `member2.patch` (getcputime + tick counting), `combined.patch` |
| `graphs/` | CSV data and PNG graphs (`make graphs`) |

## xv6
```
cd xv6 && patch -p1 < ../patches/combined.patch
make qemu CPUS=1          # one CPU, otherwise the 3 test processes run in parallel and priority is not visible
$ priotest                # Member 1: children with priority 5, 10, 15 finish in the order 15, 10, 5
$ cputest                 # Member 2: CPU ticks of a busy child; getcputime(9999) is -1
```
Each member's own patch (`member1.patch` / `member2.patch`) also applies to a clean xv6 on its own.

## Experiments (`make graphs`)
M6 Member 1: players 4..32 vs average command wait, RR vs SJF. M6 Member 2: cache size vs misses, FIFO vs LRU.
Extra feature: rooms 1..8 vs time to stop all rooms, `killpg` per room vs `kill` per process.
