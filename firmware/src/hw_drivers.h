/*
 * hw_drivers.h - Register-level drivers for the AXI DMA (simple mode),
 * the conv3x3_relu HLS engine and the AXI timer used for benchmarking.
 */
#ifndef HW_DRIVERS_H
#define HW_DRIVERS_H

#include <stdint.h>
#include "conv_ref.h"

/* ---- AXI timer: free-running 32-bit cycle counter -------------------- */
void     timer_init(void);
uint32_t timer_now(void);

/* ---- AXI DMA, simple (register direct) mode -------------------------- */
int  dma_init(void);                          /* reset + enable channels */
void dma_start_s2mm(uint32_t dst, uint32_t bytes);
void dma_start_mm2s(uint32_t src, uint32_t bytes);
int  dma_wait(void);                          /* 0 = ok, <0 = DMA error  */

/* ---- conv3x3_relu accelerator ---------------------------------------- */
int  accel_is_idle(void);
void accel_configure(uint32_t width, uint32_t height, const conv_params_t *p);
void accel_start(void);

/*
 * One full hardware pass: src frame -> engine -> dst frame, both inside the
 * shared BRAM. No copies: the DMA reads and writes the buffers in place.
 */
int  accel_run_pass(uint32_t src, uint32_t dst, uint32_t width,
                    uint32_t height, const conv_params_t *p);

#endif
