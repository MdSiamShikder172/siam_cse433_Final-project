# START HERE —Sir-er prosno: "Main file konta?" 

## ✅ UTTOR: **`src/main.c`** — eta-i main file.

Ei file-e-i `main()` ache. Prothome eta khulo, tarpor niche-r order-e baki gulo dekho.

---

## ⭐ EKTA COMMAND-E SOB KICHU DEKHA (input/output/result)

Terminal-e shudhu ekta likhe Enter chapun — build, image banao, **OpenMP ar MPI
duoto chalao**, ar ekta clear summary dekhao:

```bash
bash show_all.sh 5        
```

Terminal-e ei gulo dekha jabe:

| Prosno | Uttor (terminal-e print hoy) |
|---|---|
| Input image konta? | `INPUT IMAGE ........ demo.pgm (1024x1024)` |
| Output image konta? | `out_point_op_1024x1024.pgm`, `out_box_blur_1024x1024.pgm`, `out_sobel_1024x1024.pgm` (OpenMP/seq) ar `mpi_out_*_1024x1024.pgm` (MPI) |
| Point-op/sobel konta? | Protita output-er age filter-er nam likha thake: `point_op -> out_point_op_...` |
| Benchmark result konta? | `results.csv` = **OpenMP**, `results_mpi.csv` = **MPI** |

Alada-alada chalale-o program gulo nije-i label print kore:

```bash
./benchmark demo.pgm 5                    # INPUT IMAGE + OUTPUT IMAGES + "OPENMP run -> results.csv"
mpirun -np 4 ./benchmark_mpi demo.pgm 5   # INPUT IMAGE + OUTPUT IMAGES + "MPI run -> results_mpi.csv"
```

---

## 1. KIn 3 ta `main()` ache? (sir-er confusion eta-i)

| Program | Source file | `main()`? | Ki kore | Chalano |
|---|---|---|---|---|
| **Main program** | **`src/main.c`** | ✅ Haa | Sequential + OpenMP benchmark | `./benchmark demo.pgm 5` |
| MPI program | `src/mpi_benchmark.c` | ✅ Haa (alada program) | MPI benchmark | `mpirun -np 4 ./benchmark_mpi demo.pgm 5` |
| Choto helper | `src/gen_image.c` | ✅ Haa (alada program) | Test image banao | `./gen_image 1024 1024 demo.pgm 42` |

Ek project-e 3 ta executable thakte pare — tai 3 ta `main()` thaka shababik.
**Amar project-er mukhya file = `src/main.c`.**

---

## 2. Code porar order (sir ke ei order-e dekhao)

```
STEP 1.  src/main.c
         ├── file-er ekdam upor-e ROADMAP comment ache
         ├── main() ta modhyam path-e (line ~75)
         └── bhitor-e // STEP 1, 2, 3, 4, 5 likha ache → khali follow koro

STEP 2.  src/pgm.c
         → image file pora/likha (pgm_read, pgm_write)

STEP 3.  src/filters.c
         → asol kaj: 3 ta filter, each-er seq + omp version

STEP 4.  src/mpi_benchmark.c
         → MPI version (alada program; STEP 1..5 comment ache)

STEP 5.  src/gen_image.c
         → test image generator (alada choto program)
```

Header files (`pgm.h`, `filters.h`) — shudhu declaration; implementation `.c`-e.

---

## 3. Main program-er流动 (ek nosh-e)

```
./benchmark demo.pgm 5
        │
        ▼
  pgm_read()                     ← src/pgm.c
        │
        ▼
  ┌─────────────────────────────────────────┐
  │ 3 ta filter × 2 version                  │  ← src/filters.c
  │   point_op   : seq / omp                  │
  │   box_blur   : seq / omp                  │
  │   sobel      : seq / omp                  │
  └─────────────────────────────────────────┘
        │
        ▼
  memcmp(outA, outB)  →  verify OK
        │
        ▼
  speedup = Tseq / Tomp ;  efficiency = speedup / threads
        │
        ▼
  results.csv  +  out_<filter>_<size>.pgm
```

---

## 4. Compile ar run

```bash
make                                    # benchmark + gen_image banao
./gen_image 1024 1024 demo.pgm 42       # image (age thakle bad dao)
./benchmark demo.pgm 5                  # MAIN PROGRAM

make mpi                                # MPI program
mpirun -np 4 ./benchmark_mpi demo.pgm 5

make test                               # test
make test-mpi                           # MPI test
```

---

## 5. Output kotha jay

| File | Ki |
|---|---|
| `results.csv` | **OpenMP** run-er time, speedup, efficiency, Amdahl, throughput, latency (seq baseline shoho) |
| `results_mpi.csv` | **MPI** run-er time, speedup, efficiency, Amdahl, throughput, latency |
| `out_*.pgm` | Filter-image (OpenMP/seq run-e banao) |
| `mpi_out_*.pgm` | Filter-image (MPI run-e banao) |

---

## 6. Sir-ke ek line-e bolun

> "Sir, main file `src/main.c` — ete-i `main()` ache. Eta image pore, 3 ta filter sequential ar OpenMP diye chalay, dui output `memcmp` diye mile dekhe, tarpor speedup/efficiency `results.csv`-e likhe. Filter gulo `src/filters.c`-e, image I/O `src/pgm.c`-e. MPI ar gen_image — eta dui alada choto program, der nijer `main()` ache."

---

**Mone rakhen:** `main.c` khullei upore ekta **ROADMAP** comment dekha jabe, ar `main()`-er bhitor-e **STEP 1 → STEP 5** likha ache. Sir jekhan-e switch koren, shohoj-e bojhte parben.
