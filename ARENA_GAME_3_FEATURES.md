# Arena Game 3.0 – gameplay update

## Implemented in this source package

- Three server-controlled AI opponents are added to each room when its first human player joins. They pursue the nearest human and fire when aligned with a clear line of sight.
- Human player IDs are reserved to 0–23. AI opponents use IDs 24–26.
- Eight fixed cover blocks are rendered by the Qt client and enforced by the authoritative C server for player movement and bullet collision.
- Three weapons are available: Pistol (25 damage), Rapid (15 damage with a shorter cooldown), and Heavy (40 damage with a longer cooldown).
- Press `E` to cycle to the next weapon and `Q` to cycle backwards. Arrow keys move/aim; Space fires.
- The player HUD displays selected weapon and elapsed match time. The arena shows a winner label when a match ends.

## Build and run on Ubuntu WSL

```bash
sudo apt update
sudo apt install -y build-essential qtbase5-dev qt5-qmake qtchooser git unzip
cd ~/projects/arena-advanced-new/CS325L-A-G07-ArenaGame
chmod +x run.sh
./run.sh
```

Start the server in the Server tab, then connect a human player in the Player tab. The AI opponents appear automatically after the first human joins.

## Still planned, not claimed as implemented

A full title/menu flow, selectable solo-versus-human modes, advanced pathfinding, multiple projectile animation effects, explosion particles, dedicated sound design, and polished win/defeat screens remain future work. The current build uses a simple Qt beep for the match-over event only.

## Architecture note

The server remains authoritative for player movement, bot decisions, weapon cooldowns, damage, and cover collision. The existing OS-lab process, FIFO, thread, synchronization, scheduling, cache, replay, and xv6 components are retained. Because the shared FIFO snapshot structs have changed, rebuild all binaries together using `./run.sh`; do not mix old binaries with this source version.
