<p align="center">
  <img src="images/block_design.png" alt="CNN SoC Vivado Block Design" width="92%"/>
</p>

<h1 align="center">First prototype: CNN Accelerator SoC on Artix-7</h1>

> This page documents the first prototype of the project. The current design, build flow and results are in the main [README](../README.md).

<p align="center">
  <b>MicroBlaze-controlled 3×3 Convolution + ReLU hardware accelerator System-on-Chip targeting AMD/Xilinx Artix-7 (<code>xc7a50tcpg236-1</code>)</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/FPGA-Artix--7%20(xc7a50tcpg236--1)-0071C5?style=for-the-badge&logo=amd" alt="Target FPGA"/>
  <img src="https://img.shields.io/badge/Vivado-2025.1-E95420?style=for-the-badge" alt="Vivado 2025.1"/>
  <img src="https://img.shields.io/badge/Vitis-2025.2-6E40C9?style=for-the-badge" alt="Vitis 2025.2"/>
  <img src="https://img.shields.io/badge/CPU-MicroBlaze%20v11.0-2EA44F?style=for-the-badge" alt="MicroBlaze v11.0"/>
  <img src="https://img.shields.io/badge/Datapath-AXI4--Stream%20%2F%20AXI4--Lite-8957E5?style=for-the-badge" alt="AXI4 Interfaces"/>
</p>

---

## Overview

This repository contains the Vivado hardware project, exported hardware platform (`.xsa` with bitstream), embedded bare-metal C firmware, and Vitis workspace for a **3×3 Convolution + ReLU CNN Accelerator SoC** built on the **AMD/Xilinx Artix-7 (`xc7a50tcpg236-1`)** FPGA running at **100 MHz**.

The SoC pairs a **MicroBlaze v11.0** soft processor (control plane) with an **AXI DMA v7.1** engine (Simple/Register-Direct mode), **32-bit ↔ 96-bit AXI4-Stream width converters**, an **AXI Interrupt Controller**, dual Block RAM subsystems, and a custom HLS-derived **`axis_conv3x3_wrapper`** peripheral (`conv_3x3_relu`).

### Key Capabilities

- **Hardware-Software Co-Design** — MicroBlaze configures accelerator registers over AXI4-Lite (`0x0001_0000`) and orchestrates data movement via AXI DMA (`0x41E0_0000`).
- **High-Width Streaming Datapath** — `axis_dwidth_converter` bridges the 32-bit AXI DMA stream (`MM2S`/`S2MM`) to a 96-bit (`12-byte`, `DATA_W = 96`, `TKEEP_W = 12`) accelerator stream format.
- **Simple-Mode AXI DMA with DRE** — Supports unaligned transfers (`c_include_mm2s_dre=1`, `c_include_s2mm_dre=1`) and 16-beat bursts without Scatter-Gather descriptor overhead.
- **Interrupt Aggregation** — `xlconcat_0` routes accelerator, MM2S, and S2MM interrupts into a fast-mode `axi_intc` controller.
- **Pre-Exported Hardware Archive** — Includes `hardware_export/cnn_soc_wrapper.xsa` containing the synthesized/implemented bitstream (`cnn_soc_wrapper.bit`), memory map info (`.mmi`), and hardware handoff (`.hwh`).

---

## System Architecture

