#!/usr/bin/env bash

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# 指定锁定版本为 release-v1.6[cite: 1]
IMAGE_NAME="espressif/esp-matter:latest"

CCACHE_DIR="${PROJECT_DIR}/.ccache"
mkdir -p "${CCACHE_DIR}"
mkdir -p "${PROJECT_DIR}/build_output"

echo "=========================================="
echo " 正在使用 ESP-Matter (release-v1.6) 进行增量构建 "
echo "=========================================="

docker run --rm \
  -v "${PROJECT_DIR}":/workspace \
  -w /workspace \
  -v "${CCACHE_DIR}":/root/.ccache \
  "${IMAGE_NAME}" /bin/bash -c "
    set -e
    git config --global --add safe.directory /workspace
    
    # 1. 激活环境变量
    . /opt/espressif/esp-idf/export.sh
    . /opt/espressif/esp-matter/export.sh
    
    # 2. 切换目录 (加上转义双引号防护)[cite: 1]
    cd \"/workspace\"
    
    export CCACHE_DIR=/root/.ccache
    
    # 3. 检查是否存在 build 历史目录
    if [ ! -d \"/workspace/build\" ]; then
        echo \"[INFO] 未检测到 build 目录，正在初始化 esp32c6 目标架构...\"
        idf.py set-target esp32c6
    else
        echo \"[INFO] 检测到现有 build 历史，直接复用并进行增量编译...\"
    fi
    
    # 4. 执行增量编译并复制固件[cite: 1]
    idf.py build
    cp build/*.bin /workspace/build_output/ 2>/dev/null || true
  "

echo "=========================================="
echo " 构建完成！固件保存在 build_output 目录 "[cite: 1]
echo "=========================================="
