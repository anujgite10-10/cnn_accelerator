#include <stdio.h>
#include <xil_printf.h>
#include <xparameters.h>
#include <xaxidma.h>
#include <xgpio.h>
#include <sleep.h>

// CNN Accelerator Base Address (from xparameters.h)
#define CNN_BASE_ADDR XPAR_AXIS_CONV3X3_WRAPPER_0_S_AXI_CONTROL_BASEADDR

// DMA Instance
XAxiDma DmaInstance;

// CNN Control Register Offsets (AXI-Lite)
#define CNN_CTRL_REG    0x00
#define CNN_STATUS_REG  0x04
#define CNN_CONFIG_REG  0x08

// DMA Configuration
#define DMA_DEV_ID      XPAR_AXIDMA_0_DEVICE_ID
#define BRAM_BASE_ADDR  XPAR_AXI_BRAM_CTRL_0_S_AXI_BASEADDR
#define BRAM_SIZE       32 * 1024  // 32KB BRAM

// Test image size (example: 16x16 pixels, 3 channels = 768 bytes)
#define TEST_IMAGE_SIZE 768
#define OUTPUT_SIZE     256  // Output size after convolution

/**
 * Initialize AXI DMA
 */
int init_dma(void) {
    XAxiDma_Config *CfgPtr;
    int Status;

    CfgPtr = XAxiDma_LookupConfig(DMA_DEV_ID);
    if (!CfgPtr) {
        xil_printf("DMA config not found\n");
        return XST_FAILURE;
    }

    Status = XAxiDma_CfgInitialize(&DmaInstance, CfgPtr);
    if (Status != XST_SUCCESS) {
        xil_printf("DMA initialization failed: %d\n", Status);
        return XST_FAILURE;
    }

    // Check for errors
    if (XAxiDma_HasSg(&DmaInstance)) {
        xil_printf("ERROR: DMA configured for SG, not supported\n");
        return XST_FAILURE;
    }

    xil_printf("DMA initialized successfully\n");
    return XST_SUCCESS;
}

/**
 * Initialize CNN accelerator via AXI-Lite control
 */
void init_cnn(void) {
    // Example: Configure CNN mode (Conv1 or Conv2)
    // Write to CNN_CONFIG_REG: layer config, stride, etc.
    u32 config_val = 0x00000001;  // Layer 1, stride 1 (adjust as needed)
    
    // Write AXI-Lite register (assuming register writes work via memory mapped I/O)
    Xil_Out32(CNN_BASE_ADDR + CNN_CONFIG_REG, config_val);
    
    xil_printf("CNN configured: Config = 0x%08X\n", config_val);
}

/**
 * Load test image into BRAM via DMA
 * Simulates writing input data to shared memory
 */
void load_test_image(void) {
    u32 *test_data = (u32 *)BRAM_BASE_ADDR;
    
    // Fill BRAM with test pattern (16-bit pixel values)
    for (int i = 0; i < TEST_IMAGE_SIZE / 4; i++) {
        test_data[i] = 0xAAAABBBB;  // Test pattern
    }
    
    xil_printf("Test image loaded to BRAM at 0x%08X (%d bytes)\n", 
               BRAM_BASE_ADDR, TEST_IMAGE_SIZE);
}

/**
 * Trigger DMA MM2S (memory to stream) transfer to CNN
 */
int trigger_dma_to_cnn(void) {
    int Status;
    
    // Start MM2S transfer (read from BRAM, send to CNN via stream)
    Status = XAxiDma_SimpleTransfer(&DmaInstance, 
                                    BRAM_BASE_ADDR,     // Source (BRAM)
                                    TEST_IMAGE_SIZE,    // Bytes to transfer
                                    XAXIDMA_DMA_TO_DEVICE);  // Direction: MM2S
    if (Status != XST_SUCCESS) {
        xil_printf("DMA MM2S start failed: %d\n", Status);
        return XST_FAILURE;
    }
    
    xil_printf("DMA MM2S transfer started (MM2S): %d bytes from 0x%08X\n", 
               TEST_IMAGE_SIZE, BRAM_BASE_ADDR);
    return XST_SUCCESS;
}

/**
 * Trigger DMA S2MM (stream to memory) transfer from CNN output
 */
