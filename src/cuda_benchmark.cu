
#if defined(__CUDACC__)
#include <cuda_runtime.h>
#else
#include "cuda_stub.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <time.h>

#include "pgm.h"
#include "filters.h"

typedef void (*filter_fn)(const Image *, Image *);

#define CHECK_CUDA(call) do {                                               \
    cudaError_t err = (call);                                               \
    if (err != cudaSuccess) {                                               \
        fprintf(stderr, "CUDA error at %s:%d: %s\n",                        \
                __FILE__, __LINE__, cudaGetErrorString(err));               \
        exit(1);                                                            \
    }                                                                       \
} while (0)

static __device__ unsigned char clamp255_dev(int v)
{
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (unsigned char)v;
}

__global__ void point_op_kernel(const unsigned char *in, unsigned char *out,
                                 int w, int h)
{
    int x = (int)(blockIdx.x * blockDim.x + threadIdx.x);
    int y = (int)(blockIdx.y * blockDim.y + threadIdx.y);
    if (x >= w || y >= h) return;
    size_t k = (size_t)y * (size_t)w + (size_t)x;
    out[k] = clamp255_dev(((int)in[k] * 110) / 100 + 10);
}

__global__ void box_blur_kernel(const unsigned char *in, unsigned char *out,
                                int w, int h)
{
    int x = (int)(blockIdx.x * blockDim.x + threadIdx.x);
    int y = (int)(blockIdx.y * blockDim.y + threadIdx.y);
    if (x >= w || y >= h) return;
    size_t k = (size_t)y * (size_t)w + (size_t)x;

    
    if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
        out[k] = in[k];
        return;
    }
    const unsigned char *center = in + k;
    int sum = 0;
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            sum += center[dy * w + dx];
        }
    }
    out[k] = (unsigned char)((sum + 4) / 9);
}

__global__ void sobel_kernel(const unsigned char *in, unsigned char *out,
                             int w, int h)
{
    int x = (int)(blockIdx.x * blockDim.x + threadIdx.x);
    int y = (int)(blockIdx.y * blockDim.y + threadIdx.y);
    if (x >= w || y >= h) return;
    size_t k = (size_t)y * (size_t)w + (size_t)x;

    if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
        out[k] = in[k];
        return;
    }
    const unsigned char *up  = in + k - (size_t)w;
    const unsigned char *mid = in + k;
    const unsigned char *dn  = in + k + (size_t)w;

    int gx = -up[-1]  - 2 * up[0]  - up[1]
             + dn[-1]  + 2 * dn[0]  + dn[1];
    int gy = -up[-1]  - 2 * mid[-1] - dn[-1]
             + up[1]   + 2 * mid[1]  + dn[1];
    int mag = (gx < 0 ? -gx : gx) + (gy < 0 ? -gy : gy);
    out[k] = clamp255_dev(mag);
}

typedef enum { F_POINT = 0, F_BOX = 1, F_SOBEL = 2 } FilterId;

#if !defined(__CUDACC__)

typedef void (*kernel_fn)(const unsigned char *, unsigned char *, int, int);

static void launch_cpu(kernel_fn kernel, const unsigned char *d_in,
                       unsigned char *d_out, int w, int h,
                       dim3 grid, dim3 block)
{
    for (unsigned int by = 0; by < grid.y; by++) {
        for (unsigned int bx = 0; bx < grid.x; bx++) {
            for (unsigned int ty = 0; ty < block.y; ty++) {
                for (unsigned int tx = 0; tx < block.x; tx++) {
                    blockIdx  = dim3(bx, by, 0);
                    threadIdx = dim3(tx, ty, 0);
                    blockDim  = block;
                    kernel(d_in, d_out, w, h);
                }
            }
        }
    }
}
#endif

static void launch_filter(FilterId id, const unsigned char *d_in,
                          unsigned char *d_out, int w, int h,
                          dim3 grid, dim3 block)
{
#if defined(__CUDACC__)
    switch (id) {
        case F_POINT: point_op_kernel<<<grid, block>>>(d_in, d_out, w, h); break;
        case F_BOX:   box_blur_kernel <<<grid, block>>>(d_in, d_out, w, h); break;
        case F_SOBEL: sobel_kernel    <<<grid, block>>>(d_in, d_out, w, h); break;
    }
#else
    switch (id) {
        case F_POINT: launch_cpu(point_op_kernel, d_in, d_out, w, h, grid, block); break;
        case F_BOX:   launch_cpu(box_blur_kernel,  d_in, d_out, w, h, grid, block); break;
        case F_SOBEL: launch_cpu(sobel_kernel,     d_in, d_out, w, h, grid, block); break;
    }
#endif
}


