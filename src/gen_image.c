

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <limits.h>
#include "pgm.h"

static unsigned char clamp255(int v)
{
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (unsigned char)v;
}

int main(int argc, char **argv)
{
    if (argc < 4 || argc > 5) {
        fprintf(stderr, "usage: %s <width> <height> <out.pgm> [seed]\n", argv[0]);
        return 1;
    }
    long dims[2];
    for (int k = 0; k < 2; k++) {
        char *end;
        errno = 0;
        dims[k] = strtol(argv[k + 1], &end, 10);
        if (errno || end == argv[k + 1] || *end || dims[k] < 1 || dims[k] > INT_MAX) {
            fprintf(stderr, "dimensions must be positive integers up to INT_MAX\n"); return 1;
        }
    }
    int w = (int)dims[0], h = (int)dims[1];
    uint32_t s = 42u;
    if (argc == 5) {
        char *end;
        errno = 0;
        unsigned long seed = strtoul(argv[4], &end, 10);
        if (errno || argv[4][0] == '-' || end == argv[4] || *end || seed > UINT32_MAX) {
            fprintf(stderr, "seed must be an unsigned 32-bit integer\n"); return 1;
        }
        s = (uint32_t)seed;
    }
    if (s == 0) s = 1;

    Image *img = img_alloc(w, h);
    if (!img) { fprintf(stderr, "out of memory\n"); return 1; }

    int cx = (int)(3LL * w / 4), cy = (int)(3LL * h / 4);
    int64_t r2 = (int64_t)(h / 8) * (h / 8);

    for (int i = 0; i < h; i++) {
        for (int j = 0; j < w; j++) {
          
            s = s * 1664525u + 1013904223u;
            int v = (int)((s >> 16) % 41u) - 20;

            v += (int)((int64_t)j * 255 / (w > 1 ? w - 1 : 1)); 

            if (i >= h / 4 && i < h / 3 && j >= w / 4 && j < w / 3)
                v += 120;                                    
            if (i >= h / 2 && i < 5LL * h / 8 && j >= w / 8 && j < w / 4)
                v -= 90;                                     
            int64_t dx = (int64_t)j - cx, dy = (int64_t)i - cy;
            if (dx * dx + dy * dy <= r2)
                v += 150;                                    
            if (abs(i - j) < 3)
                v = 255 - v;                                 

            img->data[(size_t)i * w + j] = clamp255(v);
        }
    }

    if (!pgm_write(argv[3], img)) { img_free(img); return 1; }
    printf("wrote %s (%dx%d)\n", argv[3], w, h);
    img_free(img);
    return 0;
}
