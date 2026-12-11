
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent
FILTERS = ["point_op", "box_blur", "sobel"]


def load(name):
    path = ROOT / name
    if not path.exists():
        return []
    with path.open() as f:
        return list(csv.DictReader(f))


cuda_rows = [r for r in load("results_cuda.csv") if r["mode"] == "cuda"]
if not cuda_rows:
    raise SystemExit("no CUDA rows found in results_cuda.csv - run ./benchmark_cuda first")


data = {}
for r in cuda_rows:
    data.setdefault(r["image"], {})[r["filter"]] = (
        float(r["speedup"]), int(r["threads"]), float(r["avg_ms"]))

images = sorted(data, key=lambda s: tuple(map(int, s.split("x"))))
fig, axes = plt.subplots(1, len(images),
                         figsize=(4.4 * len(images), 3.8),
                         constrained_layout=True)
if len(images) == 1:
    axes = [axes]

for ax, img in zip(axes, images):
    names = [f for f in FILTERS if f in data[img]]
    values = [data[img][f][0] for f in names]
    bars = ax.bar(names, values, color=["#4c72b0", "#55a868", "#c44e52"])
    sm = data[img][names[0]][1]
    ax.axhline(1.0, color="k", linestyle="--", linewidth=1, label="seq (=1x)")
    ax.set_title(f"{img}  ({sm} SMs)")
    ax.set_ylabel("Speedup over sequential")
    ax.set_ylim(0, max(values + [1.0]) * 1.2)
    ax.grid(axis="y", alpha=0.3)
    for bar, v in zip(bars, values):
        ax.text(bar.get_x() + bar.get_width() / 2, v,
                f"{v:.2f}x", ha="center", va="bottom", fontsize=8)
    ax.legend(fontsize=8)

fig.suptitle("CUDA speedup over sequential baseline")
fig.savefig(ROOT / "cuda_speedup.png", dpi=150)
plt.close(fig)
print("wrote cuda_speedup.png")


omp_rows = [r for r in load("results.csv")
            if r["mode"] == "omp" and r["image"] == "1024x1024"]
if omp_rows:
    best_omp = {}
    for r in omp_rows:
        f = r["filter"]
        s = float(r["speedup"])
        if f not in best_omp or s > best_omp[f]:
            best_omp[f] = s
    cuda_1024 = data.get("1024x1024", {})
    names = [f for f in FILTERS if f in best_omp and f in cuda_1024]
    if names:
        x = range(len(names))
        fig, ax = plt.subplots(figsize=(6.2, 4.0))
        ax.bar([i - 0.18 for i in x], [best_omp[f] for f in names],
               width=0.36, label="OpenMP (best)")
        ax.bar([i + 0.18 for i in x], [cuda_1024[f][0] for f in names],
               width=0.36, label="CUDA")
        ax.set_xticks(list(x))
        ax.set_xticklabels(names)
        ax.set_ylabel("Speedup over sequential")
        ax.set_title("OpenMP vs CUDA on $1024\\times1024$")
        ax.grid(axis="y", alpha=0.3)
        ax.legend()
        fig.tight_layout()
        fig.savefig(ROOT / "omp_vs_cuda.png", dpi=150)
        plt.close(fig)
        print("wrote omp_vs_cuda.png")
else:
    print("skipped omp_vs_cuda.png (no results.csv OpenMP rows)")