static double time_cuda_filter(FilterId id, const Image *in, Image *out,
                               unsigned char *d_in, unsigned char *d_out,
                               dim3 grid, dim3 block, int repeats,
                               double *kernel_ms)
{
    size_t n = (size_t)in->w * (size_t)in->h;

    launch_filter(id, d_in, d_out, in->w, in->h, grid, block);
    CHECK_CUDA(cudaDeviceSynchronize()); 

    cudaEvent_t t0, t1, k0, k1;
    CHECK_CUDA(cudaEventCreate(&t0));
    CHECK_CUDA(cudaEventCreate(&t1));
    CHECK_CUDA(cudaEventCreate(&k0));
    CHECK_CUDA(cudaEventCreate(&k1));

    double total = 0.0, ktotal = 0.0;
    for (int r = 0; r < repeats; r++) {
        float ms = 0.0f, kms = 0.0f;
        CHECK_CUDA(cudaEventRecord(t0, 0));
        CHECK_CUDA(cudaMemcpy(d_in, in->data, n, cudaMemcpyHostToDevice));
        CHECK_CUDA(cudaEventRecord(k0, 0));
        launch_filter(id, d_in, d_out, in->w, in->h, grid, block);
        CHECK_CUDA(cudaEventRecord(k1, 0));
        CHECK_CUDA(cudaMemcpy(out->data, d_out, n, cudaMemcpyDeviceToHost));
        CHECK_CUDA(cudaEventRecord(t1, 0));
        CHECK_CUDA(cudaEventSynchronize(t1));
        CHECK_CUDA(cudaEventElapsedTime(&ms, t0, t1));
        CHECK_CUDA(cudaEventElapsedTime(&kms, k0, k1));
        total += (double)ms;
        ktotal += (double)kms;
    }
    CHECK_CUDA(cudaEventDestroy(t0));
    CHECK_CUDA(cudaEventDestroy(t1));
    CHECK_CUDA(cudaEventDestroy(k0));
    CHECK_CUDA(cudaEventDestroy(k1));

    *kernel_ms = ktotal / repeats;
    return total / repeats;
}

