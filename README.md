<h1 align="center">Real-Time MRI Analysis CNN SoC on Artix-7</h1>

<p align="center">
  <b>Vitis HLS 3×3 convolution + ReLU engine · MicroBlaze · AXI DMA zero-copy streaming · 32 KB shared AXI BRAM</b><br/>
  Digilent Basys 3 · AMD/Xilinx Artix-7 <code>xc7a35tcpg236-1</code> · 100 MHz
</p>

<p align="center">
  <img src="https://img.shields.io/badge/FPGA-Basys%203%20%C2%B7%20Artix--7%20xc7a35t-000000?style=for-the-badge" alt="FPGA"/>
  <img src="https://img.shields.io/badge/HLS-Vitis%20HLS-000000?style=for-the-badge" alt="Vitis HLS"/>
  <img src="https://img.shields.io/badge/CPU-MicroBlaze-000000?style=for-the-badge" alt="MicroBlaze"/>
  <img src="https://img.shields.io/badge/Bus-AXI4--Stream%20%7C%20AXI4--Lite-000000?style=for-the-badge" alt="AXI"/>
  <img src="https://img.shields.io/badge/C%20sim-passing-000000?style=for-the-badge" alt="C simulation passing"/>
</p>

<p align="center">
  <img src="docs/images/mri_pipeline.png" alt="MRI slice, denoised slice and edge map produced by the conv3x3_relu C model" width="95%"/>
  <br/><sub>Output of the conv3x3_relu engine's C simulation on a 128×128 MRI phantom slice (<code>scripts/run_csim.sh</code>).</sub>
</p>

---

## Overview

A CNN inference System-on-Chip for **real-time MRI slice analysis** on an Artix-7 FPGA.

- **HLS-generated 3×3 convolution + ReLU engine** (`hls/conv3x3_relu.cpp`). It is fully pipelined at II=1, processes **4 pixels per clock** (36 int8 MACs per cycle), uses BRAM line buffers so every pixel is read once, and has run-time programmable kernel, shift and bias over AXI4-Lite.
- **MicroBlaze integration over AXI4-Stream and AXI DMA.** The DMA streams frames from memory into the engine and back (`MM2S → s_in`, `s_out → S2MM`) with TLAST framing.
- **Zero-copy data streaming through a 32 KB shared AXI BRAM.** The CPU and the DMA both address the same BRAM. A slice lands in `BUF_A`, the engine writes pass 1 into `BUF_B`, pass 2 goes back into `BUF_A`, and the CPU reads the results in place. No pixel is ever copied by software.
- **Embedded C control software** (`firmware/src`) with register-level drivers for AXI DMA simple mode, the HLS engine and the AXI timer. It runs the two-pass MRI pipeline, a **CPU-only baseline** of the same computation, a bit-exact comparison, and the speedup measurement.
- **MRI analysis.** Gaussian denoising → Laplacian edge enhancement in hardware, then two-level Otsu segmentation (background / brain tissue / skull rim), tissue statistics and edge density on the CPU.
- **Performance target: ≥3× faster inference than the CPU-only MicroBlaze baseline.** The firmware measures the speedup on the board with the AXI timer and prints it over UART.

---

## Target board

<p align="center">
  <img src="https://www.amd.com/content/dam/amd/en/images/products/boards/2410750-artix-7-xc7a35t-board-product.jpg" alt="Digilent Basys 3 FPGA board" width="55%"/>
  <br/><sub>Digilent Basys 3 (image: AMD University Program)</sub>
</p>

| | |
|---|---|
| Board | Digilent Basys 3 |
| FPGA | AMD/Xilinx Artix-7 `xc7a35tcpg236-1` |
| Clock | 100 MHz on-board oscillator (W5) |
| Reset | Centre push button BTNC (U18) |
| Console | USB-UART bridge (B18/A18), 115200 8N1, shared micro-USB with JTAG |

---

## System architecture

