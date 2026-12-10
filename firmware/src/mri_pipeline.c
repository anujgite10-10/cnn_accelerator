/*
 * mri_pipeline.c - see mri_pipeline.h. Kernels must match
 * python/mri_phantom.py and hls/tb_conv3x3_relu.cpp.
 */
#include "mri_pipeline.h"

const conv_params_t MRI_GAUSS   = {{1, 2, 1, 2, 4, 2, 1, 2, 1}, 4, 0};
const conv_params_t MRI_LAPLACE = {{-1, -1, -1, -1, 8, -1, -1, -1, -1}, 0, 0};

void mri_pipeline_cpu(const uint8_t *in, uint8_t *tmp, uint8_t *out,
                      int width, int height)
{
    conv3x3_relu_ref(in, tmp, width, height, &MRI_GAUSS);
    conv3x3_relu_ref(tmp, out, width, height, &MRI_LAPLACE);
}

/* Otsu's method on a 256-bin histogram (maximise between-class variance). */
static uint8_t otsu(const uint32_t hist[256], int nbins)
{
    uint32_t total = 0;
    for (int i = 0; i < nbins; i++) total += hist[i];
    float sum_all = 0.0f;
    for (int i = 0; i < nbins; i++) sum_all += (float)i * (float)hist[i];

    float sum_b = 0.0f, best = -1.0f;
    uint32_t w_b = 0;
    uint8_t thr = 0;
    for (int t = 0; t < nbins; t++) {
        w_b += hist[t];
        if (w_b == 0) continue;
        const uint32_t w_f = total - w_b;
        if (w_f == 0) break;
        sum_b += (float)t * (float)hist[t];
        const float mu_b = sum_b / (float)w_b;
        const float mu_f = (sum_all - sum_b) / (float)w_f;
        const float var = (float)w_b * (float)w_f * (mu_b - mu_f) * (mu_b - mu_f);
        if (var > best) { best = var; thr = (uint8_t)t; }
    }
    return thr;
}

/*
 * Two-level Otsu: the first threshold separates the bright skull/scalp rim
 * from everything else; a second Otsu on the darker part separates
 * background from brain tissue. Tissue = (bg_thr, rim_thr].
 */
void mri_analyse(const uint8_t *denoised, const uint8_t *edges,
                 int width, int height, mri_stats_t *s)
{
    const uint32_t n = (uint32_t)width * (uint32_t)height;
    uint32_t hist[256] = {0};
    for (uint32_t i = 0; i < n; i++) hist[denoised[i]]++;

    s->rim_threshold = otsu(hist, 256);
    s->bg_threshold  = otsu(hist, (int)s->rim_threshold + 1);

    uint64_t tissue_sum = 0;
    s->tissue_pixels = 0;
    s->rim_pixels = 0;
    s->edge_pixels = 0;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t v = denoised[i];
        if (v > s->rim_threshold) {
            s->rim_pixels++;
        } else if (v > s->bg_threshold) {
            s->tissue_pixels++;
            tissue_sum += v;
        }
        if (edges[i] > MRI_EDGE_THRESHOLD) s->edge_pixels++;
    }
    s->tissue_mean = s->tissue_pixels ? (uint32_t)(tissue_sum / s->tissue_pixels) : 0;
}
