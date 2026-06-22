#include <stdio.h>
#include <stdlib.h>
#include <xil_printf.h>
#include <xparameters.h>
#include <xaxidma.h>
#include <sleep.h>

/* ============================================
   CNN Accelerator + AXI DMA Application
   ============================================ */

// CNN Accelerator Base Address (AXI-Lite Control)
#define CNN_CONTROL_BASEADDR    XPAR_AXIS_CONV3X3_WRAPPER_0_BASEADDR

// AXI DMA Device ID (0 = first DMA instance, single instance in design)
#define DMA_DEVICE_ID           0

// BRAM Controller Base Address (Shared memory for I/O)
// Note: Using LMB BRAM at 0x0 (MicroBlaze local memory)
#define BRAM_BASEADDR           XPAR_XBRAM_0_BASEADDR
#define BRAM_SIZE               (64 * 1024)  // 64 KB LMB BRAM

// CNN AXI-Lite Control Register Offsets
#define CNN_CTRL_OFFSET         0x00    // Control register
#define CNN_STATUS_OFFSET       0x04    // Status register
#define CNN_CONFIG_OFFSET       0x08    // Configuration register
#define CNN_PARAM_OFFSET        0x0C    // Parameter register

// Test Data Configuration
#define INPUT_SIZE              768     // 16x16x3 = 768 bytes
#define OUTPUT_SIZE             256     // Expected output size
#define OUTPUT_OFFSET           1024    // Output starts at offset 1KB in BRAM

/* ============================================
   DMA Instance and Configuration
   ============================================ */
XAxiDma DmaInstance;

/**
 * Initialize AXI DMA Controller
 */
int init_dma(void) {
    XAxiDma_Config *config;
    int status;

    xil_printf("\n[DMA] Initializing AXI DMA...\n");

    // Lookup configuration
    config = XAxiDma_LookupConfig(DMA_DEVICE_ID);
    if (!config) {
        xil_printf("[ERROR] DMA config lookup failed\n");
        return XST_FAILURE;
    }

    // Initialize DMA
    status = XAxiDma_CfgInitialize(&DmaInstance, config);
    if (status != XST_SUCCESS) {
        xil_printf("[ERROR] DMA initialization failed: %d\n", status);
        return XST_FAILURE;
    }

    // Verify non-SG mode
    if (XAxiDma_HasSg(&DmaInstance)) {
        xil_printf("[ERROR] DMA in SG mode - not supported\n");
        return XST_FAILURE;
    }

    xil_printf("[OK] DMA initialized (Simple DMA mode)\n");
    return XST_SUCCESS;
}

/**
 * Initialize CNN Accelerator via AXI-Lite
 */
void init_cnn(void) {
    u32 ctrl_val, status_val;

    xil_printf("\n[CNN] Initializing CNN Accelerator...\n");

    // Read current status
    status_val = Xil_In32(CNN_CONTROL_BASEADDR + CNN_STATUS_OFFSET);
    xil_printf("[CNN] Status Register: 0x%08X\n", status_val);

    // Configure CNN (example: Layer 1 mode)
    ctrl_val = 0x00000001;  // Enable/start signal
    Xil_Out32(CNN_CONTROL_BASEADDR + CNN_CTRL_OFFSET, ctrl_val);
    xil_printf("[CNN] Control Register set to: 0x%08X\n", ctrl_val);

    // Configure parameters (stride, padding, etc.)
    u32 param_val = 0x00000101;  // Example: stride=1, padding=1
    Xil_Out32(CNN_CONTROL_BASEADDR + CNN_PARAM_OFFSET, param_val);
    xil_printf("[CNN] Parameter Register set to: 0x%08X\n", param_val);

    xil_printf("[OK] CNN configured\n");
}

/**
 * Load test image into BRAM
 */
void load_test_image(void) {
    u32 *bram_ptr = (u32 *)BRAM_BASEADDR;
    int i;

    xil_printf("\n[BRAM] Loading test image...\n");

    // Fill input area with test pattern
    for (i = 0; i < INPUT_SIZE / 4; i++) {
        bram_ptr[i] = 0xDEADBEEF;  // Test pattern
    }

    // Zero output area
    for (i = INPUT_SIZE / 4; i < (INPUT_SIZE + OUTPUT_SIZE) / 4; i++) {
        bram_ptr[i] = 0x00000000;
    }

    xil_printf("[OK] Test image loaded at 0x%08X (%d bytes)\n", 
               BRAM_BASEADDR, INPUT_SIZE);
    xil_printf("[OK] Output area cleared at offset 0x%X (%d bytes)\n", 
               OUTPUT_OFFSET, OUTPUT_SIZE);
}

/**
 * Start DMA MM2S Transfer (BRAM -> CNN)
 */
int dma_start_mm2s(u32 src_addr, u32 length) {
    int status;

    xil_printf("\n[DMA] Starting MM2S transfer...\n");
    xil_printf("      Source: 0x%08X, Length: %d bytes\n", src_addr, length);

    status = XAxiDma_SimpleTransfer(&DmaInstance, src_addr, length, 
                                    XAXIDMA_DMA_TO_DEVICE);
    if (status != XST_SUCCESS) {
        xil_printf("[ERROR] MM2S start failed: %d\n", status);
        return XST_FAILURE;
    }

    xil_printf("[OK] MM2S transfer initiated\n");
    return XST_SUCCESS;
}

/**
 * Start DMA S2MM Transfer (CNN -> BRAM)
 */