```mermaid
%%{init: {'theme':'base','themeVariables':{'background':'#ffffff','primaryColor':'#ffffff','primaryTextColor':'#000000','primaryBorderColor':'#000000','secondaryColor':'#ffffff','tertiaryColor':'#ffffff','lineColor':'#a0a0a0','textColor':'#ffffff','clusterBkg':'#474747','clusterBorder':'#2b2b2b','edgeLabelBackground':'#474747','fontFamily':'Arial','fontSize':'13px'}}}%%
flowchart TB
    subgraph SOC["MRI CNN SoC · Basys 3 · Artix-7 xc7a35tcpg236-1 · 100 MHz"]
        direction TB
        CLK["Clocking Wizard<br/>100 MHz · proc_sys_reset"]
        MB["MicroBlaze<br/>HW multiplier · barrel shifter"]
        LMB[("LMB BRAM<br/>128 KB<br/>code · CPU baseline")]
        subgraph CTRL["AXI4-Lite control plane"]
            direction LR
            XBAR["AXI Interconnect"]
            TMR["AXI Timer<br/>cycle counter"]
            UART["UART Lite<br/>115200 8N1"]
            INTC["AXI INTC<br/>5 sources"]
        end
        subgraph DATA["Zero-copy data plane"]
            direction LR
            SBRAM[("Shared AXI BRAM<br/>32 KB<br/>BUF_A · BUF_B")]
            DMA["AXI DMA<br/>simple mode<br/>MM2S · S2MM"]
            CONV["conv3x3_relu<br/>Vitis HLS engine<br/>4 px / clock"]
        end
    end
    CLK --> MB
    MB <-->|"ILMB / DLMB"| LMB
    MB -->|"M_AXI_DP"| XBAR
    XBAR -->|"regs"| DMA
    XBAR -->|"s_axi_control"| CONV
    XBAR --> TMR
    XBAR --> UART
    XBAR -->|"frame in / results out"| SBRAM
    DMA <-->|"M_AXI_MM2S / S2MM"| SBRAM
    DMA -->|"M_AXIS_MM2S · 32b"| CONV
    CONV -->|"s_out · 32b · TLAST"| DMA
    DMA -.->|"irq"| INTC
    CONV -.->|"ap_done irq"| INTC
    INTC -.-> MB

    classDef default fill:#ffffff,stroke:#000000,color:#000000
    linkStyle default stroke:#a0a0a0,color:#ffffff
    style SOC fill:#474747,stroke:#2b2b2b,color:#ffffff
    style CTRL fill:#474747,stroke:#2b2b2b,color:#ffffff
    style DATA fill:#474747,stroke:#2b2b2b,color:#ffffff
```

| Block | IP | Role |
|---|---|---|
| `microblaze_0` | MicroBlaze, 128 KB LMB | Control plane, CPU-only baseline, MRI analysis. HW multiplier and barrel shifter enabled, so the baseline is a fair one |
| `conv3x3_relu_0` | Vitis HLS (this repo) | 3×3 conv + ReLU, 4 px/clock, AXI4-Stream in/out, AXI4-Lite control, `ap_done` interrupt |
| `axi_dma_0` | AXI DMA, simple mode | `MM2S` BRAM → engine, `S2MM` engine → BRAM, 32-bit streams, 16-beat bursts |
| `axi_bram_ctrl_0` + BRAM | 32 KB | Shared frame memory, mapped for **both** MicroBlaze and DMA at `0xC000_0000` |
| `axi_timer_0` | AXI Timer | Free-running 100 MHz cycle counter for benchmarking |
| `axi_uartlite_0` | UART Lite | 115200 8N1 console |
| `microblaze_0_axi_intc` | AXI INTC | DMA MM2S/S2MM, engine, timer and UART interrupts |

---

## conv3x3_relu engine micro-architecture

