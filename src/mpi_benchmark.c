

#include <stddef.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "pgm.h"
#include "filters.h"


#define TAG_FIRST 11
#define TAG_LAST  12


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

static void ensure_csv_header(const char *path)
{
    const char *hdr = "filter,image,mode,threads,avg_ms,speedup,efficiency,"
                      "amdahl_speedup,throughput_mps,latency_ns_px\n";
    FILE *fp = fopen(path, "r");
    if (fp) {
        char line[512];
        if (fgets(line, sizeof line, fp) && strstr(line, "amdahl_speedup")) {
            fclose(fp);
            return;
        }
        fclose(fp);
        
    }
    fp = fopen(path, "w");
    if (!fp) { perror(path); return; }
    fputs(hdr, fp);
    fclose(fp);
}

static void append_row(const char *path, const char *filter, const char *img,
                       int ranks, double ms, double sp, double eff,
                       double amdahl, double throughput, double latency)
{
    FILE *fp = fopen(path, "a");
    if (!fp) { perror(path); return; }
    fprintf(fp, "%s,%s,mpi,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
            filter, img, ranks, ms, sp, eff, amdahl, throughput, latency);
    fclose(fp);
}


static void distribute_rows(int h, int size, int *counts, int *starts)
{
    int base = h / size, rem = h % size, at = 0;
    for (int r = 0; r < size; r++) {
        counts[r] = base + (r < rem ? 1 : 0);
        starts[r] = at;
        at += counts[r];
    }
}

static void seq_filter(int which, const Image *in, Image *out)
{
    if (which == 0)      point_op_seq(in, out);
    else if (which == 1) box_blur_seq(in, out);
    else                 sobel_seq(in, out);
}