int dma_start_s2mm(u32 dst_addr, u32 length) {
    int status;

    xil_printf("\n[DMA] Starting S2MM transfer...\n");
    xil_printf("      Destination: 0x%08X, Length: %d bytes\n", dst_addr, length);

    status = XAxiDma_SimpleTransfer(&DmaInstance, dst_addr, length, 
                                    XAXIDMA_DEVICE_TO_DMA);
    if (status != XST_SUCCESS) {
        xil_printf("[ERROR] S2MM start failed: %d\n", status);
        return XST_FAILURE;
    }

    xil_printf("[OK] S2MM transfer initiated\n");
    return XST_SUCCESS;
}

/**
 * Wait for DMA Transfer Completion
 */
int wait_dma_done(int timeout_ms) {
    u32 status;
    int elapsed = 0;
    int poll_interval = 100;  // 100 ms

    xil_printf("\n[DMA] Waiting for transfer completion (timeout: %d ms)...\n", 
               timeout_ms);

    while (elapsed < timeout_ms) {
        status = XAxiDma_ReadReg(DmaInstance.RegBase, XAXIDMA_SR_OFFSET);

        // Check if idle and no errors
        if ((status & XAXIDMA_IDLE_MASK) && 
            !(status & XAXIDMA_IRQ_ERROR_MASK)) {
            xil_printf("[OK] DMA transfer completed\n");
            return XST_SUCCESS;
        }

        if (status & XAXIDMA_IRQ_ERROR_MASK) {
            xil_printf("[ERROR] DMA error: Status = 0x%08X\n", status);
            return XST_FAILURE;
        }

        usleep(poll_interval * 1000);
        elapsed += poll_interval;
    }

    xil_printf("[ERROR] DMA timeout after %d ms\n", timeout_ms);
    return XST_FAILURE;
}

/**
 * Trigger CNN Computation
 */
void trigger_cnn_compute(void) {
    u32 ctrl_val;

    xil_printf("\n[CNN] Triggering computation...\n");

    // Write start bit to control register
    ctrl_val = Xil_In32(CNN_CONTROL_BASEADDR + CNN_CTRL_OFFSET);
    ctrl_val |= 0x01;  // Set bit 0 to start
    Xil_Out32(CNN_CONTROL_BASEADDR + CNN_CTRL_OFFSET, ctrl_val);

    xil_printf("[OK] CNN computation triggered\n");
}

/**
 * Read CNN Status
 */
u32 read_cnn_status(void) {
    u32 status = Xil_In32(CNN_CONTROL_BASEADDR + CNN_STATUS_OFFSET);
    u32 busy = (status >> 0) & 0x01;
    u32 done = (status >> 1) & 0x01;
    u32 ready = (status >> 2) & 0x01;

    xil_printf("\n[CNN] Status Register: 0x%08X\n", status);
    xil_printf("      Busy: %d, Done: %d, Ready: %d\n", busy, done, ready);

    return status;
}

/**
 * Verify Output Data
 */
void verify_output(void) {
    u32 *output_ptr = (u32 *)(BRAM_BASEADDR + OUTPUT_OFFSET);
    int i, non_zero_count = 0;

    xil_printf("\n[VERIFY] Output data verification:\n");
    xil_printf("         Base: 0x%08X, Size: %d bytes\n", 
               BRAM_BASEADDR + OUTPUT_OFFSET, OUTPUT_SIZE);

    // Print first 16 output words
    for (i = 0; i < 16; i++) {
        xil_printf("         Output[%2d] = 0x%08X\n", i, output_ptr[i]);
        if (output_ptr[i] != 0) non_zero_count++;
    }

    xil_printf("[RESULT] Non-zero outputs in first 16 words: %d\n", non_zero_count);
}

/**
 * Main Application
 */
int main(void) {
    int status;

    xil_printf("\n");
    xil_printf("========================================\n");
    xil_printf("  CNN Accelerator Application\n");
    xil_printf("  Artix-7 + MicroBlaze + DMA\n");
    xil_printf("========================================\n");

    /* Step 1: Initialize DMA */
    status = init_dma();
    if (status != XST_SUCCESS) {
        xil_printf("\n[FATAL] DMA init failed. Exiting.\n");
        return XST_FAILURE;
    }
    sleep(1);

    /* Step 2: Initialize CNN */
    init_cnn();
    sleep(1);

    /* Step 3: Load test image */
    load_test_image();
    sleep(1);

    /* Step 4: Start DMA transfers */
    xil_printf("\n[MAIN] Starting DMA transfers...\n");

    // MM2S: Load input from BRAM to CNN
    status = dma_start_mm2s(BRAM_BASEADDR, INPUT_SIZE);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // S2MM: Read output from CNN to BRAM
    status = dma_start_s2mm(BRAM_BASEADDR + OUTPUT_OFFSET, OUTPUT_SIZE);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    sleep(1);

    /* Step 5: Trigger CNN computation */
    trigger_cnn_compute();
    sleep(2);

    /* Step 6: Check CNN status */
    read_cnn_status();
    sleep(1);

    /* Step 7: Wait for DMA completion */
    status = wait_dma_done(10000);  // 10 second timeout
    if (status != XST_SUCCESS) {
        xil_printf("\n[FATAL] DMA transfer failed. Exiting.\n");
        return XST_FAILURE;
    }

    /* Step 8: Verify output */
    verify_output();

    /* Complete */
    xil_printf("\n========================================\n");
    xil_printf("  Application Complete\n");
    xil_printf("========================================\n\n");

    return XST_SUCCESS;
}
