

#include "filters.h"
#include <string.h>
#include <stdlib.h>

static unsigned char clamp255(int v)
{
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (unsigned char)v;
}


static void copy_border(const Image *in, Image *out)
{
    int w = in->w, h = in->h;
    memcpy(out->data, in->data, (size_t)w);
    memcpy(out->data + (size_t)(h - 1) * w, in->data + (size_t)(h - 1) * w, (size_t)w);
    for (int i = 1; i < h - 1; i++) {
        out->data[(size_t)i * w]           = in->data[(size_t)i * w];
        out->data[(size_t)i * w + (w - 1)] = in->data[(size_t)i * w + (w - 1)];
    }
}



void point_op_seq(const Image *in, Image *out)
{
    size_t n = (size_t)in->w * (size_t)in->h;
    for (size_t k = 0; k < n; k++)
        out->data[k] = clamp255((in->data[k] * 110) / 100 + 10);  /* +10% contrast, +10 brightness */
}

void point_op_omp(const Image *in, Image *out)
{
    size_t n = (size_t)in->w * (size_t)in->h;
    #pragma omp parallel for schedule(static)
    for (long long k = 0; k < (long long)n; k++)
        out->data[k] = clamp255((in->data[k] * 110) / 100 + 10);
}


void box_blur_seq(const Image *in, Image *out)
{
    int w = in->w, h = in->h;
    copy_border(in, out);
    for (int i = 1; i < h - 1; i++) {
        const unsigned char *up  = in->data + (size_t)(i - 1) * w;
        const unsigned char *mid = in->data + (size_t) i      * w;
        const unsigned char *dn  = in->data + (size_t)(i + 1) * w;
        unsigned char *dst = out->data + (size_t)i * w;
        for (int j = 1; j < w - 1; j++) {
            int sum = up[j-1] + up[j] + up[j+1]
                    + mid[j-1] + mid[j] + mid[j+1]
                    + dn[j-1] + dn[j] + dn[j+1];
            dst[j] = (unsigned char)((sum + 4) / 9);   
        }
    }
}

void box_blur_omp(const Image *in, Image *out)
{
    int w = in->w, h = in->h;
    copy_border(in, out);
    #pragma omp parallel for schedule(static)
    for (int i = 1; i < h - 1; i++) {
        const unsigned char *up  = in->data + (size_t)(i - 1) * w;
        const unsigned char *mid = in->data + (size_t) i      * w;
        const unsigned char *dn  = in->data + (size_t)(i + 1) * w;
        unsigned char *dst = out->data + (size_t)i * w;
        for (int j = 1; j < w - 1; j++) {
            int sum = up[j-1] + up[j] + up[j+1]
                    + mid[j-1] + mid[j] + mid[j+1]
                    + dn[j-1] + dn[j] + dn[j+1];
            dst[j] = (unsigned char)((sum + 4) / 9);
        }
    }
}



void sobel_seq(const Image *in, Image *out)
{
    int w = in->w, h = in->h;
    copy_border(in, out);
    for (int i = 1; i < h - 1; i++) {
        const unsigned char *up  = in->data + (size_t)(i - 1) * w;
        const unsigned char *mid = in->data + (size_t) i      * w;
        const unsigned char *dn  = in->data + (size_t)(i + 1) * w;
        unsigned char *dst = out->data + (size_t)i * w;
        for (int j = 1; j < w - 1; j++) {
            int gx = -up[j-1] - 2 * up[j] - up[j+1]
                     + dn[j-1] + 2 * dn[j] + dn[j+1];
            int gy = -up[j-1] - 2 * mid[j-1] - dn[j-1]
                     + up[j+1] + 2 * mid[j+1] + dn[j+1];
            int mag = abs(gx) + abs(gy);
            dst[j] = clamp255(mag);
        }
    }
}

void sobel_omp(const Image *in, Image *out)
{
    int w = in->w, h = in->h;
    copy_border(in, out);
    #pragma omp parallel for schedule(static)
    for (int i = 1; i < h - 1; i++) {
        const unsigned char *up  = in->data + (size_t)(i - 1) * w;
        const unsigned char *mid = in->data + (size_t) i      * w;
        const unsigned char *dn  = in->data + (size_t)(i + 1) * w;
        unsigned char *dst = out->data + (size_t)i * w;
        for (int j = 1; j < w - 1; j++) {
            int gx = -up[j-1] - 2 * up[j] - up[j+1]
                     + dn[j-1] + 2 * dn[j] + dn[j+1];
            int gy = -up[j-1] - 2 * mid[j-1] - dn[j-1]
                     + up[j+1] + 2 * mid[j+1] + dn[j+1];
            int mag = abs(gx) + abs(gy);
            dst[j] = clamp255(mag);
        }
    }
}
