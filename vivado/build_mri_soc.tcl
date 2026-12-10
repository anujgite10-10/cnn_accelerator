# build_mri_soc.tcl - Builds the MRI CNN SoC block design for Artix-7.
#
#   cd <repo root>
#   vitis-run --mode hls --tcl hls/run_hls.tcl          # 1. export HLS IP
#   vivado -mode batch -source vivado/build_mri_soc.tcl  # 2. this script
#
# Result: build/vivado/mri_cnn_soc.xpr and build/mri_soc.xsa (with bitstream)
#
# Block design
#   clk_wiz (100 MHz) -> MicroBlaze (128 KB LMB, HW multiplier, barrel
#   shifter) -> AXI interconnect -> { AXI DMA ctrl, conv3x3_relu ctrl,
#   AXI timer, AXI UART Lite, AXI BRAM ctrl }
#   AXI DMA M_AXI_MM2S / M_AXI_S2MM -> same AXI BRAM ctrl (32 KB, shared)
#   AXI DMA M_AXIS_MM2S -> conv3x3_relu s_in;  s_out -> AXI DMA S_AXIS_S2MM
set root   [file normalize [file join [file dirname [info script]] ..]]
set part   xc7a50tcpg236-1
set ip_dir [file join $root build hls ip_repo]
set clk    /clk_wiz_0/clk_out1

create_project mri_cnn_soc [file join $root build vivado] -part $part -force
set_property ip_repo_paths $ip_dir [current_project]
update_ip_catalog

create_bd_design mri_soc

# ---- clock and reset -----------------------------------------------------
create_bd_cell -type ip -vlnv xilinx.com:ip:clk_wiz clk_wiz_0
set_property -dict [list \
    CONFIG.PRIM_IN_FREQ {100.000} \
    CONFIG.CLKOUT1_REQUESTED_OUT_FREQ {100.000} \
    CONFIG.USE_RESET {true} CONFIG.RESET_TYPE {ACTIVE_HIGH} \
    CONFIG.USE_LOCKED {true}] [get_bd_cells clk_wiz_0]
create_bd_port -dir I -type clk -freq_hz 100000000 sys_clk
create_bd_port -dir I -type rst sys_rst
set_property CONFIG.POLARITY ACTIVE_HIGH [get_bd_ports sys_rst]
connect_bd_net [get_bd_ports sys_clk] [get_bd_pins clk_wiz_0/clk_in1]
connect_bd_net [get_bd_ports sys_rst] [get_bd_pins clk_wiz_0/reset]

# ---- MicroBlaze ----------------------------------------------------------
create_bd_cell -type ip -vlnv xilinx.com:ip:microblaze microblaze_0
apply_bd_automation -rule xilinx.com:bd_rule:microblaze -config [list \
    axi_intc {1} axi_periph {Enabled} cache {None} \
    clk "$clk (100 MHz)" cores {1} debug_module {Debug Only} \
    ecc {None} local_mem {128KB} preset {None}] [get_bd_cells microblaze_0]
# Fair CPU baseline: hardware multiplier and barrel shifter enabled.
set_property -dict [list CONFIG.C_USE_HW_MUL {1} CONFIG.C_USE_BARREL {1}] \
    [get_bd_cells microblaze_0]

set rst [get_bd_cells -filter {VLNV =~ "*proc_sys_reset*"}]
connect_bd_net [get_bd_ports sys_rst] [get_bd_pins $rst/ext_reset_in]
connect_bd_net [get_bd_pins clk_wiz_0/locked] [get_bd_pins $rst/dcm_locked]

# ---- peripherals ---------------------------------------------------------
create_bd_cell -type ip -vlnv xilinx.com:ip:axi_dma axi_dma_0
set_property -dict [list \
    CONFIG.c_include_sg {0} \
    CONFIG.c_sg_length_width {16} \
    CONFIG.c_m_axi_mm2s_data_width {32} CONFIG.c_m_axis_mm2s_tdata_width {32} \
    CONFIG.c_m_axi_s2mm_data_width {32} CONFIG.c_s_axis_s2mm_tdata_width {32} \
    CONFIG.c_mm2s_burst_size {16} CONFIG.c_s2mm_burst_size {16}] \
    [get_bd_cells axi_dma_0]

create_bd_cell -type ip -vlnv xilinx.com:hls:conv3x3_relu:1.0 conv3x3_relu_0
create_bd_cell -type ip -vlnv xilinx.com:ip:axi_timer    axi_timer_0
create_bd_cell -type ip -vlnv xilinx.com:ip:axi_uartlite axi_uartlite_0
set_property CONFIG.C_BAUDRATE {115200} [get_bd_cells axi_uartlite_0]

create_bd_cell -type ip -vlnv xilinx.com:ip:axi_bram_ctrl axi_bram_ctrl_0
set_property -dict [list CONFIG.SINGLE_PORT_BRAM {1} CONFIG.DATA_WIDTH {32}] \
    [get_bd_cells axi_bram_ctrl_0]

