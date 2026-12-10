/*
 * mri_pipeline.h - Two-pass MRI slice pipeline and the CPU-side analysis.
 *
 *   pass 1  Gaussian 3x3 denoise            (conv3x3_relu, shift 4)
 *   pass 2  Laplacian 3x3 edge enhancement  (conv3x3_relu, ReLU keeps the
 *                                            positive edge response)
 *   CPU     two-level Otsu -> background / brain tissue / skull rim,
 *           tissue statistics, edge density
 */
#ifndef MRI_PIPELINE_H
#define MRI_PIPELINE_H

#include <stdint.h>
#include "conv_ref.h"

extern const conv_params_t MRI_GAUSS;
extern const conv_params_t MRI_LAPLACE;

#define MRI_EDGE_THRESHOLD 32u

typedef struct {
    uint8_t  bg_threshold;    /* background | tissue  (2nd-level Otsu) */
    uint8_t  rim_threshold;   /* tissue | skull rim   (1st-level Otsu) */
    uint32_t tissue_pixels;   /* pixels in (bg_threshold, rim_thr]     */
    uint32_t rim_pixels;      /* pixels above rim_threshold            */
    uint32_t tissue_mean;     /* mean intensity inside the tissue mask */
    uint32_t edge_pixels;     /* edge map pixels > MRI_EDGE_THRESHOLD  */
} mri_stats_t;

/* CPU-only reference of both passes (the baseline that gets timed). */
void mri_pipeline_cpu(const uint8_t *in, uint8_t *tmp, uint8_t *out,
                      int width, int height);

/* Statistics from the denoised slice and the edge map. */
void mri_analyse(const uint8_t *denoised, const uint8_t *edges,
                 int width, int height, mri_stats_t *s);

#endif