int trigger_dma_from_cnn(void) {
    int Status;
    u32 output_addr = BRAM_BASE_ADDR + TEST_IMAGE_SIZE;  // Write output after input
    
    // Start S2MM transfer (read from CNN stream, write to BRAM)
    Status = XAxiDma_SimpleTransfer(&DmaInstance, 
                                    output_addr,        // Destination (BRAM)
                                    OUTPUT_SIZE,        // Expected output bytes
                                    XAXIDMA_DEVICE_TO_DMA);  // Direction: S2MM
    if (Status != XST_SUCCESS) {
        xil_printf("DMA S2MM start failed: %d\n", Status);
        return XST_FAILURE;
    }
    
    xil_printf("DMA S2MM transfer started: %d bytes to 0x%08X\n", 
               OUTPUT_SIZE, output_addr);
    return XST_SUCCESS;
}

/**
 * Wait for DMA completion
 */
int wait_for_dma_completion(int timeout_ms) {
    u32 status;
    int wait_count = 0;
    int max_waits = timeout_ms / 10;  // Poll every 10ms
    
    while (wait_count < max_waits) {
        status = XAxiDma_ReadReg(DmaInstance.RegBase + XAXIDMA_SR_OFFSET);
        
        // Check if transfer is done (Idle bit set, error bits clear)
        if ((status & XAXIDMA_SR_IDLE_MASK) && !(status & XAXIDMA_SR_ERROR_MASK)) {
            xil_printf("DMA transfer completed\n");
            return XST_SUCCESS;
        }
        
        usleep(10000);  // Sleep 10ms
        wait_count++;
    }
    
    xil_printf("DMA timeout after %d ms\n", timeout_ms);
    return XST_FAILURE;
}

/**
 * Trigger CNN computation
 */
void trigger_cnn_compute(void) {
    // Write to CNN_CTRL_REG to start computation
    u32 ctrl_val = 0x00000001;  // Start signal (bit 0 = 1)
    Xil_Out32(CNN_BASE_ADDR + CNN_CTRL_REG, ctrl_val);
    
    xil_printf("CNN computation triggered\n");
}

/**
 * Check CNN status
 */
u32 read_cnn_status(void) {
    u32 status = Xil_In32(CNN_BASE_ADDR + CNN_STATUS_REG);
    xil_printf("CNN Status: 0x%08X\n", status);
    return status;
}

/**
 * Verify output data
 */
void verify_output_data(void) {
    u32 output_addr = BRAM_BASE_ADDR + TEST_IMAGE_SIZE;
    u32 *output_data = (u32 *)output_addr;
    
    xil_printf("\n=== Output Verification ===\n");
    xil_printf("Output base address: 0x%08X\n", output_addr);
    
    // Print first 16 output words
    for (int i = 0; i < 16; i++) {
        xil_printf("Output[%d] = 0x%08X\n", i, output_data[i]);
    }
    
    xil_printf("=== Verification Complete ===\n\n");
}

/**
 * Main application
 */
int main(void) {
    int Status;
    
    xil_printf("\n=== CNN Accelerator Application Started ===\n\n");
    
    // Initialize DMA
    xil_printf("[1] Initializing DMA...\n");
    Status = init_dma();
    if (Status != XST_SUCCESS) {
        xil_printf("Failed to initialize DMA\n");
        return XST_FAILURE;
    }
    
    // Initialize CNN
    xil_printf("\n[2] Initializing CNN...\n");
    init_cnn();
    sleep(1);
    
    // Load test image to BRAM
    xil_printf("\n[3] Loading test image to BRAM...\n");
    load_test_image();
    sleep(1);
    
    // Setup DMA transfers
    xil_printf("\n[4] Starting DMA transfers...\n");
    Status = trigger_dma_to_cnn();     // MM2S: BRAM -> CNN
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }
    
    Status = trigger_dma_from_cnn();   // S2MM: CNN -> BRAM
    if (Status != XST_SUCCESS) {
        return XST_FAILURE;
    }
    
    sleep(1);
    
    // Trigger CNN computation
    xil_printf("\n[5] Triggering CNN computation...\n");
    trigger_cnn_compute();
    sleep(1);
    
    // Check CNN status
    xil_printf("\n[6] Reading CNN status...\n");
    read_cnn_status();
    sleep(1);
    
    // Wait for DMA completion
    xil_printf("\n[7] Waiting for DMA completion...\n");
    Status = wait_for_dma_completion(5000);  // 5 second timeout
    if (Status != XST_SUCCESS) {
        xil_printf("DMA transfer failed or timed out\n");
        return XST_FAILURE;
    }
    
    // Verify output
    xil_printf("\n[8] Verifying output data...\n");
    verify_output_data();
    
    xil_printf("\n=== CNN Accelerator Application Complete ===\n\n");
    
    return XST_SUCCESS;
}
