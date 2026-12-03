# CSE433 Project — Parallel Image Filtering (OpenMP + MPI)



> **START HERE → `START_HERE.md`** (Banglish guide: which file is `main`,
> reading order, and what to say to sir).
> **THE MAIN FILE IS `src/main.c`** — it contains `main()` of the main program.
> `src/mpi_benchmark.c` and `src/gen_image.c` are separate small programs with
> their own `main()` functions.

**Delivered:** sequential C implementation of all three filters + PGM I/O +
full OpenMP implementation + MPI implementation (row strips, halo exchange,
`MPI_Scatterv`/`MPI_Gatherv`) + benchmark harness with speedup/efficiency
measurement in both `results.csv` (OpenMP) and `results_mpi.csv` (MPI).

---

## ⭐ ONE COMMAND — everything shows in the terminal

```bash
bash show_all.sh 5      
```

This single command builds the code, creates the input image, runs **both**
OpenMP and MPI, and then prints a final summary that answers all three
questions directly:

| Question | Answer printed by `show_all.sh` |
|---|---|
| Input image konta? | `demo.pgm` (1024x1024) |
| Output image konta? | `out_point_op_1024x1024.pgm`, `out_box_blur_1024x1024.pgm`, `out_sobel_1024x1024.pgm` (OpenMP/seq) and `mpi_out_*_1024x1024.pgm` (MPI) |
| Benchmark result konta? | `results.csv` = **OpenMP**, `results_mpi.csv` = **MPI** |

The two programs also label themselves when run alone:

```bash
./benchmark demo.pgm 5                   
mpirun -np 4 ./benchmark_mpi demo.pgm 5   
```

---

## 1. What is here (file guide)

| File | What it does |
|---|---|
| `src/pgm.h`, `src/pgm.c` | Reads/writes binary PGM (P5) grayscale images — no external image library |
| `src/filters.h`, `src/filters.c` | The 3 filters (point operation, 3×3 box blur, Sobel) — each in a `_seq` and an `_omp` version |
| **`src/main.c` (MAIN FILE)** | Timing harness: measures seq vs OpenMP (1/2/4/8 threads), verifies outputs are byte-identical, writes `results.csv`. `main()` is here. |
| `src/gen_image.c` | Generates the synthetic test images (1 MP / 4 MP / 16 MP) |
| `src/mpi_benchmark.c` | MPI version: row strips + halo exchange + gather, writes `results_mpi.csv` |
| `Makefile` | Builds `benchmark`/`gen_image` with `gcc -O2 -fopenmp` and `benchmark_mpi` with `mpicc` |
| **`show_all.sh`** | **One command = build + image + OpenMP + MPI + print what is input/output/which CSV** (`bash show_all.sh 5` or `make show`) |
| `run_benchmark.sh` | Build + generate images + run the OpenMP benchmark over 3 sizes |
| `tools/plot_results.py` | Optional: plots speedup curves from `results.csv` |
| `tools/pgm2png.py` | Optional: converts PGM outputs to PNG for viewing |

## 2. Quick start (on your laptop)

You need `gcc` and `make`.
- **Windows:** easiest is WSL (Ubuntu): `sudo apt install build-essential`.
  Or install MinGW-w64 and use the same commands in its terminal.
- **Mac:** install Xcode command-line tools and run `brew install libomp`.
  The Makefile detects its Homebrew prefix (`OMP_PREFIX` can override it).
- Or simply run it on an IUB lab Linux machine.

```bash
cd siam_cse433_project
bash run_benchmark.sh          
```

This prints a result table in the terminal, writes **`results.csv`**, and saves
sample filtered images `out_<filter>_<size>.pgm`. It takes roughly 2–5 minutes.

Quick single test (5 seconds):

```bash
make
./gen_image 512 512 test.pgm 42
./benchmark test.pgm 3
```

Optional extras:

```bash
python3 tools/plot_results.py          
python3 tools/pgm2png.py out_sobel_1024x1024.pgm   
```

MPI version (needs `openmpi` / `mpich` installed):

