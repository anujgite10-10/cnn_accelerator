# 2026-01-04T01:21:31.121254600
import vitis

client = vitis.create_client()
client.set_workspace(path="vitis_workspace")

platform = client.create_platform_component(name = "cnn_platform",hw_design = "$COMPONENT_LOCATION/../../hardware_export/cnn_soc_wrapper.xsa",os = "standalone",cpu = "microblaze_0",domain_name = "standalone_microblaze_0",compiler = "gcc")

platform = client.get_component(name="cnn_platform")
status = platform.build()

comp = client.create_app_component(name="cnn_app_component",platform = "$COMPONENT_LOCATION/../cnn_platform/export/cnn_platform/cnn_platform.xpfm",domain = "standalone_microblaze_0")

status = platform.build()

comp = client.get_component(name="cnn_app_component")
comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

vitis.dispose()

