

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <omp.h>
#include <errno.h>
#include <limits.h>
#include "pgm.h"
#include "filters.h"

static double now_ms(void)
{
    return omp_get_wtime() * 1000.0;
}

typedef void (*filter_fn)(const Image *, Image *);

static double time_runs(filter_fn f, const Image *in, Image *out, int repeats)
{
    double total = 0.0;
    f(in, out); 
    for (int r = 0; r < repeats; r++) {
        double t0 = now_ms();
        f(in, out);
        double t1 = now_ms();
        total += (t1 - t0);
    }
    return total / repeats;
}


static double estimate_serial_fraction(double seq_ms, double par_ms, int p)
{
    if (p <= 1 || par_ms <= 0.0 || seq_ms <= par_ms) return 0.0;
    double sp = seq_ms / par_ms;
    double f = (1.0 - 1.0 / sp) / (1.0 - 1.0 / (double)p);
    if (f < 0.0) f = 0.0;
    if (f > 0.99) f = 0.99;
    return f;
}

static double amdahl_speedup(double serial_fraction, int p)
{
    if (p <= 1) return 1.0;
    return 1.0 / ((1.0 - serial_fraction) + serial_fraction / (double)p);
}


static double throughput_mps(int w, int h, double ms)
{
    if (ms <= 0.0) return 0.0;
    return ((double)w * h / 1000000.0) / (ms / 1000.0);
}

static double latency_ns_px(int w, int h, double ms)
{
    if (ms <= 0.0 || w <= 0 || h <= 0) return 0.0;
    return ms * 1000000.0 / ((double)w * h);
}

static void ensure_csv_header(void)
{
    const char *hdr = "filter,image,mode,threads,avg_ms,speedup,efficiency,"
                      "amdahl_speedup,throughput_mps,latency_ns_px\n";
    FILE *fp = fopen("results.csv", "r");
    if (fp) {
        char line[512];
        if (fgets(line, sizeof line, fp) && strstr(line, "amdahl_speedup")) {
            fclose(fp);
            return;                       
        }
        fclose(fp);
        
    }
    fp = fopen("results.csv", "w");
    if (!fp) { perror("results.csv"); exit(1); }
    int failed = fputs(hdr, fp) == EOF;
    if (fclose(fp) != 0) failed = 1;
    if (failed) { perror("results.csv"); exit(1); }
}

static void append_row(const char *filter, const char *img, const char *mode,
                       int threads, double ms, double sp, double eff,
                       double amdahl, double throughput, double latency)
{
    FILE *fp = fopen("results.csv", "a");
    if (!fp) { perror("results.csv"); exit(1); }
    int failed = fprintf(fp, "%s,%s,%s,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                         filter, img, mode, threads, ms, sp, eff,
                         amdahl, throughput, latency) < 0;
    if (fclose(fp) != 0) failed = 1;
    if (failed) { perror("results.csv"); exit(1); }
}


