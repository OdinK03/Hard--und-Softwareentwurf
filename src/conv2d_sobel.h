#ifndef CONV2D_SOBEL_H_
#define CONV2D_SOBEL_H_

#include <hls_stream.h>
#include <ap_axi_sdata.h>
#include <ap_int.h>

#define WIDTH   640
#define HEIGHT  480

typedef ap_axis<32, 0, 0, 0>  axis_t;
typedef ap_uint<8>            pixel_t;
typedef ap_int<8>             coef_t;
typedef ap_int<20>            acc_t;

void conv2d_sobel(
    hls::stream<axis_t> &in_stream,
    hls::stream<axis_t> &out_stream,
    coef_t  kernel_x[9],   // Koeffizienten für Gx
    coef_t  kernel_y[9],   // Koeffizienten für Gy
    ap_uint<4> shift
);

#endif
