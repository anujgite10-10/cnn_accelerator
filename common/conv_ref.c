/*
 * conv_ref.c - Bit-exact software model of the conv3x3_relu engine.
 * See conv_ref.h for the arithmetic. This is also the CPU-only baseline
 * that the firmware times against the hardware path, so it is written as
 * a straightforward, reasonably optimised loop (no per-pixel branches in
 * the interior), not a deliberately slow one.
 */
#include "conv_ref.h"

static inline uint8_t finish(int32_t acc, unsigned shift)
{
    if (acc < 0) acc = 0;
    acc >>= shift;
    return (uint8_t)(acc > 255 ? 255 : acc);
}

static inline int32_t px(const uint8_t *in, int w, int h, int y, int x)
{
    return (y < 0 || y >= h || x < 0 || x >= w) ? 0 : in[y * w + x];
}

/* Border pixels: generic path with bounds checks. */
static void border_pixel(const uint8_t *in, uint8_t *out, int w, int h,
                         int y, int x, const conv_params_t *p)
{
    int32_t acc = p->bias;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            acc += p->k[r * 3 + c] * px(in, w, h, y + r - 1, x + c - 1);
    out[y * w + x] = finish(acc, p->shift);
}

void conv3x3_relu_ref(const uint8_t *in, uint8_t *out,
                      int width, int height, const conv_params_t *p)
{
    const int w = width, h = height;
    const int32_t k0 = p->k[0], k1 = p->k[1], k2 = p->k[2],
                  k3 = p->k[3], k4 = p->k[4], k5 = p->k[5],
                  k6 = p->k[6], k7 = p->k[7], k8 = p->k[8];

    for (int y = 0; y < h; y++) {
        if (y == 0 || y == h - 1 || w < 3) {
            for (int x = 0; x < w; x++) border_pixel(in, out, w, h, y, x, p);
            continue;
        }
        const uint8_t *r0 = in + (y - 1) * w;
        const uint8_t *r1 = in + y * w;
        const uint8_t *r2 = in + (y + 1) * w;
        uint8_t *o = out + y * w;

        border_pixel(in, out, w, h, y, 0, p);
        for (int x = 1; x < w - 1; x++) {
            int32_t acc = p->bias
                + k0 * r0[x - 1] + k1 * r0[x] + k2 * r0[x + 1]
                + k3 * r1[x - 1] + k4 * r1[x] + k5 * r1[x + 1]
                + k6 * r2[x - 1] + k7 * r2[x] + k8 * r2[x + 1];
            o[x] = finish(acc, p->shift);
        }
        border_pixel(in, out, w, h, y, w - 1, p);
    }
}
