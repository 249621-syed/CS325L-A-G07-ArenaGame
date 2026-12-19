# Draws the three experiment graphs from the CSV files (make graphs).
import csv
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

def read(name):
    with open(f"graphs/{name}.csv") as f:
        rows = list(csv.reader(f))
    return rows[0], [[float(v) for v in r] for r in rows[1:]]

def plot(name, title, xlabel, ylabel, labels, out):
    head, rows = read(name)
    xs = [r[0] for r in rows]
    plt.figure(figsize=(6, 4))
    for i, lab in enumerate(labels, start=1):
        plt.plot(xs, [r[i] for r in rows], marker="o", label=lab)
    plt.title(title); plt.xlabel(xlabel); plt.ylabel(ylabel); plt.grid(alpha=.3); plt.legend()
    plt.tight_layout(); plt.savefig(f"graphs/{out}.png", dpi=150); plt.close()

plot("sched", "M6 Member 1: Round Robin vs Shortest Job First", "number of players", "average command wait (ms)",
     ["Round Robin", "Shortest Job First"], "m6_member1_sched")
plot("cache", "M6 Member 2: FIFO vs LRU tile cache", "cache size (tiles)", "cache misses",
     ["FIFO", "LRU"], "m6_member2_cache")
plot("roomstop", "Extra feature: time to stop all rooms", "rooms running", "time to stop all rooms (ms)",
     ["killpg (one per room)", "kill (one per process)"], "extra_roomstop")
print("graphs written")
