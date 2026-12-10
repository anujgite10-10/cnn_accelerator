/*
 * platform_cfg.h - Address map of the MRI CNN SoC (vivado/build_mri_soc.tcl).
 *
 * The addresses are fixed by assign_bd_address in the Vivado script, so they
 * are written out here rather than taken from xparameters.h (whose macro
 * names differ between classic and SDT-based Vitis BSPs). If you move a
 * peripheral in the block design, update this file to match.
 */
#ifndef PLATFORM_CFG_H
#define PLATFORM_CFG_H

#include <stdint.h>

#define CPU_CLK_HZ          100000000u   /* clk_wiz 100 MHz              */

#define SHARED_BRAM_BASE    0xC0000000u  /* axi_bram_ctrl_0, 32 KB       */
#define SHARED_BRAM_SIZE    (32u * 1024u)
#define AXI_DMA_BASE        0x41E00000u  /* axi_dma_0 (simple mode)      */
#define CONV_ACCEL_BASE     0x44A00000u  /* conv3x3_relu_0 s_axi_control */
#define AXI_TIMER_BASE      0x41C00000u  /* axi_timer_0                  */

/* Zero-copy frame buffers inside the shared BRAM (ping-pong). */
#define FRAME_W             128u
#define FRAME_H             128u
#define FRAME_BYTES         (FRAME_W * FRAME_H)                 /* 16 KB */
#define BUF_A               (SHARED_BRAM_BASE + 0x0000u)
#define BUF_B               (SHARED_BRAM_BASE + FRAME_BYTES)

#if (2u * FRAME_BYTES) > SHARED_BRAM_SIZE
#error "Two frames must fit in the shared BRAM"
#endif

#endif