int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: %s <image.pgm> [repeats]\n", argv[0]);
        return 1;
    }
    const char *path = argv[1];
    int repeats = 5;
    if (argc == 3) {
        char *end;
        errno = 0;
        long n = strtol(argv[2], &end, 10);
        if (errno || end == argv[2] || *end || n < 1 || n > INT_MAX) {
            fprintf(stderr, "repeats must be a positive integer\n"); return 1;
        }
        repeats = (int)n;
    }
    
    omp_set_dynamic(0);

    
    Image *in = pgm_read(path);
    if (!in) return 1;
    Image *outA = img_alloc(in->w, in->h);   
    Image *outB = img_alloc(in->w, in->h);   
    if (!outA || !outB) {
        fprintf(stderr, "out of memory\n");
        img_free(in); img_free(outA); img_free(outB); return 1;
    }
    int status = 0;

    char tag[64];
    snprintf(tag, sizeof tag, "%dx%d", in->w, in->h);

    
    
    struct { const char *name; filter_fn seq; filter_fn omp; } F[3] = {
        { "point_op", point_op_seq, point_op_omp },
        { "box_blur", box_blur_seq, box_blur_omp },
        { "sobel",    sobel_seq,    sobel_omp    },
    };

    int threads_list[4] = { 1, 2, 4, 8 };
    ensure_csv_header();

    printf("================================================================\n");
    printf(" MAIN PROGRAM  -  Sequential + OpenMP benchmark\n");
    printf("================================================================\n");
    printf(" INPUT IMAGE   : %s (%dx%d)\n", path, in->w, in->h);
    printf(" REPEATS       : %d\n", repeats);
    printf(" CORES VISIBLE : %d\n\n", omp_get_max_threads());

    
    printf("OUTPUT IMAGES (one per filter, from the sequential version):\n");
    for (int fi = 0; fi < 3; fi++) {
        char outname[256];
        snprintf(outname, sizeof outname, "out_%s_%s.pgm", F[fi].name, tag);
        F[fi].seq(in, outA);
        if (!pgm_write(outname, outA)) {
            img_free(in); img_free(outA); img_free(outB); return 1;
        }
        printf("   %-9s -> %s\n", F[fi].name, outname);
    }
    printf("\n");

    
    printf("BENCHMARK - this is the OPENMP run (numbers go to results.csv):\n");
    printf("filter    | thr |  time ms | speedup |  eff  | amdahl |  MP/s  | ns/px | verify  \n");
    printf("---------+-----+----------+---------+-------+--------+--------+-------+---------\n");
    for (int fi = 0; fi < 3; fi++) {
        double tseq = time_runs(F[fi].seq, in, outA, repeats);  
        append_row(F[fi].name, tag, "seq", 1, tseq, 1.0, 1.0, 1.0,
                   throughput_mps(in->w, in->h, tseq),
                   latency_ns_px(in->w, in->h, tseq));

        double tpar[4];
        int actuals[4], oks[4];
        for (int ti = 0; ti < 4; ti++) {
            int p = threads_list[ti];
            omp_set_num_threads(p);
            int actual = 1;
            #pragma omp parallel
            {
                #pragma omp single
                actual = omp_get_num_threads();
            }
            tpar[ti] = time_runs(F[fi].omp, in, outB, repeats);  
            actuals[ti] = actual;
            oks[ti] = memcmp(outA->data, outB->data,
                             (size_t)in->w * (size_t)in->h) == 0;
        }

        
        double best_sp = 1.0, best_tpar = tseq;
        int best_p = 2;
        for (int ti = 0; ti < 4; ti++) {
            double sp = tpar[ti] > 0.0 ? tseq / tpar[ti] : 0.0;
            if (sp > best_sp) {
                best_sp = sp; best_tpar = tpar[ti]; best_p = actuals[ti];
            }
        }
        double f = estimate_serial_fraction(tseq, best_tpar, best_p);

        for (int ti = 0; ti < 4; ti++) {
            int ok = oks[ti];
            int actual = actuals[ti];
            if (!ok) status = 1;
            double sp   = tpar[ti] > 0.0 ? tseq / tpar[ti] : 0.0;
            double eff  = sp / actual;
            double amd  = amdahl_speedup(f, actual);
            double tput = throughput_mps(in->w, in->h, tpar[ti]);
            double lat  = latency_ns_px(in->w, in->h, tpar[ti]);
            if (ok) append_row(F[fi].name, tag, "omp", actual, tpar[ti], sp, eff,
                               amd, tput, lat);
            printf("%-9s | %3d | %8.2f | %7.2fx | %5.2f | %6.2fx | %6.2f | %6.2f | verify %s\n",
                   F[fi].name, actual, tpar[ti], sp, eff, amd, tput, lat,
                   ok ? "OK" : "MISMATCH!");
        }
        printf("\n");
    }

    printf("BENCHMARK RESULTS -> results.csv  (= OpenMP + sequential baseline)\n");
    printf("   (results_mpi.csv is the MPI program's file, written by benchmark_mpi)\n");
    img_free(in); img_free(outA); img_free(outB);
    return status;
}