```bash
make mpi                                   
mpirun -np 4 ./benchmark_mpi demo.pgm 5    
make test-mpi                              
```

It writes `results_mpi.csv` and sample images `mpi_out_<filter>_<size>.pgm`.
Run it separately with `-np 1, 2, 4, 8` to get a speedup curve across ranks.

## 3. What the numbers mean (matches the proposal)

- **Time** `Tp` (ms) — average parallel execution time for one filter pass.
- **Speedup** `S(p) = T1 / Tp` (sequential time ÷ parallel time with p threads)
- **Efficiency** `E(p) = S(p) / p`
- **Amdahl** — predicted speedup `1 / ((1-f) + f/p)`. The serial fraction `f` is
  estimated from the best measured speedup: `f = (1 - 1/S) / (1 - 1/p)`.
- **Throughput** — `(w*h/10^6) / (Tp/1000)` megapixels per second.
- **Latency** — `Tp * 10^6 / (w*h)` nanoseconds per pixel.
- All seven columns are in both CSVs:
  `filter,image,mode,threads,avg_ms,speedup,efficiency,amdahl_speedup,throughput_mps,latency_ns_px`
- Expected pattern (Section 6 of your proposal):
  - `point_op` is **memory-bound** → speedup stays below linear and drops at 8 threads;
  - `box_blur` / `sobel` do more arithmetic per pixel → better scaling;
  - at 8 threads the **memory bandwidth saturates** → speedup flattens.
- Every row prints `verify OK` = OpenMP output is **byte-identical** to the
  sequential output (checked with `memcmp` inside the program).

## 4. Mini code guide (read once — sir may ask you to explain)

- Each filter has two almost identical functions; the **only difference** in the
  `_omp` version is one line: `#pragma omp parallel for schedule(static)` above
  the outer **row** loop (flat pixel loop for `point_op`). Same algorithm → identical output.
- **Why rows?** Every row has the same amount of work and rows are independent,
  so scheduling is trivial and there is no write conflict (each thread writes
  different rows of `out`).
- **Why `schedule(static)`?** The work per row is uniform, so static chunking
  has the lowest scheduling overhead (this also matches the OpenMP survey
  reference in your proposal's related work).
- **Borders:** the 3×3 kernels are applied only to interior pixels; the 1-pixel
  border is copied as-is, so `seq` and `omp` always agree exactly.
- **Timing:** `omp_get_wtime()`; measurements average several runs after an
  untimed warm-up. Dynamic teams are disabled; actual team sizes are recorded.
- **Tests:** `make test` checks independent filter references, tiny images,
  malformed inputs, PGM normalization, and deterministic image generation.
- **PGM:** 8-bit P5 input; max values below 255 are normalized to 255.

## 5. Before you email sir (checklist)

- [ ] Run `bash run_benchmark.sh` on **your own laptop** and keep the terminal open
- [ ] Screenshot the result table (or attach `results.csv`)
- [ ] Convert and look at one filtered image (`out_box_blur_*.pgm`, `out_sobel_*.pgm`)
- [ ] Read section 4 once so you can explain the code
- [ ] Send the email (draft in `email_draft.txt`)

## 6. MPI design (implemented)

Row-strip decomposition of the image across processes:
- `MPI_Scatterv` distributes horizontal strips (remainder rows go to the first ranks).
- For the 3×3 kernels, **one halo row is exchanged with each neighbour** via
  `MPI_Sendrecv` (different tags for "first row" and "last row" → no mix-up,
  no deadlock). `point_op` needs no neighbours, but uses the same code path.
- The outermost rows of the **whole** image are restored from the input after
  gather, exactly like the sequential border copy.
- `MPI_Gatherv` collects the strips on rank 0, which checks byte-identical
  output with `memcmp` and appends `results_mpi.csv`.
- Speedup uses `MPI_Wtime()` and the **slowest rank's** time (`MPI_Reduce` MAX).

For small images MPI is slower than OpenMP/sequential because of process startup
and communication overhead — expected; use the large images for the comparison.
