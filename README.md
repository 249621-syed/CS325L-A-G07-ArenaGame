# ARENA COMBAT — CS325L-A Group 07

A top-down arena shooter built around the original C server + Qt client OS Lab architecture.

## Game modes
- **Single Player vs AI**: server-controlled bots; select Easy, Normal or Hard in the Server / AI tab before starting the server.
- **Human Multiplayer**: disable bots by selecting Human Multiplayer, then connect human clients to the same server.

The Main Menu provides entry points to both modes. The OS Lab tab summarizes the preserved coursework implementation and explicitly identifies remaining submission gaps.

## Ubuntu 26.04 / WSL2 build
```bash
sudo apt update
sudo apt install -y build-essential qtbase5-dev qt5-qmake make gcc g++ git
make clean
make -j2
make qt
./bin/g7_arena
```
Or run `chmod +x run.sh && ./run.sh`.

## How to start
1. Open **Server / AI**.
2. Choose **Single Player vs AI** and Easy / Normal / Hard, or choose **Human Multiplayer**.
3. Set room count and command scheduling policy.
4. Click **Start**.
5. Open **Player Client**, choose a unique player ID, click **Connect**, then **Join room**.
6. Click the arena to focus it. Arrow keys move/aim; Space shoots; Q/E switch weapons.
7. For another human, start a second client process using a different ID and join the same server.

## Existing OS Lab implementation retained
- Member 1 server module: processes (`fork`/`exec`), room workers, signals, threads, mutexes, semaphores, RR/SJF command scheduling.
- Member 2 client module: sender/receiver threads, replay recorder process, bounded command queue, FIFO/LRU tile cache.
- Shared extra feature: process-group room control using `setpgid` / `killpg`.
- xv6 source and supplied member patches: priority scheduling and CPU-time accounting.
- Experiment programs, CSVs and graph images retained.

## Important submission status
Read `SUBMISSION_STATUS.md` before submission. The supplied archive has only two member modules, while the provided university instructions require three modules/tabs and refer to M1–M7 in a separate project brief. This package does not fabricate Member 3 or claim unverified requirements are complete. Qt build and xv6/QEMU boot must be verified on the target Ubuntu machine.
