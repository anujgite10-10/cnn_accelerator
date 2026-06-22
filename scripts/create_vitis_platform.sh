#!/bin/bash
# Vitis Platform and Application Creation Script

# Set paths
export WORKSPACE=C:/Users/Anuj/cnn_accelerator/vitis_workspace
export XSA_FILE=C:/Users/Anuj/cnn_accelerator/hardware_export/cnn_soc_wrapper.xsa

cd $WORKSPACE

# Create platform
echo "Creating platform..."
xsct << EOF
platform create -name cnn_soc_platform -hw $XSA_FILE
platform generate
exit
EOF

echo "Platform created at: $WORKSPACE/cnn_soc_platform"
echo "Next: Create application manually in Vitis GUI using this platform"
