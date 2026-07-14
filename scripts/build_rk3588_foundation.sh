#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${PROJECT_DIR}/build-rk3588"

cmake -S "${PROJECT_DIR}" -B "${BUILD_DIR}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DTARGET_PLATFORM=RK3588 \
  -DINFERENCE_BACKEND=ONNX \
  -DBEARING_VIBRATION_PROJECT=ON \
  -DFIRE_DETECTION_PROJECT=OFF \
  -DENABLE_RPI_IO=OFF \
  -DENABLE_OLED=OFF \
  -DENABLE_AD4134=OFF

cmake --build "${BUILD_DIR}" --parallel "$(nproc)"

echo
echo "RK3588 foundation build completed:"
echo "  ${BUILD_DIR}/multi_project_system"
echo
echo "Run from the project directory with:"
echo "  ./build-rk3588/multi_project_system --simulate <bearing.csv>"
