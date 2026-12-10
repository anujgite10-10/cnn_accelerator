/*
 * conv3x3_relu.cpp - Streaming 3x3 convolution + ReLU, 4 pixels per clock.
 *
 * Micro-architecture
 *   - Two line buffers (BRAM, CONV_MAX_WPR x 32 bit) hold the previous two
 *     image rows, so every input pixel is read from the stream exactly once.
 *   - A 3x3-word window register (3 rows x 3 words = 3 x 12 pixels) slides
 *     one word per clock; the centre word plus one pixel on each side gives
 *     the 3x6 pixel neighbourhood needed by 4 adjacent output pixels.
 *   - 4 parallel MAC lanes x 9 taps = 36 multiplies per clock, accumulated
 *     in int32, then ReLU, shift and saturation to uint8.
 *   - The loop over (height+1) x (width/4+1) positions is pipelined at II=1;
 *     the extra row/word flush the window and implement zero padding.
 *
 * Output pixel (y, x) is emitted when input word (y+1, x/4+1) arrives,
 * i.e. the engine has a latency of one row plus one word.
 */
#include "conv3x3_relu.h"

static inline uint8_t byte_of(uint32_t w, int i)
{
#pragma HLS INLINE
    return (uint8_t)(w >> (8 * i));
}

void conv3x3_relu(hls::stream<axis_t> &s_in,
                  hls::stream<axis_t> &s_out,
                  uint32_t width, uint32_t height,
                  uint32_t k0123, uint32_t k4567, uint32_t k8_shift,
                  int32_t bias)
{
#pragma HLS INTERFACE mode=axis      port=s_in
#pragma HLS INTERFACE mode=axis      port=s_out
#pragma HLS INTERFACE mode=s_axilite port=width    bundle=control
#pragma HLS INTERFACE mode=s_axilite port=height   bundle=control
#pragma HLS INTERFACE mode=s_axilite port=k0123    bundle=control
#pragma HLS INTERFACE mode=s_axilite port=k4567    bundle=control
#pragma HLS INTERFACE mode=s_axilite port=k8_shift bundle=control
#pragma HLS INTERFACE mode=s_axilite port=bias     bundle=control
#pragma HLS INTERFACE mode=s_axilite port=return   bundle=control

    /* Unpack coefficients once per frame. */
    int8_t k[9];
#pragma HLS ARRAY_PARTITION variable=k complete
    k[0] = (int8_t)(k0123);       k[1] = (int8_t)(k0123 >> 8);
    k[2] = (int8_t)(k0123 >> 16); k[3] = (int8_t)(k0123 >> 24);
    k[4] = (int8_t)(k4567);       k[5] = (int8_t)(k4567 >> 8);
    k[6] = (int8_t)(k4567 >> 16); k[7] = (int8_t)(k4567 >> 24);
    k[8] = (int8_t)(k8_shift);
    const unsigned shift = (k8_shift >> 8) & 0x1F;

    const uint32_t wpr = width / CONV_PIX_PER_BEAT;   /* words per row */

    /* line0 = row y-2, line1 = row y-1 (relative to the incoming row y). */
    static uint32_t line0[CONV_MAX_WPR];
    static uint32_t line1[CONV_MAX_WPR];
#pragma HLS BIND_STORAGE variable=line0 type=ram_2p impl=bram
#pragma HLS BIND_STORAGE variable=line1 type=ram_2p impl=bram
#pragma HLS DEPENDENCE variable=line0 inter false
#pragma HLS DEPENDENCE variable=line1 inter false

    uint32_t win[3][3];   /* [row: top,mid,bot][word: left,centre,right] */
#pragma HLS ARRAY_PARTITION variable=win complete dim=0

    const uint32_t total = (height + 1) * (wpr + 1);
    uint32_t y = 0, j = 0;

frame_loop:
    for (uint32_t it = 0; it < total; it++) {
#pragma HLS PIPELINE II=1
#pragma HLS LOOP_TRIPCOUNT min=20 max=16705 avg=4225

        /* 1. Fetch the new column of words (zero outside the image). */
        const bool in_img = (y < height) && (j < wpr);
        uint32_t bot = 0, mid = 0, top = 0;
        if (in_img) bot = (uint32_t)s_in.read().data;
        if (j < wpr) {
            mid = (y >= 1) ? line1[j] : 0;
            top = (y >= 2) ? line0[j] : 0;
            line0[j] = mid;
            line1[j] = bot;
        }

        /* 2. Slide the window; reset it at the start of each row. */
        for (int r = 0; r < 3; r++) {
#pragma HLS UNROLL
            win[r][0] = (j == 0) ? 0u : win[r][1];
            win[r][1] = (j == 0) ? 0u : win[r][2];
        }
        win[0][2] = top; win[1][2] = mid; win[2][2] = bot;

        /* 3. Compute 4 outputs for word (j-1) of row (y-1). */
        if (y >= 1 && j >= 1) {
            uint8_t p[3][12];
#pragma HLS ARRAY_PARTITION variable=p complete dim=0
            /* inner loops are fully unrolled by the enclosing PIPELINE */
            for (int r = 0; r < 3; r++) {
                for (int c = 0; c < 12; c++) {
                    p[r][c] = byte_of(win[r][c / 4], c % 4);
                }
            }

            uint32_t out_word = 0;
            for (int lane = 0; lane < CONV_PIX_PER_BEAT; lane++) {
#pragma HLS UNROLL
                int32_t acc = bias;
                for (int r = 0; r < 3; r++) {
                    for (int c = 0; c < 3; c++) {
                        acc += (int32_t)k[r * 3 + c] * (int32_t)p[r][3 + lane + c];
                    }
                }
                if (acc < 0) acc = 0;
                acc >>= shift;
                const uint32_t pix = (acc > 255) ? 255u : (uint32_t)acc;
                out_word |= pix << (8 * lane);
            }

            axis_t o;
            o.data = out_word;
            o.keep = 0xF;
            o.strb = 0xF;
            o.last = (y == height) && (j == wpr);
            s_out.write(o);
        }

        /* 4. Advance position. */
        if (j == wpr) { j = 0; y++; } else { j++; }
    }
}
