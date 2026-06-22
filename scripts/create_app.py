#!/usr/bin/env python3
# Vitis Python script to create platform and application

from vitis import *

# Set workspace
client = Client()
client.set_workspace('C:/Users/Anuj/cnn_accelerator/vitis_workspace')

# Create platform
platform = client.create_platform_component(
    name='cnn_soc_platform',
    hw='C:/Users/Anuj/cnn_accelerator/hardware_export/cnn_soc_wrapper.xsa',
    os='standalone',
    cpu='microblaze_0'
)

# Build platform
platform.build()

# Create application
app = client.create_app_component(
    name='cnn_soc_app',
    platform='cnn_soc_platform',
    domain='standalone_microblaze_0',
    template='empty_application'
)

print("Platform and application created successfully!")
print("Application location: C:/Users/Anuj/cnn_accelerator/vitis_workspace/cnn_soc_app")
