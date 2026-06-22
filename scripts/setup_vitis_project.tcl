# Vitis Project Setup Script
# Run this in Vitis TCL console or via: vitis -mode tcl -source setup_vitis_project.tcl

# Set workspace and paths
set workspace "C:/Users/Anuj/cnn_accelerator/vitis_workspace"
set xsa_file "C:/Users/Anuj/cnn_accelerator/hardware_export/cnn_soc_wrapper.xsa"
set platform_name "cnn_soc_platform"
set app_name "cnn_soc_app"

puts "=========================================="
puts "Vitis Project Setup Script"
puts "=========================================="
puts "Workspace: $workspace"
puts "XSA File: $xsa_file"
puts "Platform: $platform_name"
puts "Application: $app_name"
puts "=========================================="

# Create workspace (if using command-line Vitis)
catch {file mkdir $workspace}

# Change to workspace
cd $workspace

puts "\n[1] Creating platform project '$platform_name'..."
catch {exec vitis -mode batch -workspace $workspace -name $platform_name -type platform -xsa $xsa_file 2>@1} output
puts $output

puts "\n[2] Building platform project..."
catch {exec vitis -mode batch -workspace $workspace -build -name $platform_name 2>@1} output
puts $output

puts "\n[3] Creating application project '$app_name'..."
catch {exec vitis -mode batch -workspace $workspace -name $app_name -type application -platform $platform_name -processor microblaze_0 -language c -template "Hello World" 2>@1} output
puts $output

puts "\n[4] Building application project..."
catch {exec vitis -mode batch -workspace $workspace -build -name $app_name 2>@1} output
puts $output

puts "\n=========================================="
puts "Vitis Setup Complete!"
puts "=========================================="
puts "Platform: $workspace/$platform_name"
puts "Application: $workspace/$app_name"
puts "=========================================="