```mermaid
flowchart LR
    CLK["sys_clk (100 MHz)"] --> CLKWIZ["clk_wiz_1 (MMCM, 100 MHz)"]
    RST["sys_rst (Active High)"] --> SYSRST["rst_clk_wiz_1_100M (proc_sys_reset)"]
    CLKWIZ --> SYSRST
    MDM["mdm_1 (JTAG Debug)"] --> MB["microblaze_0 (v11.0, 100 MHz)"]

    MB <-->|"ILMB / DLMB"| LMB["microblaze_0_local_memory (64 KB True Dual-Port BRAM)"]
    MB -->|"M_AXI_DP (AXI4-Lite)"| PERIPH["microblaze_0_axi_periph (1x3 Crossbar)"]

    PERIPH -->|"M00_AXI (0x4120_0000)"| INTC["microblaze_0_axi_intc (axi_intc v4.1)"]
    PERIPH -->|"M01_AXI (0x41E0_0000)"| DMA["axi_dma_0 (Simple Mode + DRE)"]
    PERIPH -->|"M02_AXI (0x0001_0000)"| CNN["axis_conv3x3_wrapper_0 (Conv 3x3 + ReLU)"]

    INTC -->|"Fast IRQ"| MB
    CNN -->|"interrupt [In0]"| CONCAT["xlconcat_0 (3-to-1)"]
    DMA -->|"mm2s_introut [In1]"| CONCAT
    DMA -->|"s2mm_introut [In2]"| CONCAT
    CONCAT --> INTC

    DMA <-->|"M_AXI_MM2S / M_AXI_S2MM"| MEMIC["axi_mem_intercon (3x1 Crossbar)"]
    MEMIC -->|"M00_AXI (0xC000_0000)"| BRAMCTRL["axi_bram_ctrl_0 (AXI4)"]
    BRAMCTRL <-->|"BRAM_PORTA"| AXIBRAM["blk_mem_gen_0 (8 KB Single-Port BRAM)"]

    DMA -->|"M_AXIS_MM2S (32-bit)"| DWC0["axis_dwidth_converter_0 (32 -> 96 bit)"]
    DWC0 -.->|"96-bit AXIS (unwired in BD)"| CNN
    CNN -.->|"96-bit AXIS (unwired in BD)"| DWC1["axis_dwidth_converter_1 (96 -> 32 bit)"]
    DWC1 -->|"S_AXIS_S2MM (32-bit)"| DMA
```

