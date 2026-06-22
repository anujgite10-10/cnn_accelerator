<p align="center">
  <img src="docs/images/block_design.png" alt="CNN SoC Block Design" width="90%"/>
</p>

<h1 align="center">🧠 CNN Accelerator on FPGA</h1>

<p align="center">
  <b>A hardware-accelerated Convolutional Neural Network (CNN) inference engine built on Xilinx Artix-7 FPGA</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/FPGA-Artix--7-blue?style=for-the-badge&logo=amd" alt="FPGA"/>
  <img src="https://img.shields.io/badge/Vivado-2025.1-orange?style=for-the-badge" alt="Vivado"/>
  <img src="https://img.shields.io/badge/Processor-MicroBlaze-green?style=for-the-badge" alt="MicroBlaze"/>
  <img src="https://img.shields.io/badge/Interface-AXI4--Stream-purple?style=for-the-badge" alt="AXI4"/>
  <img src="https://img.shields.io/badge/License-MIT-yellow?style=for-the-badge" alt="License"/>
</p>

---

## 📖 Overview

This project implements a **CNN inference accelerator** as a complete System-on-Chip (SoC) on the **Xilinx Artix-7 (xc7a50tcpg236-1)** FPGA. The design features a custom 3×3 convolution + ReLU hardware engine integrated with a MicroBlaze soft processor via AXI4-Stream interfaces, enabling efficient hardware-software co-design for edge AI inference.

### Key Highlights

- 🔧 **Custom HLS-generated CNN core** — 3×3 Convolution with ReLU activation, synthesized via Vivado HLS
- ⚡ **AXI4-Stream data path** — Zero-copy streaming between DMA, width converters, and CNN core
- 🖥️ **MicroBlaze soft processor** — Runs control software, orchestrates DMA transfers, and reads results
- 🔀 **AXI DMA engine** — Hardware scatter-gather–capable DMA for high-throughput memory ↔ stream transfers
- 💾 **Shared BRAM** — 32 KB AXI BRAM for input/output data exchange between software and hardware

---

## 🏗️ System Architecture

```
                    ┌─────────────────────────────────────────────────────┐
                    │                  CNN SoC (Artix-7)                  │
                    │                                                     │
  sys_clk ──────►   │  ┌───────────┐     ┌────────────┐                  │
                    │  │ Clk Wiz   │────►│ MicroBlaze │                  │
  reset_n ──────►   │  │ (100 MHz) │     │ Processor  │                  │
                    │  └───────────┘     └─────┬──────┘                  │
                    │                          │ AXI4-Lite               │
                    │              ┌───────────┼───────────┐             │
                    │              ▼           ▼           ▼             │
                    │         ┌─────────┐ ┌─────────┐ ┌────────┐        │
                    │         │ AXI DMA │ │AXI BRAM │ │  CNN   │        │
                    │         │ Engine  │ │  Ctrl   │ │Control │        │
                    │         └────┬────┘ └────┬────┘ └────────┘        │
                    │              │           │                         │
                    │         MM2S │    ┌──────┴──────┐                  │
                    │         S2MM │    │  Block RAM  │                  │
                    │              │    │   (32 KB)   │                  │
                    │              ▼    └─────────────┘                  │
                    │    ┌──────────────┐          ┌──────────────┐      │
                    │    │ AXI-Stream   │          │ AXI-Stream   │      │
                    │    │ Width Conv   │──────►   │ Width Conv   │      │
                    │    │ (32→8 bit)   │   CNN    │ (8→32 bit)   │      │
                    │    └──────────────┘  Engine   └──────────────┘      │
                    │                   ┌────────┐                       │
                    │                   │Conv 3×3│                       │
                    │                   │+ ReLU  │                       │
                    │                   └────────┘                       │
                    └─────────────────────────────────────────────────────┘
```

### Block Design

The complete Vivado block design showing all IP interconnections:

<p align="center">
  <img src="docs/images/block_design.png" alt="Vivado Block Design — CNN SoC" width="100%"/>
</p>

### FPGA Device Layout

Post-synthesis device utilization and placement on the Artix-7 fabric:

<p align="center">
  <img src="docs/images/device_layout.png" alt="FPGA Device Layout — Artix-7" width="100%"/>
</p>

---

## 📂 Project Structure

```
cnn_accelerator/
│
├── cnn_accelerator.xpr              # Vivado project file
├── cnn_accelerator.srcs/            # Vivado source files
│   ├── sources_1/bd/cnn_soc/        #   Block design + IP instances
│   ├── constrs_1/                   #   Timing & pin constraints (.xdc)
│   └── utils_1/                     #   Synthesis checkpoints
│
├── hardware_export/                 # Exported hardware
│   └── cnn_soc_wrapper.xsa         #   Hardware Specification Archive
│
├── scripts/                         # Build & automation scripts
│   ├── create_app.py               #   Vitis Python platform/app creator
│   ├── create_platform.ps1         #   PowerShell platform creation
│   ├── create_platform_cmd.bat     #   CMD platform creation
│   ├── create_platform_complete.tcl #  TCL platform creation
│   ├── create_vitis_platform.sh    #   Bash platform creation (Linux)
│   ├── setup_vitis_project.tcl     #   Vitis TCL project setup
│   └── setup_vitis_projects.bat    #   Full Vitis automation (Windows)
│
├── software/                        # Embedded application software
│   ├── src/
│   │   └── cnn_soc_app_main.c      #   Main CNN application (DMA + control)
│   └── templates/
│       └── vitis_template_cnn_app.c #  Reference template application
│
├── vitis_workspace/                 # Vitis IDE workspace
│   ├── cnn_platform/               #   Platform project
│   ├── cnn_soc_platform/           #   SoC platform project
│   └── cnn_app_component/          #   Application component
│
├── docs/images/                     # Documentation images
│   ├── block_design.png            #   SoC block design diagram
│   └── device_layout.png           #   FPGA device layout view
│
├── .gitignore                       # Git ignore rules
└── README.md                        # This file
```