static double time_seq(filter_fn f, const Image *in, Image *out, int repeats)
{
    double total = 0.0;
    f(in, out);                       
    for (int r = 0; r < repeats; r++) {
        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        f(in, out);
        clock_gettime(CLOCK_MONOTONIC, &b);
        total += (double)(b.tv_sec - a.tv_sec) * 1000.0
               + (double)(b.tv_nsec - a.tv_nsec) / 1000000.0;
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

static double amdahl_speedup(double f, int p)
{
    if (p <= 1) return 1.0;
    return 1.0 / ((1.0 - f) + f / (double)p);
}

static double throughput_mps(int w, int h, double ms)
{
    return ms <= 0.0 ? 0.0 : ((double)w * h / 1000000.0) / (ms / 1000.0);
}

static double latency_ns_px(int w, int h, double ms)
{
    return (ms <= 0.0 || w <= 0 || h <= 0) ? 0.0
                                           : ms * 1000000.0 / ((double)w * h);
}

static void ensure_csv_header(void)
{
    const char *hdr = "filter,image,mode,threads,avg_ms,speedup,efficiency,"
                      "amdahl_speedup,throughput_mps,latency_ns_px\n";
    FILE *fp = fopen("results_cuda.csv", "r");
    if (fp) {
        char line[512];
        if (fgets(line, sizeof line, fp) && strstr(line, "amdahl_speedup")) {
            fclose(fp);
            return;
        }
        fclose(fp);
    }
    fp = fopen("results_cuda.csv", "w");
    if (!fp) { perror("results_cuda.csv"); exit(1); }
    if (fputs(hdr, fp) == EOF || fclose(fp) != 0) {
        perror("results_cuda.csv"); exit(1);
    }
}

static void append_row(const char *filter, const char *img, const char *mode,
                       int threads, double ms, double sp, double eff,
                       double amdahl, double throughput, double latency)
{
    FILE *fp = fopen("results_cuda.csv", "a");
    if (!fp) { perror("results_cuda.csv"); exit(1); }
    int failed = fprintf(fp, "%s,%s,%s,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                         filter, img, mode, threads, ms, sp, eff,
                         amdahl, throughput, latency) < 0;
    if (fclose(fp) != 0) failed = 1;
    if (failed) { perror("results_cuda.csv"); exit(1); }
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

    int dev = 0;
    CHECK_CUDA(cudaGetDevice(&dev));
    cudaDeviceProp prop;
    CHECK_CUDA(cudaGetDeviceProperties(&prop, dev));
    int sm_count = prop.multiProcessorCount > 0 ? prop.multiProcessorCount : 1;

    Image *in = pgm_read(path);
    if (!in) return 1;
    Image *outA = img_alloc(in->w, in->h);
    Image *outB = img_alloc(in->w, in->h);
    if (!outA || !outB) {
        fprintf(stderr, "out of memory\n");
        img_free(in); img_free(outA); img_free(outB); return 1;
    }

    size_t n = (size_t)in->w * (size_t)in->h;
    unsigned char *d_in = NULL, *d_out = NULL;
    CHECK_CUDA(cudaMalloc(&d_in, n));
    CHECK_CUDA(cudaMalloc(&d_out, n));
    CHECK_CUDA(cudaMemcpy(d_in, in->data, n, cudaMemcpyHostToDevice));

    dim3 block(16, 16);   
    dim3 grid((in->w + block.x - 1) / block.x,
              (in->h + block.y - 1) / block.y);

    char tag[64];
    snprintf(tag, sizeof tag, "%dx%d", in->w, in->h);

    static const char *names[3] = { "point_op", "box_blur", "sobel" };
    filter_fn seqfns[3] = { point_op_seq, box_blur_seq, sobel_seq };

    int status = 0;
    ensure_csv_header();

    printf("================================================================\n");
    printf(" CUDA BENCHMARK - Sequential vs CUDA (same 3 filters)\n");
    printf("================================================================\n");
    printf(" GPU            : %s (SMs = %d)\n", prop.name, sm_count);
    printf(" INPUT IMAGE    : %s (%dx%d)\n", path, in->w, in->h);
    printf(" REPEATS        : %d\n", repeats);
    printf(" BLOCK SIZE     : %dx%d = %d threads\n",
           block.x, block.y, block.x * block.y);
    printf(" TIMING         : CUDA events; avg_ms = H2D + kernel + D2H\n\n");

    printf("OUTPUT IMAGES (from CUDA kernels):\n");
    for (int fi = 0; fi < 3; fi++) {
        char outname[256];
        snprintf(outname, sizeof outname, "cuda_out_%s_%s.pgm", names[fi], tag);
        launch_filter((FilterId)fi, d_in, d_out, in->w, in->h, grid, block);
        CHECK_CUDA(cudaMemcpy(outB->data, d_out, n, cudaMemcpyDeviceToHost));
        if (!pgm_write(outname, outB)) {
            fprintf(stderr, "pgm_write failed: %s\n", outname);
            status = 1;
        } else {
            printf("   %-9s -> %s\n", names[fi], outname);
        }
    }
    printf("\n");

    printf("BENCHMARK - numbers go to results_cuda.csv:\n");
    printf("filter    | SMs |  avg ms | kernel ms | speedup |  eff  | amdahl |  MP/s  | ns/px | verify\n");
    printf("----------+-----+---------+-----------+---------+-------+--------+--------+-------+-------\n");

    for (int fi = 0; fi < 3; fi++) {
        double tseq = time_seq(seqfns[fi], in, outA, repeats);
        append_row(names[fi], tag, "seq", 1, tseq, 1.0, 1.0, 1.0,
                   throughput_mps(in->w, in->h, tseq),
                   latency_ns_px(in->w, in->h, tseq));

        double kernel_ms = 0.0;
        double tgpu = time_cuda_filter((FilterId)fi, in, outB, d_in, d_out,
                                       grid, block, repeats, &kernel_ms);
        int ok = memcmp(outA->data, outB->data, n) == 0;
        if (!ok) status = 1;

        double sp  = tgpu > 0.0 ? tseq / tgpu : 0.0;
        double eff = sp / (double)sm_count;
        double f   = estimate_serial_fraction(tseq, tgpu, sm_count);
        double amd = amdahl_speedup(f, sm_count);
        double tput = throughput_mps(in->w, in->h, tgpu);
        double lat  = latency_ns_px(in->w, in->h, tgpu);

        if (ok) {
            append_row(names[fi], tag, "cuda", sm_count, tgpu, sp, eff,
                       amd, tput, lat);
        }
        printf("%-9s | %3d | %7.2f | %9.2f | %7.2fx | %5.3f | %6.2fx | %6.2f | %6.2f | %s\n",
               names[fi], sm_count, tgpu, kernel_ms, sp, eff, amd, tput, lat,
               ok ? "OK" : "MISMATCH!");
    }

    printf("\nBENCHMARK RESULTS -> results_cuda.csv\n");
    printf("   columns: filter,image,mode,threads(=SMs),avg_ms,speedup,efficiency,\n");
    printf("            amdahl_speedup,throughput_mps,latency_ns_px\n");

    CHECK_CUDA(cudaFree(d_in));
    CHECK_CUDA(cudaFree(d_out));
    img_free(in); img_free(outA); img_free(outB);
    return status;
}
