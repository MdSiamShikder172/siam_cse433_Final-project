
"""Plot OpenMP speedup curves from results.csv (CSE433 project).

Usage: python3 tools/plot_results.py [results.csv]
Output: speedup_curves.png (one panel per image size)
"""
import csv
import subprocess
import sys
from collections import defaultdict

try:
    import matplotlib
except ImportError:
    sys.exit("Matplotlib is not installed. Run: pip install matplotlib")
matplotlib.use("Agg")
import matplotlib.pyplot as plt

csv_path = sys.argv[1] if len(sys.argv) > 1 else "results.csv"

data = defaultdict(lambda: defaultdict(list))  
with open(csv_path) as f:
    for row in csv.DictReader(f):
        if row["mode"] != "omp":
            continue
        data[row["image"]][row["filter"]].append(
            (int(row["threads"]), float(row["speedup"])))

if not data:
    sys.exit(f"no OpenMP rows found in {csv_path}")

images = sorted(data.keys(), key=lambda size: tuple(map(int, size.split("x"))))
fig, axes = plt.subplots(1, len(images),
                         figsize=(4.6 * len(images), 4.2),
                         constrained_layout=True)
if len(images) == 1:
    axes = [axes]

for ax, img in zip(axes, images):
    for filt, pts in data[img].items():
        
        grouped = defaultdict(list)
        for threads, speedup in pts:
            grouped[threads].append(speedup)
        pts = sorted((p, sum(values) / len(values)) for p, values in grouped.items())
        ax.plot([p for p, _ in pts], [s for _, s in pts],
                marker="o", label=filt)
    ax.plot([1, 2, 4, 8], [1, 2, 4, 8], "k--", linewidth=1, label="ideal")
    ax.set_title(img)
    ax.set_xlabel("Threads")
    ax.set_ylabel("Speedup (seq = 1.0)")
    ax.set_xticks([1, 2, 4, 8])
    ax.grid(alpha=0.3)
    ax.legend(fontsize=8)

fig.suptitle("OpenMP speedup over sequential baseline")
fig.savefig("speedup_curves.png", dpi=150)
print("saved speedup_curves.png")


if sys.platform == "darwin":
    try:
        subprocess.run(["open", "speedup_curves.png"], check=False)
    except OSError:
        pass
