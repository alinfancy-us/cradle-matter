#!/usr/bin/env bash

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# Locked official release-v1.6 image
IMAGE_NAME="espressif/esp-matter:release-v1.6"

CCACHE_DIR="${PROJECT_DIR}/.ccache"
mkdir -p "${CCACHE_DIR}"
mkdir -p "${PROJECT_DIR}/build_output"

echo "=========================================="
echo " Building with ESP-Matter (release-v1.6)  "
echo "=========================================="

docker run --rm \
  -v "${PROJECT_DIR}":/workspace \
  -w /workspace \
  -v "${CCACHE_DIR}":/root/.ccache \
  "${IMAGE_NAME}" /bin/bash -c "
    set -e
    git config --global --add safe.directory /workspace
    
    # 1. Activate environment
    . /opt/espressif/esp-idf/export.sh
    . /opt/espressif/esp-matter/export.sh
    
    cd \"/workspace\"
    export CCACHE_DIR=/root/.ccache
    
    # 2. Check if build directory exists
    if [ ! -d \"/workspace/build\" ]; then
        echo \"[INFO] No existing build directory, initializing esp32c6 target...\"
        idf.py set-target esp32c6
    else
        echo \"[INFO] Existing build directory found, running incremental build...\"
    fi
    
    # 3. Build firmware
    idf.py build
    cp build/*.bin /workspace/build_output/ 2>/dev/null || true
    cp build/bootloader/bootloader.bin /workspace/build_output/ 2>/dev/null || true
    cp build/partition_table/partition-table.bin /workspace/build_output/ 2>/dev/null || true
  "

echo "=========================================="
echo " Build finished! Binaries in build_output "
echo "=========================================="
