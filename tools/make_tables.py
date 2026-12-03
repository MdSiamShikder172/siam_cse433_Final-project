
"""Generate LaTeX tables DIRECTLY from results.csv and results_mpi.csv.

Usage:  python3 tools/make_tables.py
Output: paper_tables.tex  (paste its contents into the Overleaf .tex file)
No number is typed by hand: every value is read from the benchmark CSVs.
"""
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OMP = ROOT / "results.csv"
MPI = ROOT / "results_mpi.csv"
OUT = ROOT / "paper_tables.tex"

FILTERS = ["point_op", "box_blur", "sobel"]
OMP_IMAGES = ["1024x1024", "2048x2048", "4096x4096"]
MPI_IMAGE = "1024x1024"


def esc(s):
    return s.replace("_", r"\_")


def f3(x):
    return f"{float(x):.3f}"


def load(path):
    with open(path) as f:
        return list(csv.DictReader(f))


omp_rows = load(OMP)
mpi_rows = load(MPI)

omp = {}   
for r in omp_rows:
    omp.setdefault((r["filter"], r["image"], r["mode"]), {})[int(r["threads"])] = r

mpi = {}   
for r in mpi_rows:
    mpi.setdefault((r["filter"], r["image"]), {})[int(r["threads"])] = r


def table(caption, label, header, rows, cols):
    out = ["\\begin{table}[!t]", "\\centering", "\\footnotesize",
           f"\\caption{{{caption}}}", f"\\label{{{label}}}",
           "\\begin{tabular}{|" + "c|" * cols + "}", "\\hline",
           header + " \\\\", "\\hline"]
    out.extend(rows)
    out += ["\\hline", "\\end{tabular}", "\\end{table}", ""]
    return "\n".join(out)


parts = []
parts.append("% === TABLE I: OpenMP execution time (ms) ===")
rows = []
for img in OMP_IMAGES:
    for filt in FILTERS:
        seq = omp[(filt, img, "seq")][1]
        cells = [f3(seq["avg_ms"])]
        for p in (1, 2, 4, 8):
            cells.append(f3(omp[(filt, img, "omp")][p]["avg_ms"]))
        rows.append(f"{esc(filt)} & {esc(img)} & " + " & ".join(cells) + " \\\\")
parts.append(table(
    "Mean execution time in milliseconds (sequential and OpenMP). Each value is "
    "the average of \\texttt{repeats} timed runs (default 5) after one untimed "
    "warm-up, measured with \\texttt{omp\\_get\\_wtime()}.",
    "tab:omp_time",
    "Filter & Image & Seq & $p{=}1$ & $p{=}2$ & $p{=}4$ & $p{=}8$",
    rows, 7))

parts.append("% === TABLE II: OpenMP speedup and efficiency ===")
rows = []
for img in OMP_IMAGES:
    for filt in FILTERS:
        cells = []
        for p in (2, 4, 8):
            cells.append(f3(omp[(filt, img, "omp")][p]["speedup"]))
        for p in (2, 4, 8):
            cells.append(f3(omp[(filt, img, "omp")][p]["efficiency"]))
        rows.append(f"{esc(filt)} & {esc(img)} & " + " & ".join(cells) + " \\\\")
parts.append(table(
    "OpenMP speedup $S(p)=T_1/T_p$ and efficiency $E(p)=S(p)/p$ for "
    "$p=2,4,8$ workers; $T_1$ is the sequential execution time of the same filter.",
    "tab:omp_speedup",
    "Filter & Image & $S_2$ & $S_4$ & $S_8$ & $E_2$ & $E_4$ & $E_8$",
    rows, 8))

parts.append("% === TABLE III: MPI results (1024x1024) ===")
rows = []
for filt in FILTERS:
    for p in (1, 2, 4, 8):
        r = mpi[(filt, MPI_IMAGE)][p]
        rows.append(f"{esc(filt)} & {p} & {f3(r['avg_ms'])} & "
                    f"{f3(r['speedup'])} & {f3(r['efficiency'])} \\\\")
parts.append(table(
    "MPI results on the $1024\\times1024$ input. Time is the slowest rank's "
    "mean measured with \\texttt{MPI\\_Wtime()} and reduced with \\texttt{MPI\\_MAX}; "
    "speedup uses a sequential baseline re-measured on rank 0 in each run.",
    "tab:mpi",
    "Filter & Ranks & Time (ms) & Speedup & Efficiency",
    rows, 5))

parts.append("% === TABLE IV: OpenMP vs MPI speedup at 1024x1024 ===")
rows = []
for filt in FILTERS:
    for p in (2, 4, 8):
        so = omp[(filt, MPI_IMAGE, "omp")][p]["speedup"]
        sm = mpi[(filt, MPI_IMAGE)][p]["speedup"]
        rows.append(f"{esc(filt)} & {p} & {f3(so)} & {f3(sm)} \\\\")
parts.append(table(
    "Speedup comparison on the $1024\\times1024$ image. OpenMP uses the "
    "sequential time in \\texttt{results.csv} as $T_1$; MPI uses the sequential "
    "time measured inside each MPI run.",
    "tab:comparison",
    "Filter & Workers $p$ & OpenMP $S(p)$ & MPI $S(p)$",
    rows, 4))

OUT.write_text("\n".join(parts))
print(f"wrote {OUT}")
