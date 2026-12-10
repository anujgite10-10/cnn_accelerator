/*
 * conv_ref.h - Bit-exact software model of the conv3x3_relu engine.
 *
 * Shared by the HLS testbench (host, g++) and the MicroBlaze firmware
 * (CPU-only baseline), so both sides compute exactly the same thing.
 *
 * Arithmetic (per output pixel, "same" size, zero padding at borders):
 *   acc = bias + sum_{r,c in 0..2} k[r*3+c] * in[y+r-1][x+c-1]
 *   out = min(255, max(acc, 0) >> shift)
 *
 * Pixels are uint8, coefficients are int8, accumulation is int32.
 */
#ifndef CONV_REF_H
#define CONV_REF_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int8_t  k[9];     /* row-major 3x3 kernel             */
    uint8_t shift;    /* right shift applied after ReLU   */
    int32_t bias;     /* added to the accumulator         */
} conv_params_t;

/* Packs a kernel into the three 32-bit words written to the accelerator. */
static inline void conv_pack_params(const conv_params_t *p,
                                    uint32_t *k0123, uint32_t *k4567,
                                    uint32_t *k8_shift)
{
    *k0123 = (uint32_t)(uint8_t)p->k[0]       | ((uint32_t)(uint8_t)p->k[1] << 8) |
             ((uint32_t)(uint8_t)p->k[2] << 16) | ((uint32_t)(uint8_t)p->k[3] << 24);
    *k4567 = (uint32_t)(uint8_t)p->k[4]       | ((uint32_t)(uint8_t)p->k[5] << 8) |
             ((uint32_t)(uint8_t)p->k[6] << 16) | ((uint32_t)(uint8_t)p->k[7] << 24);
    *k8_shift = (uint32_t)(uint8_t)p->k[8] | ((uint32_t)(p->shift & 0x1F) << 8);
}

/*
 * Reference convolution on a row-major uint8 image.
 * in and out must not overlap. width and height may be any value >= 1.
 */
void conv3x3_relu_ref(const uint8_t *in, uint8_t *out,
                      int width, int height, const conv_params_t *p);

#ifdef __cplusplus
}
#endif

#endif /* CONV_REF_H */
