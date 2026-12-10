## mri_soc_pins.xdc - Basys 3 pins for the MRI CNN SoC (xc7a35tcpg236-1).
##
## Digilent Basys 3: 100 MHz oscillator on W5, centre push button (BTNC)
## on U18, USB-UART bridge RsRx on B18 and RsTx on A18.

## 100 MHz system clock
set_property -dict { PACKAGE_PIN W5  IOSTANDARD LVCMOS33 } [get_ports sys_clk]
create_clock -name sys_clk -period 10.000 [get_ports sys_clk]

## Active-high reset (push button)
set_property -dict { PACKAGE_PIN U18 IOSTANDARD LVCMOS33 } [get_ports sys_rst]

## USB-UART bridge (115200 8N1)
set_property -dict { PACKAGE_PIN B18 IOSTANDARD LVCMOS33 } [get_ports uart_rxd]
set_property -dict { PACKAGE_PIN A18 IOSTANDARD LVCMOS33 } [get_ports uart_txd]

## Configuration
set_property CONFIG_VOLTAGE 3.3 [current_design]
set_property CFGBVS VCCO      [current_design]
