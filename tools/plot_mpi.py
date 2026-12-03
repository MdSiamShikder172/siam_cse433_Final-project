
"""Plot MPI speedup and an OpenMP-vs-MPI comparison, from the benchmark CSVs.

Usage:  python3 tools/plot_mpi.py
Output: mpi_speedup.png, omp_vs_mpi.png
"""
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent


def load(name):
    with open(ROOT / name) as f:
        return list(csv.DictReader(f))


mpi_rows = load("results_mpi.csv")
omp_rows = load("results.csv")
FILTERS = ["point_op", "box_blur", "sobel"]

# --- Fig: MPI speedup vs ranks ------------------------------------------------
mpi = {}
for r in mpi_rows:
    mpi.setdefault(r["filter"], {})[int(r["threads"])] = float(r["speedup"])

fig, ax = plt.subplots(figsize=(5.2, 4.0))
for filt in FILTERS:
    pts = sorted(mpi[filt].items())
    ax.plot([p for p, _ in pts], [s for _, s in pts], marker="o", label=filt)
ax.plot([1, 2, 4, 8], [1, 2, 4, 8], "k--", linewidth=1, label="ideal")
ax.set_xlabel("MPI ranks")
ax.set_ylabel("Speedup")
ax.set_xticks([1, 2, 4, 8])
ax.set_title("MPI speedup ($1024\\times1024$)")
ax.grid(alpha=0.3)
ax.legend(fontsize=8)
fig.tight_layout()
fig.savefig(ROOT / "mpi_speedup.png", dpi=150)
plt.close(fig)


omp = {}
for r in omp_rows:
    if r["image"] == "1024x1024" and r["mode"] == "omp":
        omp.setdefault(r["filter"], {})[int(r["threads"])] = float(r["speedup"])

fig, axes = plt.subplots(1, 3, figsize=(10.5, 3.6), sharey=True,
                         constrained_layout=True)
p_list = [2, 4, 8]
for ax, filt in zip(axes, FILTERS):
    x = range(len(p_list))
    ax.bar([i - 0.18 for i in x], [omp[filt][p] for p in p_list],
           width=0.36, label="OpenMP")
    ax.bar([i + 0.18 for i in x], [mpi[filt][p] for p in p_list],
           width=0.36, label="MPI")
    ax.set_xticks(list(x))
    ax.set_xticklabels([str(p) for p in p_list])
    ax.set_title(filt)
    ax.grid(axis="y", alpha=0.3)
axes[0].set_ylabel("Speedup")
axes[0].legend(fontsize=8)
fig.suptitle("OpenMP vs MPI speedup on $1024\\times1024$")
fig.savefig(ROOT / "omp_vs_mpi.png", dpi=150)
plt.close(fig)

print("wrote mpi_speedup.png, omp_vs_mpi.png")