# ---- AXI4-Lite control + shared BRAM on the MicroBlaze data bus ----------
foreach s {axi_dma_0/S_AXI_LITE conv3x3_relu_0/s_axi_control \
           axi_timer_0/S_AXI axi_uartlite_0/S_AXI axi_bram_ctrl_0/S_AXI} {
    apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config [list \
        Clk_master {Auto} Clk_slave {Auto} Clk_xbar {Auto} \
        Master {/microblaze_0 (Periph)} Slave "/$s" \
        ddr_seg {Auto} intc_ip {Auto} master_apm {0}] [get_bd_intf_pins $s]
}

# ---- DMA masters to the same BRAM controller (zero-copy sharing) ---------
foreach m {axi_dma_0/M_AXI_MM2S axi_dma_0/M_AXI_S2MM} {
    apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config [list \
        Clk_master {Auto} Clk_slave {Auto} Clk_xbar {Auto} \
        Master "/$m" Slave {/axi_bram_ctrl_0/S_AXI} \
        ddr_seg {Auto} intc_ip {Auto} master_apm {0}] [get_bd_intf_pins $m]
}
apply_bd_automation -rule xilinx.com:bd_rule:bram_cntlr \
    -config {BRAM "Auto"} [get_bd_intf_pins axi_bram_ctrl_0/BRAM_PORTA]

# ---- AXI4-Stream datapath ------------------------------------------------
connect_bd_intf_net [get_bd_intf_pins axi_dma_0/M_AXIS_MM2S] \
                    [get_bd_intf_pins conv3x3_relu_0/s_in]
connect_bd_intf_net [get_bd_intf_pins conv3x3_relu_0/s_out] \
                    [get_bd_intf_pins axi_dma_0/S_AXIS_S2MM]

# Any clock / reset input still open goes to the system clock / reset.
foreach p [get_bd_pins -quiet -of_objects [get_bd_cells] \
              -filter {TYPE == clk && DIR == I}] {
    if {[llength [get_bd_nets -quiet -of_objects $p]] == 0 && \
        [get_property PARENT_NAME $p] ne "clk_wiz_0"} {
        connect_bd_net [get_bd_pins $clk] $p
    }
}
foreach p [get_bd_pins -quiet -of_objects [get_bd_cells] \
              -filter {TYPE == rst && DIR == I && CONFIG.POLARITY == ACTIVE_LOW}] {
    if {[llength [get_bd_nets -quiet -of_objects $p]] == 0} {
        connect_bd_net [get_bd_pins $rst/peripheral_aresetn] $p
    }
}

# ---- interrupts ----------------------------------------------------------
set concat [get_bd_cells -filter {VLNV =~ "*xlconcat*"}]
set_property CONFIG.NUM_PORTS {5} $concat
foreach {i src} {0 axi_dma_0/mm2s_introut 1 axi_dma_0/s2mm_introut \
                 2 conv3x3_relu_0/interrupt 3 axi_timer_0/interrupt \
                 4 axi_uartlite_0/interrupt} {
    set pin [get_bd_pins $concat/In$i]
    foreach n [get_bd_nets -quiet -of_objects $pin] { delete_bd_objs $n }
    connect_bd_net [get_bd_pins $src] $pin
}

# ---- UART to board pins ----------------------------------------------------
make_bd_intf_pins_external -name uart [get_bd_intf_pins axi_uartlite_0/UART]

# ---- address map (must match firmware/src/platform_cfg.h) -----------------
assign_bd_address
proc place {pattern offset range} {
    foreach seg [get_bd_addr_segs -quiet $pattern] {
        set_property offset $offset $seg
        set_property range  $range  $seg
    }
}
place {*/SEG_axi_bram_ctrl_0_Mem0}       0xC0000000 32K
place {*/SEG_axi_dma_0_Reg}               0x41E00000 64K
place {*/SEG_conv3x3_relu_0_Reg}          0x44A00000 64K
place {*/SEG_axi_timer_0_Reg}             0x41C00000 64K
place {*/SEG_axi_uartlite_0_Reg}          0x40600000 64K

validate_bd_design
save_bd_design

# ---- synthesis, implementation, export ------------------------------------
set bd_file [get_files mri_soc.bd]
generate_target all $bd_file
make_wrapper -files $bd_file -top
add_files -norecurse [file join [file dirname [get_property FILE_NAME $bd_file]] \
                      hdl mri_soc_wrapper.v]
set_property top mri_soc_wrapper [current_fileset]
add_files -fileset constrs_1 [file join $root constraints mri_soc_pins.xdc]

launch_runs synth_1 -jobs 4
wait_on_run synth_1
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
open_run impl_1
report_utilization    -file [file join $root build reports utilization.rpt]
report_timing_summary -file [file join $root build reports timing.rpt]
write_hw_platform -fixed -include_bit -force [file join $root build mri_soc.xsa]
puts "Exported [file join $root build mri_soc.xsa]"
