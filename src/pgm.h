#ifndef PGM_H
#define PGM_H


typedef struct {
    int w, h;
    unsigned char *data;   
} Image;

Image *img_alloc(int w, int h);
void   img_free(Image *img);

Image *pgm_read(const char *path);
int    pgm_write(const char *path, const Image *img);

#endif