```mermaid
%%{init: {'theme':'base','themeVariables':{'background':'#ffffff','primaryColor':'#ffffff','primaryTextColor':'#000000','primaryBorderColor':'#000000','secondaryColor':'#ffffff','tertiaryColor':'#ffffff','lineColor':'#a0a0a0','textColor':'#ffffff','clusterBkg':'#474747','clusterBorder':'#2b2b2b','edgeLabelBackground':'#474747','fontFamily':'Arial','fontSize':'13px'}}}%%
flowchart TB
    subgraph ENG["conv3x3_relu · PIPELINE II=1 · (H+1) x (W/4+1) iterations"]
        direction TB
        IN["s_in · AXI4-Stream<br/>32b = 4 x uint8 pixels"]
        subgraph LB["Line buffers · BRAM"]
            direction LR
            L0["line0<br/>row y-2<br/>64 x 32b"]
            L1["line1<br/>row y-1<br/>64 x 32b"]
        end
        WIN["Sliding window<br/>3 rows x 3 words = 3 x 12 px<br/>zero padding at borders"]
        subgraph MAC["4 parallel MAC lanes"]
            direction LR
            M0["lane 0<br/>9 x int8 MAC"]
            M1["lane 1<br/>9 x int8 MAC"]
            M2["lane 2<br/>9 x int8 MAC"]
            M3["lane 3<br/>9 x int8 MAC"]
        end
        POST["+ bias → ReLU → >> shift → sat uint8"]
        OUT["s_out · AXI4-Stream<br/>4 pixels / beat · TLAST"]
        REG["AXI4-Lite regs<br/>width · height · k0123<br/>k4567 · k8_shift · bias"]
    end
    IN -->|"bot"| WIN
    L1 -->|"mid"| WIN
    L0 -->|"top"| WIN
    IN -.->|"write"| L1
    L1 -.->|"shift"| L0
    WIN -->|"3 x 6 px per lane"| MAC
    MAC -->|"4 x int32 acc"| POST
    POST --> OUT
    REG -->|"coefficients"| MAC

    classDef default fill:#ffffff,stroke:#000000,color:#000000
    linkStyle default stroke:#a0a0a0,color:#ffffff
    style ENG fill:#474747,stroke:#2b2b2b,color:#ffffff
    style LB fill:#474747,stroke:#2b2b2b,color:#ffffff
    style MAC fill:#474747,stroke:#2b2b2b,color:#ffffff
```

**Arithmetic** (identical in HLS, the C baseline and the NumPy golden model):

```text
acc = bias + Σ k[r][c] · in[y+r-1][x+c-1]        int8 × uint8 → int32, zero padding
out = min(255, max(acc, 0) >> shift)              ReLU, shift, saturate to uint8
```

**Register map** (`s_axi_control`, Vitis HLS layout; the firmware picks up the generated `xconv3x3_relu_hw.h` automatically when it is present):

| Offset | Register | Description |
|---|---|---|
| `0x00` | `AP_CTRL` | bit 0 `ap_start`, bit 1 `ap_done`, bit 2 `ap_idle`, bit 3 `ap_ready` |
| `0x10` | `width` | pixels per row, multiple of 4, ≤ 256 |
| `0x18` | `height` | rows, ≥ 1 |
| `0x20` | `k0123` | int8 `k[0..3]`, `k[0]` in bits 7:0 |
| `0x28` | `k4567` | int8 `k[4..7]` |
| `0x30` | `k8_shift` | int8 `k[8]` in bits 7:0, shift in bits 12:8 |
| `0x38` | `bias` | int32 accumulator bias |

**Stream format:** 32-bit beats, 4 pixels per beat (pixel `x` in bits 7:0), row-major, `TLAST` on the last beat of the frame. A 128×128 slice is 4096 beats in each direction.

---

## Zero-copy data flow

```mermaid
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#ffffff','primaryTextColor':'#000000','primaryBorderColor':'#000000','lineColor':'#555555','actorBkg':'#ffffff','actorBorder':'#000000','actorTextColor':'#000000','signalColor':'#d0d0d0','signalTextColor':'#ffffff','noteBkgColor':'#2b2b2b','noteTextColor':'#ffffff','noteBorderColor':'#2b2b2b','activationBkgColor':'#d0d0d0','activationBorderColor':'#000000','sequenceNumberColor':'#000000','fontFamily':'Arial'}}}%%
sequenceDiagram
    autonumber
    participant CPU as MicroBlaze firmware
    participant BRAM as Shared BRAM 32 KB
    participant DMA as AXI DMA
    participant ENG as conv3x3_relu
    rect rgb(71, 71, 71)
        Note over CPU,BRAM: frame lands in BUF_A (no copy afterwards)
        CPU->>ENG: width, height, Gaussian kernel, shift, bias
        CPU->>DMA: S2MM_DA = BUF_B, S2MM_LENGTH = 16 KB
        CPU->>ENG: ap_start
        CPU->>DMA: MM2S_SA = BUF_A, MM2S_LENGTH = 16 KB
        DMA->>BRAM: burst read BUF_A
        DMA->>ENG: 4096 beats over AXI4-Stream
        ENG->>DMA: 4096 beats, TLAST on last
        DMA->>BRAM: burst write BUF_B
        DMA-->>CPU: S2MM IOC (pass 1 done)
        Note over CPU,ENG: pass 2 reuses the buffers in place: BUF_B to Laplacian to BUF_A
        CPU->>BRAM: read BUF_B and BUF_A directly for analysis
    end
```