---

## 🔧 IP Cores Used

| IP Core | Version | Purpose |
|---|---|---|
| **MicroBlaze** | v11.0 | 32-bit soft processor (control plane) |
| **AXI DMA** | v7.1 | Memory-mapped ↔ AXI-Stream DMA engine |
| **AXI Interconnect** | v2.1 | AXI4-Lite peripheral bus & memory bus |
| **AXI BRAM Controller** | v4.1 | AXI4 interface to Block RAM |
| **Block Memory Generator** | v8.4 | 32 KB dual-port BRAM |
| **AXI-Stream Data Width Converter** | v1.1 | 32-bit ↔ 8-bit stream adaptation |
| **Clock Wizard** | v6.0 | 100 MHz clock generation from sys_clk |
| **Processor System Reset** | v5.0 | Synchronized reset distribution |
| **AXI Interrupt Controller** | v4.1 | Interrupt aggregation for MicroBlaze |
| **MicroBlaze Debug Module** | v3.2 | JTAG debug interface |
| **Custom Conv3x3 + ReLU** | — | HLS-generated 3×3 convolution engine |

---

## 🚀 Getting Started

### Prerequisites

| Tool | Version | Purpose |
|---|---|---|
| AMD Vivado | 2025.1+ | FPGA synthesis & implementation |
| AMD Vitis | 2025.1+ | Embedded software development |
| Artix-7 FPGA Board | xc7a50tcpg236-1 | Target hardware |

### 1. Clone the Repository

```bash
git clone https://github.com/anujgite10-10/cnn_accelerator.git
cd cnn_accelerator
```

### 2. Open in Vivado

1. Launch **Vivado 2025.1**
2. Open the project: `File → Open Project → cnn_accelerator.xpr`
3. Vivado will regenerate cache, IP outputs, and simulation files automatically

### 3. Build the Hardware

```
# In Vivado TCL Console:
launch_runs synth_1 -jobs 4
wait_on_run synth_1
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
```

### 4. Export Hardware

```
# In Vivado TCL Console:
write_hw_platform -fixed -include_bit -force hardware_export/cnn_soc_wrapper.xsa
```

### 5. Create Vitis Platform & Application

**Option A — Windows Batch (recommended):**
```batch
cd scripts
setup_vitis_projects.bat
```

**Option B — PowerShell:**
```powershell
cd scripts
.\create_platform.ps1
```

**Option C — TCL:**
```bash
xsct scripts/create_platform_complete.tcl
```

### 6. Program & Run

1. Connect your FPGA board via JTAG
2. In Vivado: **Program Device** with the generated bitstream
3. In Vitis: **Run As → Launch on Hardware** to deploy the application

---

## 💻 Software Application

The embedded C application ([cnn_soc_app_main.c](software/src/cnn_soc_app_main.c)) runs on the MicroBlaze processor and performs:

1. **DMA Initialization** — Configures AXI DMA in Simple (non-SG) mode
2. **CNN Configuration** — Sets control/parameter registers via AXI-Lite
3. **Test Image Loading** — Writes test pattern data to shared BRAM
4. **DMA Transfers** — MM2S (BRAM → CNN) and S2MM (CNN → BRAM)
5. **CNN Trigger** — Starts convolution computation
6. **Status Monitoring** — Polls busy/done/ready status flags
7. **Output Verification** — Reads and displays convolution results

### Data Flow

```
  BRAM (Input)  ──DMA MM2S──►  Width Conv (32→8)  ──►  Conv3x3+ReLU  ──►  Width Conv (8→32)  ──DMA S2MM──►  BRAM (Output)
```

---

## 📊 Target Specifications

| Parameter | Value |
|---|---|
| **FPGA** | Xilinx Artix-7 (xc7a50tcpg236-1) |
| **Clock Frequency** | 100 MHz |
| **Processor** | MicroBlaze v11.0 (32-bit RISC) |
| **Local Memory** | 64 KB LMB BRAM |
| **Shared Memory** | 32 KB AXI BRAM |
| **Data Interface** | AXI4-Stream (8-bit CNN, 32-bit DMA) |
| **Control Interface** | AXI4-Lite |
| **Input Size** | 16×16×3 = 768 bytes (test) |
| **Kernel Size** | 3×3 |
| **Activation** | ReLU |

---

## 🛠️ Development Notes

- The CNN convolution IP is generated from HLS C/C++ source (located in the companion `AI_ACCELERATOR_CNN/ip_repo/` repository)
- The `axis_conv3x3_wrapper.v` bridges the HLS-generated core to AXI4-Stream interfaces
- AXI-Stream Data Width Converters adapt between 32-bit DMA bus and 8-bit CNN data path
- All Vivado-generated files (`.cache/`, `.gen/`, `.runs/`, etc.) are excluded from version control and regenerated automatically when the project is opened

---

## 📄 License

This project is open source and available under the [MIT License](LICENSE).

---

## 👤 Author

**Anuj Gite**
- GitHub: [@anujgite10-10](https://github.com/anujgite10-10)

---

<p align="center">
  <i>Built with ❤️ using Xilinx Vivado & Vitis on Artix-7 FPGA</i>
</p>
