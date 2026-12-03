
#include "pgm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <limits.h>
#include <errno.h>

Image *img_alloc(int w, int h)
{
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / (size_t)h) return NULL;
    Image *img = (Image *)malloc(sizeof(Image));
    if (!img) return NULL;
    img->w = w;
    img->h = h;
    img->data = (unsigned char *)malloc((size_t)w * (size_t)h);
    if (!img->data) { free(img); return NULL; }
    return img;
}

void img_free(Image *img)
{
    if (img) { free(img->data); free(img); }
}


static int read_token(FILE *f, char *buf, size_t cap)
{
    int c;
    for (;;) {
        c = fgetc(f);
        if (c == EOF) return 0;
        if (c == '#') {
            while ((c = fgetc(f)) != EOF && c != '\n') {}
            if (c == EOF) return 0;
            continue;
        }
        if (!isspace(c)) break;
    }
    size_t n = 0;
    while (c != EOF && !isspace(c)) {
        if (n + 1 >= cap) return 0;
        buf[n++] = (char)c;
        c = fgetc(f);
    }
    
    if (c == '\r') {
        c = fgetc(f);
        if (c != '\n' && c != EOF) ungetc(c, f);
    }
    buf[n] = '\0';
    return n > 0 && c != EOF;
}

static int read_positive_int(FILE *f, int *value)
{
    char tok[64], *end;
    if (!read_token(f, tok, sizeof tok)) return 0;
    errno = 0;
    long n = strtol(tok, &end, 10);
    if (errno || *end || n <= 0 || n > INT_MAX) return 0;
    *value = (int)n;
    return 1;
}

Image *pgm_read(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "pgm_read: cannot open %s\n", path); return NULL; }

    char tok[64];
    if (!read_token(f, tok, sizeof tok) || strcmp(tok, "P5") != 0) {
        fprintf(stderr, "pgm_read: %s is not a binary PGM (P5) file\n", path);
        fclose(f); return NULL;
    }
    int w, h, maxval;
    if (!read_positive_int(f, &w) || !read_positive_int(f, &h) ||
        !read_positive_int(f, &maxval)) { fclose(f); return NULL; }

    if (w <= 0 || h <= 0 || maxval <= 0 || maxval > 255) {
        fprintf(stderr, "pgm_read: unsupported header (w=%d h=%d maxval=%d)\n", w, h, maxval);
        fclose(f); return NULL;
    }

    Image *img = img_alloc(w, h);
    if (!img) { fclose(f); return NULL; }

    if (fread(img->data, 1, (size_t)w * (size_t)h, f) != (size_t)w * (size_t)h) {
        fprintf(stderr, "pgm_read: unexpected EOF in %s\n", path);
        img_free(img); fclose(f); return NULL;
    }
    size_t n = (size_t)w * (size_t)h;
    for (size_t i = 0; i < n; i++) {
        if (img->data[i] > maxval) {
            img_free(img); fclose(f); return NULL;
        }
        img->data[i] = (unsigned char)((img->data[i] * 255 + maxval / 2) / maxval);
    }
    fclose(f);
    return img;
}

int pgm_write(const char *path, const Image *img)
{
    if (!img || !img->data || img->w <= 0 || img->h <= 0 ||
        (size_t)img->w > SIZE_MAX / (size_t)img->h) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "pgm_write: cannot open %s\n", path); return 0; }
    if (fprintf(f, "P5\n%d %d\n255\n", img->w, img->h) < 0) {
        fclose(f); return 0;
    }
    if (fwrite(img->data, 1, (size_t)img->w * (size_t)img->h, f)
        != (size_t)img->w * (size_t)img->h) {
        fprintf(stderr, "pgm_write: short write to %s\n", path);
        fclose(f); return 0;
    }
    return fclose(f) == 0;
}