```mermaid
%%{init: {'theme':'base','themeVariables':{'background':'#ffffff','primaryColor':'#ffffff','primaryTextColor':'#000000','primaryBorderColor':'#000000','secondaryColor':'#ffffff','tertiaryColor':'#ffffff','lineColor':'#a0a0a0','textColor':'#ffffff','clusterBkg':'#474747','clusterBorder':'#2b2b2b','edgeLabelBackground':'#474747','fontFamily':'Arial','fontSize':'13px'}}}%%
flowchart TB
    subgraph MAP["Address map · platform_cfg.h"]
        direction TB
        A1["0x0000_0000 · LMB BRAM 128 KB<br/>code · stack · CPU baseline buffers"]
        A2["0x4060_0000 · AXI UART Lite"]
        A3["0x41C0_0000 · AXI Timer"]
        A4["0x41E0_0000 · AXI DMA"]
        A5["0x44A0_0000 · conv3x3_relu"]
        subgraph SH["0xC000_0000 · Shared AXI BRAM 32 KB · CPU + DMA"]
            direction LR
            BA["BUF_A<br/>0xC000_0000<br/>16 KB · input / pass 2 out"]
            BB["BUF_B<br/>0xC000_4000<br/>16 KB · pass 1 out"]
        end
    end
    A1 ~~~ A2 ~~~ A3 ~~~ A4 ~~~ A5 ~~~ SH
    BA -->|"pass 1"| BB
    BB -->|"pass 2"| BA

    classDef default fill:#ffffff,stroke:#000000,color:#000000
    linkStyle default stroke:#a0a0a0,color:#ffffff
    style MAP fill:#474747,stroke:#2b2b2b,color:#ffffff
    style SH fill:#474747,stroke:#2b2b2b,color:#ffffff
```

Both 16 KB frame buffers live inside the 32 KB shared BRAM. They alternate between source and destination, so a multi-layer pipeline can be chained entirely in place.

---

## MRI processing pipeline

```mermaid
%%{init: {'theme':'base','themeVariables':{'background':'#ffffff','primaryColor':'#ffffff','primaryTextColor':'#000000','primaryBorderColor':'#000000','secondaryColor':'#ffffff','tertiaryColor':'#ffffff','lineColor':'#a0a0a0','textColor':'#ffffff','clusterBkg':'#474747','clusterBorder':'#2b2b2b','edgeLabelBackground':'#474747','fontFamily':'Arial','fontSize':'13px'}}}%%
flowchart LR
    subgraph PIPE["MRI slice processing"]
        direction LR
        subgraph SRC["Input"]
            direction TB
            PH["128 x 128 MRI slice<br/>Shepp-Logan phantom<br/>+ lesion + Rician noise"]
            REAL["or your own slice<br/>--input slice.png"]
        end
        subgraph HW["FPGA fabric · conv3x3_relu"]
            direction TB
            P1["Pass 1 · Gaussian denoise<br/>[1 2 1; 2 4 2; 1 2 1] >> 4"]
            P2["Pass 2 · Laplacian edges<br/>[-1 -1 -1; -1 8 -1; -1 -1 -1]"]
        end
        subgraph SW["MicroBlaze · analysis"]
            direction TB
            OT["Two-level Otsu<br/>background · tissue · skull rim"]
            ST["Tissue area · mean intensity<br/>edge density · slices / s"]
        end
        PH --> P1
        REAL --> P1
        P1 -->|"BUF_B"| P2
        P1 -->|"denoised"| OT
        P2 -->|"BUF_A · edge map"| ST
        OT --> ST
    end

    classDef default fill:#ffffff,stroke:#000000,color:#000000
    linkStyle default stroke:#a0a0a0,color:#ffffff
    style SRC fill:#474747,stroke:#2b2b2b,color:#ffffff
    style HW fill:#474747,stroke:#2b2b2b,color:#ffffff
    style SW fill:#474747,stroke:#2b2b2b,color:#ffffff
    style PIPE fill:#474747,stroke:#2b2b2b,color:#ffffff
```

