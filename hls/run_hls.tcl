# run_hls.tcl - Vitis HLS flow for conv3x3_relu.
#
#   cd <repo root>
#   vitis-run --mode hls --tcl hls/run_hls.tcl        (Vitis 2024.1+)
#   # or, on older installs:  vitis_hls -f hls/run_hls.tcl
#
# Runs C simulation (same testbench as scripts/run_csim.sh), C synthesis
# for the Artix-7 part at 100 MHz, C/RTL co-simulation, and exports the IP
# to build/hls/ip_repo for vivado/build_mri_soc.tcl.
set root [file normalize [file join [file dirname [info script]] ..]]
set part xc7a50tcpg236-1

open_project -reset [file join $root build hls conv3x3_relu_prj]
set_top conv3x3_relu
add_files [file join $root hls conv3x3_relu.cpp]
add_files -tb [file join $root hls tb_conv3x3_relu.cpp] \
    -cflags "-DDATA_DIR=\"[file join $root data]\""
add_files -tb [file join $root common conv_ref.c]

open_solution -reset sol1 -flow_target vivado
set_part $part
create_clock -period 10 -name default

csim_design
csynth_design
cosim_design -trace_level none
export_design -format ip_catalog -rtl verilog \
    -vendor xilinx.com -library hls -version 1.0 \
    -ipname conv3x3_relu \
    -output [file join $root build hls ip_repo conv3x3_relu.zip]

# Unpack so Vivado can use the folder as an IP repository.
set ipdir [file join $root build hls ip_repo conv3x3_relu]
file mkdir $ipdir
exec unzip -o [file join $root build hls ip_repo conv3x3_relu.zip] -d $ipdir
exit
