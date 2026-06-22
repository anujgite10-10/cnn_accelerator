# Complete platform creation script
setws C:/Users/Anuj/cnn_accelerator/vitis_workspace
platform create -name cnn_soc_platform -hw C:/Users/Anuj/cnn_accelerator/hardware_export/cnn_soc_wrapper.xsa
domain create -name standalone_mb -os standalone -proc microblaze_0
platform generate
puts "Platform created successfully at: C:/Users/Anuj/cnn_accelerator/vitis_workspace/cnn_soc_platform"
