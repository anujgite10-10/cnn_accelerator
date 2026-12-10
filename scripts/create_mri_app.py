"""
create_mri_app.py - Vitis Unified (2024.1+) Python script that creates the
platform + bare-metal application for the MRI CNN SoC.

    cd <repo root>
    vitis -s scripts/create_mri_app.py

Needs build/mri_soc.xsa from vivado/build_mri_soc.tcl.
"""
import os
import vitis

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WS = os.path.join(ROOT, "build", "vitis_ws")
XSA = os.path.join(ROOT, "build", "mri_soc.xsa")
SRC = [os.path.join(ROOT, "firmware", "src"), os.path.join(ROOT, "common")]

client = vitis.create_client()
client.set_workspace(path=WS)

platform = client.create_platform_component(
    name="mri_platform", hw_design=XSA, os="standalone",
    cpu="microblaze_0", domain_name="standalone_microblaze_0")
platform.build()

xpfm = os.path.join(WS, "mri_platform", "export", "mri_platform", "mri_platform.xpfm")
app = client.create_app_component(
    name="mri_app", platform=xpfm, domain="standalone_microblaze_0")
for d in SRC:
    files = [f for f in os.listdir(d) if f.endswith((".c", ".h"))]
    app.import_files(from_loc=d, files=files, dest_dir_in_cmp="src")
app.build()
print("Built", os.path.join(WS, "mri_app", "build", "mri_app.elf"))
vitis.dispose()
