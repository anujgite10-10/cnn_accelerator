# 2026-02-19T01:13:03.839602
import vitis

client = vitis.create_client()
client.set_workspace(path="vitis_workspace")

status = client.add_platform_repos(platform=["/c:/Users/Anuj/A_V_N/agentic/sensor_fusion_test/export/sensor_fusion_test"])

comp = client.create_app_component(name="fusion_app",platform = "$COMPONENT_LOCATION/../../../A_V_N/agentic/sensor_fusion_test/export/sensor_fusion_test/sensor_fusion_test.xpfm",domain = "standalone_ps7_cortexa9_0")

vitis.dispose()

