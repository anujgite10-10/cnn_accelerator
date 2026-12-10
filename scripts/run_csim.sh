#!/usr/bin/env bash
# Builds and runs the HLS C simulation with plain g++ (no Vitis needed).
# 1) generates the MRI test slice + NumPy golden outputs
# 2) compiles hls/conv3x3_relu.cpp + testbench against hls/sim_shim
# 3) runs the testbench and renders docs/images/mri_pipeline.png
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build/csim"
mkdir -p "$BUILD"

python3 "$ROOT/python/mri_phantom.py" "$@"

gcc -std=c99 -O2 -Wall -Wextra -c "$ROOT/common/conv_ref.c" -o "$BUILD/conv_ref.o"
g++ -std=c++14 -O2 -Wall -Wextra -Wno-unknown-pragmas -Wno-unused-label \
    -I"$ROOT/hls/sim_shim" -I"$ROOT/hls" \
    -DDATA_DIR="\"$ROOT/data\"" \
    "$ROOT/hls/conv3x3_relu.cpp" "$ROOT/hls/tb_conv3x3_relu.cpp" \
    "$BUILD/conv_ref.o" -o "$BUILD/tb_conv3x3_relu"

"$BUILD/tb_conv3x3_relu"

python3 "$ROOT/python/render_results.py" || true
