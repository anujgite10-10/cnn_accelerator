/*
 * conv3x3_relu.h - Vitis HLS top-level for the 3x3 convolution + ReLU engine.
 *
 * Stream format (AXI4-Stream, 32-bit):
 *   each beat carries 4 uint8 pixels, little-endian (pixel x+0 in bits 7:0),
 *   row-major, width/4 beats per row, TLAST on the final beat of the frame.
 *
 * Control (AXI4-Lite, bundle "control"): width, height, k0123, k4567,
 * k8_shift, bias, plus ap_ctrl_hs start/done/idle and an interrupt.
 */
#ifndef CONV3X3_RELU_H
#define CONV3X3_RELU_H

#include <stdint.h>
#include <ap_axi_sdata.h>
#include <hls_stream.h>

#define CONV_MAX_WIDTH   256                  /* pixels, multiple of 4 */
#define CONV_MAX_WPR     (CONV_MAX_WIDTH / 4) /* 32-bit words per row  */
#define CONV_PIX_PER_BEAT 4

typedef ap_axiu<32, 0, 0, 0> axis_t;

void conv3x3_relu(hls::stream<axis_t> &s_in,
                  hls::stream<axis_t> &s_out,
                  uint32_t width,     /* multiple of 4, 4..CONV_MAX_WIDTH */
                  uint32_t height,    /* >= 1                            */
                  uint32_t k0123,     /* int8 k[0..3], k[0] in bits 7:0  */
                  uint32_t k4567,     /* int8 k[4..7]                    */
                  uint32_t k8_shift,  /* int8 k[8] bits 7:0, shift 12:8  */
                  int32_t  bias);

#endif
