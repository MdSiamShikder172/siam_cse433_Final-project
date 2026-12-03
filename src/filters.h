
#ifndef FILTERS_H
#define FILTERS_H

#include "pgm.h"


void point_op_seq(const Image *in, Image *out);
void point_op_omp(const Image *in, Image *out);

void box_blur_seq(const Image *in, Image *out);
void box_blur_omp(const Image *in, Image *out);


void sobel_seq(const Image *in, Image *out);
void sobel_omp(const Image *in, Image *out);

#endif