> [!NOTE]
> In the current `cnn_soc` block design snapshot, `axis_conv3x3_wrapper_0` has its `s_axi_control`, `ap_clk`, `ap_rst_n`, and `interrupt` ports wired, while the 96-bit AXI4-Stream ports on `axis_dwidth_converter_0` (`M_AXIS`) and `axis_dwidth_converter_1` (`S_AXIS`) are left open for stream binding. See [Current Status & Integration Notes](#current-status--integration-notes) for details.

### Vivado Block Design

<p align="center">
  <img src="images/block_design.png" alt="Vivado Block Design — cnn_soc" width="100%"/>
</p>

### FPGA Device Layout

Post-synthesis/implementation placement on the Artix-7 (`xc7a50tcpg236-1`) die:

<p align="center">
  <img src="images/device_layout.png" alt="FPGA Device Layout — Artix-7 xc7a50tcpg236-1" width="100%"/>
</p>

---

## Memory Map & Interrupts

### MicroBlaze Address Space (`microblaze_0`)

| Peripheral / Memory | Bus Interface | Base Address | High Address | Size | Purpose |
|---|---|---:|---:|---:|---|
| `microblaze_0_local_memory` (`dlmb` / `ilmb`) | `DLMB` / `ILMB` | `0x0000_0000` | `0x0000_FFFF` | 64 KB | Instruction & data local BRAM |
| `axis_conv3x3_wrapper_0` (`s_axi_control`) | `M_AXI_DP` (AXI4-Lite) | `0x0001_0000` | `0x0001_0FFF` | 4 KB | CNN accelerator control/status registers |
| `microblaze_0_axi_intc` (`s_axi`) | `M_AXI_DP` (AXI4-Lite) | `0x4120_0000` | `0x4120_FFFF` | 64 KB | AXI Interrupt Controller (fast mode) |
| `axi_dma_0` (`S_AXI_LITE`) | `M_AXI_DP` (AXI4-Lite) | `0x41E0_0000` | `0x41E0_FFFF` | 64 KB | AXI DMA MM2S / S2MM control registers |

### AXI DMA Address Space (`axi_dma_0`)

| Peripheral / Memory | Bus Interface | Base Address | High Address | Size | Purpose |
|---|---|---:|---:|---:|---|
| `axi_bram_ctrl_0` (`blk_mem_gen_0`) | `M_AXI_MM2S`, `M_AXI_S2MM` | `0xC000_0000` | `0xC000_1FFF` | 8 KB | Shared AXI BRAM (2048 × 32-bit words) |

### Interrupt Mapping (`xlconcat_0` → `microblaze_0_axi_intc`)

| Bit | Source Signal | Description |
|---|---|---|
| `0` | `axis_conv3x3_wrapper_0/interrupt` | Convolution core completion interrupt |
| `1` | `axi_dma_0/mm2s_introut` | DMA Memory-to-Stream interrupt |
| `2` | `axi_dma_0/s2mm_introut` | DMA Stream-to-Memory interrupt |

---

## Hardware Specifications & Utilization

### Target Platform & Core Parameters

| Parameter | Value |
|---|---|
| **Target Device** | AMD/Xilinx Artix-7 (`xc7a50tcpg236-1`, speed grade `-1`) |
| **System Clock** | `100.000 MHz` (`clk_wiz_1` MMCM from single-ended `sys_clk`) |
| **Reset** | Active-high external `sys_rst` synchronized via `proc_sys_reset` (`rst_clk_wiz_1_100M`) |
| **Processor** | MicroBlaze v11.0 (32-bit little-endian, soft multiplier, no I/D cache, fast IRQ, MDM debug) |
| **Local Memory (`lmb_bram`)** | 64 KB True Dual-Port BRAM (`16,384 × 32-bit`, 16× 36Kb BRAMs) |
| **Shared AXI Memory (`blk_mem_gen_0`)** | 8 KB Single-Port BRAM (`2,048 × 32-bit`, 2× 36Kb BRAMs) |
| **DMA Engine (`axi_dma_0`)** | AXI DMA v7.1 — Simple mode (`c_include_sg=0`), DRE enabled, 32-bit data/addr, 16-beat bursts |
| **Stream Width Adaptation** | `32-bit → 96-bit` (`4 → 12` bytes, MM2S) and `96-bit → 32-bit` (`12 → 4` bytes, S2MM) |
| **CNN Accelerator Wrapper** | `axis_conv3x3_wrapper` (`DATA_W = 96`, `TKEEP_W = 12`, 7-bit AXI4-Lite control) |

### Post-Synthesis Resource Utilization

Extracted from `hardware_export/cnn_soc_wrapper.xsa` (`sysdef.xml`) for `xc7a50tcpg236-1`:

| Resource | Used | Available | Utilization |
|---|---:|---:|---:|
| **LUT** | 3,264 | 32,600 | 10.01% |
| **Flip-Flop (FF)** | 3,529 | 65,200 | 5.41% |
| **BRAM (36Kb eq.)** | 18 | 75 | 24.00% |
| **DSP48** | 0 | 120 | 0.00% |

### IP Cores Used

| Instance | IP Core / Module | Version | Role |
|---|---|---|---|
| `microblaze_0` | `xilinx.com:ip:microblaze` | v11.0 | 32-bit soft processor (control plane) |
| `microblaze_0_local_memory` | `lmb_v10` / `lmb_bram_if_cntlr` / `blk_mem_gen` | v3.0 / v4.0 / v8.4 | 64 KB instruction & data local memory |
| `axi_dma_0` | `xilinx.com:ip:axi_dma` | v7.1 | Memory-mapped ↔ AXI4-Stream DMA engine |
| `axis_dwidth_converter_0/1` | `xilinx.com:ip:axis_dwidth_converter` | v1.1 | 32-bit ↔ 96-bit stream width conversion |
| `axi_bram_ctrl_0` / `blk_mem_gen_0` | `axi_bram_ctrl` / `blk_mem_gen` | v4.1 / v8.4 | 8 KB AXI4-mapped BRAM buffer |
| `microblaze_0_axi_periph` / `axi_mem_intercon` | `xilinx.com:ip:axi_interconnect` | v2.1 | AXI4-Lite control bus & AXI4 memory crossbar |
| `microblaze_0_axi_intc` | `xilinx.com:ip:axi_intc` | v4.1 | Fast interrupt controller |
| `xlconcat_0` | `xilinx.com:ip:xlconcat` | v2.1 | 3-input interrupt aggregator |
| `clk_wiz_1` | `xilinx.com:ip:clk_wiz` | v6.0 | 100 MHz MMCM clock generator |
| `rst_clk_wiz_1_100M` | `xilinx.com:ip:proc_sys_reset` | v5.0 | Synchronized system/peripheral reset controller |
| `mdm_1` | `xilinx.com:ip:mdm` | v3.2 | MicroBlaze JTAG debug module |
| `axis_conv3x3_wrapper_0` | `xilinx.com:module_ref:axis_conv3x3_wrapper` | v1.0 | RTL wrapper for HLS `conv_3x3_relu` core |

---

## Embedded Software

The bare-metal firmware in [`software/src/cnn_soc_app_main.c`](../software/src/cnn_soc_app_main.c) (also tracked inside the Vitis application at [`vitis_workspace/cnn_app_component/src/main.c`](../vitis_workspace/cnn_app_component/src/main.c)) drives the accelerator through an 8-step test sequence:

1. **Initialize AXI DMA** — Looks up device ID `0` (`XAxiDma_LookupConfig`) and verifies Simple (non-SG) mode.
2. **Configure CNN Core** — Reads status (`0x04`), writes control (`0x00 = 0x00000001`), and sets parameter register (`0x0C = 0x00000101`).
3. **Load Test Pattern** — Writes `768` bytes (`16×16×3`, pattern `0xDEADBEEF`) into the input buffer and clears `256` bytes at `OUTPUT_OFFSET = 1024`.
4. **Start DMA Channels** — Launches `XAxiDma_SimpleTransfer` for both `MM2S` (768 B) and `S2MM` (256 B).
5. **Trigger Computation** — Sets bit `0` in `CNN_CTRL_OFFSET` (`0x00`).
6. **Inspect Status Flags** — Decodes `Busy` (bit 0), `Done` (bit 1), and `Ready` (bit 2) from `CNN_STATUS_OFFSET` (`0x04`).
7. **Wait for DMA Completion** — Polls `XAXIDMA_SR_OFFSET` for idle/error with a 10 s timeout.
8. **Verify Output** — Prints the first 16 output words and counts non-zero values.

> [!TIP]
> [`software/templates/vitis_template_cnn_app.c`](../software/templates/vitis_template_cnn_app.c) provides an earlier template targeting `XPAR_AXI_BRAM_CTRL_0_S_AXI_BASEADDR` (`0xC000_0000`). Note that the current Vitis 2025.2 BSP uses SDT-based canonical names in [`xparameters.h`](../vitis_workspace/cnn_platform/microblaze_0/standalone_microblaze_0/bsp/include/xparameters.h) (`XPAR_AXIS_CONV3X3_WRAPPER_0_BASEADDR`, `XPAR_XBRAM_0_BASEADDR`, `XPAR_XAXIDMA_0_BASEADDR`).

### CNN AXI4-Lite Register Offsets (Used by Firmware)

| Offset | Register | Description |
|---|---|---|
| `0x00` | `CNN_CTRL_OFFSET` | Bit `0`: Enable / Start computation |
| `0x04` | `CNN_STATUS_OFFSET` | Bit `0`: Busy, Bit `1`: Done, Bit `2`: Ready |
| `0x08` | `CNN_CONFIG_OFFSET` | Layer / mode configuration |
| `0x0C` | `CNN_PARAM_OFFSET` | Convolution parameters (e.g., stride/padding) |

---

## Repository Structure

```text
cnn_accelerator/
├── cnn_accelerator.xpr                    # Vivado 2025.1 project file
├── cnn_accelerator.srcs/
│   ├── constrs_1/new/
│   │   └── axis_conv3x3_wrapper.xdc       # Constraints file (currently empty)
│   └── sources_1/bd/cnn_soc/
│       ├── cnn_soc.bd                     # Vivado IP Integrator block design
│       ├── cnn_soc.bda                    # Block design address map
│       ├── ip/                            # IP configuration (.xci) & generated wrappers
│       ├── ipshared/                      # Shared IP HDL utilities (xlconcat, xlconstant)
│       └── ui/                            # Block design layout metadata
├── docs/images/
│   ├── block_design.png                   # Vivado block design diagram
│   └── device_layout.png                  # Post-synthesis FPGA device layout
├── hardware_export/
│   └── cnn_soc_wrapper.xsa                # Exported hardware archive (bitstream + .hwh + .mmi)
├── scripts/
│   ├── create_app.py                      # Vitis 2025.x Python API platform & app builder
│   ├── create_platform.{ps1,tcl,bat,sh}   # XSCT-based platform creation helpers
│   └── setup_vitis_project.{tcl,bat}      # Legacy batch/TCL Vitis setup scripts
├── software/
│   ├── src/cnn_soc_app_main.c             # Main bare-metal MicroBlaze C application
│   └── templates/vitis_template_cnn_app.c # Earlier template targeting AXI BRAM base addr
├── vitis_workspace/
│   ├── cnn_platform/                      # Active Vitis 2025.2 Unified platform + standalone BSP
│   ├── cnn_app_component/                 # Active CMake-based application component (main.c, lscript.ld)
│   ├── cnn_soc_platform/                  # Earlier platform container (.spr)
│   └── _ide/                              # Vitis workspace settings, launch.json & journal scripts
├── .gitignore                             # Excludes Vivado caches/runs & Vitis build artifacts
└── README.md
```

---

## Getting Started

### Prerequisites

- **AMD Vivado 2025.1** (for opening/synthesizing `cnn_accelerator.xpr` and exporting `.xsa`)
- **AMD Vitis 2025.2** (Unified IDE, for building `cnn_platform` and `cnn_app_component`)
- **Target Hardware:** Xilinx/AMD Artix-7 FPGA board featuring `xc7a50tcpg236-1` + JTAG programmer
- **Companion HLS IP Repository (required for Vivado rebuilds):** `AI_ACCELERATOR_CNN` placed as a sibling directory (`../AI_ACCELERATOR_CNN/`), providing:
  - `ip_repo/conv_3x3_relu/verilog/*.v`
  - `hls_src/axis_conv3x3_wrapper.v`

### 1. Clone the Repository

> [!IMPORTANT]
> On Windows, some Vivado IP paths under `cnn_accelerator.srcs/` exceed the legacy 260-character `MAX_PATH` limit. Clone with `core.longpaths=true` enabled:

```bash
git clone -c core.longpaths=true https://github.com/anujgite10-10/cnn_accelerator.git
cd cnn_accelerator
```

### 2. Hardware Flow (Vivado 2025.1)

If you want to use the pre-built hardware right away, you can skip directly to step 3 using [`hardware_export/cnn_soc_wrapper.xsa`](../hardware_export/cnn_soc_wrapper.xsa).

To inspect or rebuild hardware in Vivado:

1. Ensure the companion `AI_ACCELERATOR_CNN` repo is located next to this directory (`../AI_ACCELERATOR_CNN/`).
2. Add your target board's clock and reset pin constraints (`sys_clk`, `sys_rst`) to [`axis_conv3x3_wrapper.xdc`](../cnn_accelerator.srcs/constrs_1/new/axis_conv3x3_wrapper.xdc).
3. Launch **Vivado 2025.1** and open `cnn_accelerator.xpr`.
4. Run synthesis, implementation, bitstream generation, and hardware export in the Vivado Tcl Console:

```tcl
launch_runs synth_1 -jobs 4
wait_on_run synth_1
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
write_hw_platform -fixed -include_bit -force hardware_export/cnn_soc_wrapper.xsa
```

### 3. Software Flow (Vitis 2025.2 Unified IDE)

**Option A — Open the pre-configured Vitis workspace (recommended):**

1. Launch **AMD Vitis 2025.2** and open `vitis_workspace/` as your workspace.
2. Build `cnn_platform` (standalone BSP on `microblaze_0`).
3. Build `cnn_app_component` (uses [`lscript.ld`](../vitis_workspace/cnn_app_component/src/lscript.ld), mapped to `0x0000_0050`–`0x0000_FFFF` in LMB BRAM).

**Option B — Recreate workspace via Vitis Python CLI:**

Update the hardcoded workspace/XSA paths inside [`scripts/create_app.py`](../scripts/create_app.py) to match your local clone path, then run:

```bash
vitis -s scripts/create_app.py
```

*(Note: Several scripts in `scripts/` contain machine-specific paths such as `C:/Users/Anuj/cnn_accelerator` and `C:\AMDDesignTools\2025.2\Vitis`; update those before running outside the original development environment.)*

### 4. Program & Run on Hardware

1. Connect your Artix-7 FPGA board via JTAG.
2. Either program the device with the bitstream from Vivado **Hardware Manager**, or use the Vitis launch configuration ([`launch.json`](../vitis_workspace/cnn_app_component/_ide/launch.json)) which programs `cnn_soc_wrapper.bit` and downloads `cnn_app_component.elf` onto `microblaze_0`.

---

## Current Status & Integration Notes

Based on the current repository state, keep the following items in mind when building or extending the design:

1. **External HLS RTL Dependency:** `cnn_accelerator.xpr` references `$PPRDIR/../AI_ACCELERATOR_CNN/ip_repo` and `$PPRDIR/../AI_ACCELERATOR_CNN/hls_src/axis_conv3x3_wrapper.v`, which live outside this repository.
2. **AXI4-Stream Wiring in `cnn_soc.bd`:** `axis_dwidth_converter_0/M_AXIS` (96-bit) and `axis_dwidth_converter_1/S_AXIS` (96-bit) are currently unconnected (`__NOC__`), and `axis_conv3x3_wrapper_0` only exposes `s_axi_control`, `ap_clk`, `ap_rst_n`, and `interrupt` in the block design. Completing the stream port wiring between the width converters and `axis_conv3x3_wrapper_0` is required for end-to-end streaming inference.
3. **DMA Buffer Address Space:** In `cnn_soc.bd`, `axi_dma_0` accesses `0xC000_0000`–`0xC000_1FFF` (`axi_bram_ctrl_0`, 8 KB), whereas `cnn_soc_app_main.c` currently sets `BRAM_BASEADDR` to `XPAR_XBRAM_0_BASEADDR` (`0x0`, MicroBlaze LMB local memory, which also holds the ELF code/stack/heap per `lscript.ld`). To share buffers between MicroBlaze and AXI DMA, either expose `axi_bram_ctrl_0` on the MicroBlaze AXI interconnect or adjust the DMA address space/memory sharing accordingly.
4. **Board Constraints & UART Console:** [`axis_conv3x3_wrapper.xdc`](../cnn_accelerator.srcs/constrs_1/new/axis_conv3x3_wrapper.xdc) is currently empty (no physical pin or clock constraints), and no UART IP is present in `cnn_soc.bd` (`standalone_stdout` is `None` in `bsp.yaml`). Add board pin constraints and an `axi_uartlite` (or MDM UART) peripheral before testing `xil_printf` output on physical hardware.

---

## Author

**Anuj Gite**
- GitHub: [@anujgite10-10](https://github.com/anujgite10-10)
