setws C:/Users/Anuj/cnn_accelerator/vitis_workspace
platform create -name cnn_soc_platform -hw C:/Users/Anuj/cnn_accelerator/hardware_export/cnn_soc_wrapper.xsa
platform generate
puts "Platform created successfully at: C:/Users/Anuj/cnn_accelerator/vitis_workspace/cnn_soc_platform"
exit
