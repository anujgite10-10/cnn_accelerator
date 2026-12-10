/*
 * main.c - Real-time MRI slice analysis on the Artix-7 CNN SoC.
 *
 * Flow per run
 *   1. The 128x128 slice is placed in BUF_A of the 32 KB shared AXI BRAM.
 *      (On a live system the acquisition front end writes it there.)
 *   2. Hardware path, zero-copy: AXI DMA streams BUF_A -> conv3x3_relu
 *      (Gaussian) -> BUF_B, then BUF_B -> conv3x3_relu (Laplacian) -> BUF_A.
 *      The CPU never copies pixels; it only programs DMA and the engine.
 *   3. CPU-only baseline: the same two passes in software (conv_ref.c) on a
 *      copy of the slice in MicroBlaze local memory (single-cycle LMB, the
 *      best case for the CPU).
 *   4. Both results are checked to be bit-identical, the speedup is
 *      printed, and the CPU runs the analysis (two-level Otsu tissue
 *      segmentation, tissue mean intensity, edge density).
 *
 * Timing uses axi_timer_0 at the 100 MHz system clock and averages
 * BENCH_RUNS iterations of each path.
 */
#include <stdint.h>
#include <string.h>
#include "xil_printf.h"
#include "platform_cfg.h"
#include "hw_drivers.h"
#include "mri_pipeline.h"
#include "mri_slice.h"

#define BENCH_RUNS 10

#if (MRI_SLICE_WIDTH != FRAME_W) || (MRI_SLICE_HEIGHT != FRAME_H)
#error "mri_slice.h does not match FRAME_W x FRAME_H"
#endif

/* CPU baseline buffers in LMB. */
static uint8_t cpu_in[FRAME_BYTES]  __attribute__((aligned(4)));
static uint8_t cpu_tmp[FRAME_BYTES] __attribute__((aligned(4)));
static uint8_t cpu_out[FRAME_BYTES] __attribute__((aligned(4)));

static void print_cycles(const char *label, uint32_t cycles)
{
    const uint32_t us = cycles / (CPU_CLK_HZ / 1000000u);
    xil_printf("  %-28s %10u cycles  %6u.%03u ms\r\n", label, cycles,
               us / 1000u, us % 1000u);
}

static int run_hw_pipeline(void)
{
    /* pass 1: BUF_A -> BUF_B, pass 2: BUF_B -> BUF_A (ping-pong) */
    if (accel_run_pass(BUF_A, BUF_B, FRAME_W, FRAME_H, &MRI_GAUSS)) return -1;
    if (accel_run_pass(BUF_B, BUF_A, FRAME_W, FRAME_H, &MRI_LAPLACE)) return -1;
    return 0;
}

int main(void)
{
    volatile uint8_t *const buf_a = (volatile uint8_t *)BUF_A;
    volatile uint8_t *const buf_b = (volatile uint8_t *)BUF_B;

    xil_printf("\r\n==============================================\r\n");
    xil_printf(" MRI CNN SoC - Artix-7, MicroBlaze + AXI DMA\r\n");
    xil_printf(" conv3x3+ReLU engine, %ux%u slice, 32 KB shared BRAM\r\n",
               FRAME_W, FRAME_H);
    xil_printf("==============================================\r\n");

    timer_init();
    if (dma_init()) {
        xil_printf("[FATAL] AXI DMA reset timed out\r\n");
        return -1;
    }

    /* ---- hardware path (zero-copy) ------------------------------------ */
    uint32_t hw_total = 0;
    for (int r = 0; r < BENCH_RUNS; r++) {
        memcpy((void *)BUF_A, mri_slice, FRAME_BYTES);   /* new frame arrives */
        const uint32_t t0 = timer_now();
        if (run_hw_pipeline()) {
            xil_printf("[FATAL] DMA error during hardware pass\r\n");
            return -1;
        }
        hw_total += timer_now() - t0;
    }
    const uint32_t hw_cycles = hw_total / BENCH_RUNS;

    /* ---- CPU-only baseline -------------------------------------------- */
    memcpy(cpu_in, mri_slice, FRAME_BYTES);
    uint32_t cpu_total = 0;
    for (int r = 0; r < BENCH_RUNS; r++) {
        const uint32_t t0 = timer_now();
        mri_pipeline_cpu(cpu_in, cpu_tmp, cpu_out, FRAME_W, FRAME_H);
        cpu_total += timer_now() - t0;
    }
    const uint32_t cpu_cycles = cpu_total / BENCH_RUNS;

    /* ---- correctness: hardware vs CPU, both passes --------------------- */
    uint32_t mism1 = 0, mism2 = 0;
    for (uint32_t i = 0; i < FRAME_BYTES; i++) {
        mism1 += (buf_b[i] != cpu_tmp[i]);   /* pass 1 result in BUF_B */
        mism2 += (buf_a[i] != cpu_out[i]);   /* pass 2 result in BUF_A */
    }

    xil_printf("\r\n[BENCH] average of %d runs, two conv passes per slice\r\n",
               BENCH_RUNS);
    print_cycles("CPU-only (MicroBlaze)", cpu_cycles);
    print_cycles("HW (DMA + conv3x3_relu)", hw_cycles);
    if (hw_cycles) {
        const uint32_t x100 = (uint32_t)(((uint64_t)cpu_cycles * 100u) / hw_cycles);
        xil_printf("  Speedup                      %u.%02ux\r\n", x100 / 100u, x100 % 100u);
        xil_printf("  HW throughput                %u slices/s\r\n", CPU_CLK_HZ / hw_cycles);
    }
    xil_printf("[CHECK] pass 1 mismatches: %u, pass 2 mismatches: %u -> %s\r\n",
               mism1, mism2, (mism1 | mism2) ? "FAIL" : "bit-exact");

    /* ---- analysis on the hardware results (read in place) -------------- */
    mri_stats_t st;
    mri_analyse((const uint8_t *)BUF_B, (const uint8_t *)BUF_A, FRAME_W, FRAME_H, &st);
    xil_printf("\r\n[MRI] Otsu thresholds     background %u, skull rim %u\r\n",
               st.bg_threshold, st.rim_threshold);
    xil_printf("[MRI] tissue area         %u px (%u%% of slice)\r\n",
               st.tissue_pixels, st.tissue_pixels * 100u / FRAME_BYTES);
    xil_printf("[MRI] tissue mean         %u\r\n", st.tissue_mean);
    xil_printf("[MRI] skull rim area      %u px\r\n", st.rim_pixels);
    xil_printf("[MRI] edge pixels (>%u)   %u\r\n", MRI_EDGE_THRESHOLD, st.edge_pixels);
    xil_printf("\r\nDone.\r\n");
    return (mism1 | mism2) ? -1 : 0;
}