| Stage | Where | Kernel / method |
|---|---|---|
| Input | `python/mri_phantom.py` | 128×128 modified Shepp-Logan head phantom with a hyper-intense lesion and Rician magnitude noise, or a real slice with `--input slice.png` |
| Pass 1 | FPGA | Gaussian `[1 2 1; 2 4 2; 1 2 1] >> 4`, which removes noise |
| Pass 2 | FPGA | Laplacian `[-1 -1 -1; -1 8 -1; -1 -1 -1]` with ReLU, giving tissue boundaries and the lesion rim |
| Analysis | MicroBlaze | Two-level Otsu (background / tissue / skull rim), tissue area and mean, edge pixels > 32 |

---

## Verification

`scripts/run_csim.sh` builds the HLS source with plain `g++` (through `hls/sim_shim`, so no AMD tools are needed) and runs `hls/tb_conv3x3_relu.cpp`:

- **44 randomised tests.** Random images, kernels (including saturating ±127/−128 extremes), shifts and biases across corner-case sizes: 1-, 2- and 3-row frames, 4-pixel-wide frames, and the 256-pixel maximum width. Every pixel is compared with `common/conv_ref.c`, and the beat count and `TLAST` position are checked.
- **MRI two-pass pipeline.** The engine output for both passes is **bit-exact** against the C reference and the independent NumPy model.

```text
$ ./scripts/run_csim.sh
[phantom] modified Shepp-Logan phantom, seed 7: 128x128, mean=34.3, edge pixels (>32)=1018
[csim] randomised: 44/44 tests passed
[csim] MRI 128x128 two-pass pipeline: bit-exact vs C reference and NumPy (edge pixels > 32: 1018)
[csim] ALL TESTS PASSED
[render] wrote docs/images/mri_pipeline.png
```

The same testbench runs in Vitis HLS (`csim_design`), and C/RTL co-simulation (`cosim_design`) is part of `hls/run_hls.tcl`.

On the board, the firmware checks the hardware output of both passes against the CPU baseline pixel by pixel before it reports any timing.

---

## Benchmark method

| | CPU-only baseline | Hardware path |
|---|---|---|
| Work | Gaussian + Laplacian on a 128×128 slice | Same two passes |
| Code | `conv3x3_relu_ref()` in `common/conv_ref.c`, a tight interior loop with no per-pixel branches | `accel_run_pass()` × 2 in `firmware/src/hw_drivers.c` |
| Data location | MicroBlaze LMB (single-cycle, the best case for the CPU) | Shared AXI BRAM, streamed by AXI DMA |
| Timing | `axi_timer_0` at 100 MHz, average of 10 runs | Same, including DMA and engine programming |
| Target | — | **≥3× faster than the CPU-only baseline** |

Expected UART output format:

```text
[BENCH] average of 10 runs, two conv passes per slice
  CPU-only (MicroBlaze)        <cycles>  <ms>
  HW (DMA + conv3x3_relu)      <cycles>  <ms>
  Speedup                      <x.xx>x
  HW throughput                <n> slices/s
[CHECK] pass 1 mismatches: 0, pass 2 mismatches: 0 -> bit-exact
[MRI] Otsu thresholds     background 30, skull rim 96
[MRI] tissue area         6204 px (37% of slice)
...
```

The MRI statistics above come from the host build of the same firmware code on the default phantom.

---

## Build and run

```mermaid
%%{init: {'theme':'base','themeVariables':{'background':'#ffffff','primaryColor':'#ffffff','primaryTextColor':'#000000','primaryBorderColor':'#000000','secondaryColor':'#ffffff','tertiaryColor':'#ffffff','lineColor':'#a0a0a0','textColor':'#ffffff','clusterBkg':'#474747','clusterBorder':'#2b2b2b','edgeLabelBackground':'#474747','fontFamily':'Arial','fontSize':'13px'}}}%%
flowchart LR
    subgraph BUILD["Build flow"]
        direction LR
        subgraph HOST["Host · no FPGA tools needed"]
            direction TB
            PY["python/mri_phantom.py<br/>slice + NumPy golden"]
            CS["scripts/run_csim.sh<br/>g++ C simulation"]
        end
        subgraph AMD["AMD tools"]
            direction TB
            HLS["hls/run_hls.tcl<br/>csim · csynth · cosim · export IP"]
            VIV["vivado/build_mri_soc.tcl<br/>block design · bitstream · .xsa"]
            VIT["scripts/create_mri_app.py<br/>platform · firmware .elf"]
        end
        BOARD["Artix-7 board<br/>UART: speedup · bit-exact · MRI stats"]
        PY --> CS --> HLS --> VIV --> VIT --> BOARD
    end

    classDef default fill:#ffffff,stroke:#000000,color:#000000
    linkStyle default stroke:#a0a0a0,color:#ffffff
    style HOST fill:#474747,stroke:#2b2b2b,color:#ffffff
    style AMD fill:#474747,stroke:#2b2b2b,color:#ffffff
    style BUILD fill:#474747,stroke:#2b2b2b,color:#ffffff
```