static void mpi_round(int which, Image *lin, Image *lout, Image *gathered,
                      int rank, int size, int count, int w,
                      const int *scounts, const int *displs)
{
    if (rank == 0) {
        memcpy(lin->data, lin->data + w, (size_t)w);              
    } else {
        MPI_Sendrecv(lin->data + w,       w, MPI_UNSIGNED_CHAR, rank - 1, TAG_FIRST,
                     lin->data,           w, MPI_UNSIGNED_CHAR, rank - 1, TAG_LAST,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }
    if (rank == size - 1) {
        memcpy(lin->data + (size_t)(count + 1) * w,
               lin->data + (size_t)count * w, (size_t)w);         
    } else {
        MPI_Sendrecv(lin->data + (size_t)count * w,       w, MPI_UNSIGNED_CHAR, rank + 1, TAG_LAST,
                     lin->data + (size_t)(count + 1) * w, w, MPI_UNSIGNED_CHAR, rank + 1, TAG_FIRST,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }

    seq_filter(which, lin, lout);   

    MPI_Gatherv(lout->data + w, count * w, MPI_UNSIGNED_CHAR,
                rank == 0 ? gathered->data : NULL, scounts, displs,
                MPI_UNSIGNED_CHAR, 0, MPI_COMM_WORLD);
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (argc < 2 || argc > 3) {
        if (rank == 0)
            fprintf(stderr, "usage: mpirun -np P %s <image.pgm> [repeats]\n", argv[0]);
        MPI_Finalize();
        return 1;
    }

    int repeats = 5;
    if (argc == 3) {
        char *end;
        errno = 0;
        long n = strtol(argv[2], &end, 10);
        if (errno || end == argv[2] || *end || n < 1 || n > INT_MAX) {
            if (rank == 0) fprintf(stderr, "repeats must be a positive integer\n");
            MPI_Finalize();
            return 1;
        }
        repeats = (int)n;
    }

    int w = 0, h = 0, ok = 1;
    Image *in = NULL;
    if (rank == 0) {
        in = pgm_read(argv[1]);
        if (!in) {
            ok = 0;
        } else {
            w = in->w; h = in->h;
            if (size > h) {
                fprintf(stderr, "too many ranks (%d) for image height (%d)\n", size, h);
                ok = 0;
            }
        }
    }
    MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (!ok) {
        if (rank == 0 && in) img_free(in);
        MPI_Finalize();
        return 1;
    }
    MPI_Bcast(&w, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&h, 1, MPI_INT, 0, MPI_COMM_WORLD);

    int *counts = malloc((size_t)size * sizeof(int));
    int *starts = malloc((size_t)size * sizeof(int));
    int *scounts = malloc((size_t)size * sizeof(int));
    int *displs = malloc((size_t)size * sizeof(int));
    if (!counts || !starts || !scounts || !displs) {
        fprintf(stderr, "out of memory\n");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    if (rank == 0) distribute_rows(h, size, counts, starts);
    MPI_Bcast(counts, size, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(starts, size, MPI_INT, 0, MPI_COMM_WORLD);
    for (int r = 0; r < size; r++) {
        scounts[r] = counts[r] * w;
        displs[r]  = starts[r] * w;
    }
    int count = counts[rank];

    Image *lin  = img_alloc(w, count + 2);   
    Image *lout = img_alloc(w, count + 2);
    Image *gathered = rank == 0 ? img_alloc(w, h) : NULL;
    Image *ref      = rank == 0 ? img_alloc(w, h) : NULL;
    if (!lin || !lout || (rank == 0 && (!gathered || !ref))) {
        fprintf(stderr, "out of memory\n");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    MPI_Scatterv(rank == 0 ? in->data : NULL, scounts, displs, MPI_UNSIGNED_CHAR,
                 lin->data + w, count * w, MPI_UNSIGNED_CHAR, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        ensure_csv_header("results_mpi.csv");
        printf("filter    | ranks |  time ms | speedup |  eff  | amdahl |  MP/s  | ns/px | verify  \n");
        printf("---------+-------+----------+---------+-------+--------+--------+-------+---------\n");
    }

    const char *names[3] = { "point_op", "box_blur", "sobel" };
    char tag[64];
    snprintf(tag, sizeof tag, "%dx%d", w, h);
    int status = 0;

    for (int fi = 0; fi < 3; fi++) {
        
        mpi_round(fi, lin, lout, gathered, rank, size, count, w, scounts, displs);
        if (rank == 0) seq_filter(fi, in, ref);

        double local_total = 0.0;
        for (int r = 0; r < repeats; r++) {
            double t0 = MPI_Wtime();
            mpi_round(fi, lin, lout, gathered, rank, size, count, w, scounts, displs);
            local_total += (MPI_Wtime() - t0) * 1000.0;   
        }
        local_total /= repeats;
        
        double mpi_ms = 0.0;
        MPI_Reduce(&local_total, &mpi_ms, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

        
        if (rank == 0 && fi != 0) {
            memcpy(gathered->data, in->data, (size_t)w);
            memcpy(gathered->data + (size_t)(h - 1) * w,
                   in->data + (size_t)(h - 1) * w, (size_t)w);
        }

        double seq_ms = 0.0;
        int good = 1;
        if (rank == 0) {
            for (int r = 0; r < repeats; r++) {
                double t0 = MPI_Wtime();
                seq_filter(fi, in, ref);
                seq_ms += (MPI_Wtime() - t0) * 1000.0;   
            }
            seq_ms /= repeats;
            good = memcmp(ref->data, gathered->data, (size_t)w * h) == 0;
        }
        MPI_Bcast(&good, 1, MPI_INT, 0, MPI_COMM_WORLD);
        if (!good) status = 1;

        if (rank == 0) {
            double sp   = mpi_ms > 0.0 ? seq_ms / mpi_ms : 0.0;
            double eff  = sp / size;
            double f    = estimate_serial_fraction(seq_ms, mpi_ms, size);
            double amd  = amdahl_speedup(f, size);
            double tput = throughput_mps(w, h, mpi_ms);
            double lat  = latency_ns_px(w, h, mpi_ms);
            printf("%-9s | %5d | %8.2f | %7.2fx | %5.2f | %6.2fx | %6.2f | %6.2f | verify %s\n",
                   names[fi], size, mpi_ms, sp, eff, amd, tput, lat,
                   good ? "OK" : "MISMATCH!");
            if (good) append_row("results_mpi.csv", names[fi], tag, size,
                                 mpi_ms, sp, eff, amd, tput, lat);
            char outname[256];
            snprintf(outname, sizeof outname, "mpi_out_%s_%s.pgm", names[fi], tag);
            pgm_write(outname, gathered);
        }
    }

    img_free(lin); img_free(lout);
    if (rank == 0) { img_free(gathered); img_free(ref); img_free(in); }
    free(counts); free(starts); free(scounts); free(displs);
    MPI_Finalize();
    return status;
}
