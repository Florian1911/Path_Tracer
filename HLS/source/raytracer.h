#ifndef RAYTRACER_H
#define RAYTRACER_H

#include <ap_int.h>
#include <hls_stream.h>
#include <ap_axi_sdata.h>
#include <cmath>

typedef ap_axiu<32, 0, 0, 0> pixel_axis_t;

int compute(hls::stream<pixel_axis_t> &out_stream, int width, int height, int samples_per_pixel);

#endif