### 1. C simulation (any Linux/macOS/WSL machine)

```bash
pip install numpy pillow
./scripts/run_csim.sh                       # synthetic phantom
./scripts/run_csim.sh --input my_slice.png  # your own MRI slice (resized to 128x128)
```

This also regenerates `firmware/src/mri_slice.h`, so the board runs on the same slice.

### 2. HLS synthesis and IP export (Vitis HLS)

```bash
vitis-run --mode hls --tcl hls/run_hls.tcl   # or: vitis_hls -f hls/run_hls.tcl
```

This runs csim, csynth at 100 MHz on `xc7a35tcpg236-1`, cosim, and exports the IP to `build/hls/ip_repo/`.

### 3. Hardware (Vivado)

1. Pins in `constraints/mri_soc_pins.xdc` are set for the Basys 3: 100 MHz clock W5, centre button U18 (reset), USB-UART B18/A18.
2. Run:

```bash
vivado -mode batch -source vivado/build_mri_soc.tcl
```

This builds the block design shown above, then runs synthesis, implementation and bitstream, and writes `build/mri_soc.xsa`. Utilization and timing reports go to `build/reports/`.

### 4. Firmware (Vitis Unified)

```bash
vitis -s scripts/create_mri_app.py
```

This creates the standalone platform from the `.xsa` and builds `mri_app.elf` from `firmware/src` and `common/`.

### 5. Run on the board

Connect the Basys 3 over its micro-USB port (JTAG + UART), program the bitstream, download `mri_app.elf` to `microblaze_0`, and open a serial terminal at 115200 8N1.

---

## Repository structure

```text
cnn_accelerator/
├── hls/
│   ├── conv3x3_relu.cpp/.h       # HLS engine (AXI4-Stream + AXI4-Lite, II=1, 4 px/clk)
│   ├── tb_conv3x3_relu.cpp       # randomised + MRI testbench (Vitis csim and g++)
│   ├── run_hls.tcl               # csim → csynth → cosim → IP export
│   └── sim_shim/                 # minimal hls::stream / ap_axiu for g++ builds
├── common/conv_ref.c/.h          # bit-exact C model = CPU-only baseline
├── firmware/src/
│   ├── main.c                    # benchmark, bit-exact check, MRI analysis
│   ├── hw_drivers.c/.h           # AXI DMA (simple mode), conv engine, AXI timer
│   ├── mri_pipeline.c/.h         # kernels, CPU pipeline, two-level Otsu analysis
│   ├── platform_cfg.h            # address map, shared BRAM buffers
│   └── mri_slice.h               # generated 128x128 slice
├── python/
│   ├── mri_phantom.py            # MRI phantom / slice loader + NumPy golden model
│   └── render_results.py         # docs/images/mri_pipeline.png
├── vivado/build_mri_soc.tcl      # block design, implementation, .xsa export
├── constraints/mri_soc_pins.xdc  # board pins (clock, reset, UART)
├── scripts/
│   ├── run_csim.sh               # one-command C simulation
│   └── create_mri_app.py         # Vitis platform + application
├── docs/images/                  # pipeline figure, Vivado block design
└── data/                         # test slice, golden and simulated outputs (PGM)
```

---

## Vivado block design

<p align="center">
  <img src="docs/images/block_design.png" alt="Vivado IP Integrator block design" width="100%"/>
  <br/><sub>Vivado IP Integrator view of the first hardware build: MicroBlaze, AXI DMA, AXI BRAM and the conv3x3 engine on Artix-7.</sub>
</p>

---

## Author

**Anuj Gite** · B.Tech EXTC, Sardar Patel Institute of Technology, Mumbai · [@anujgite10-10](https://github.com/anujgite10-10)
