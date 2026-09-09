cmake_minimum_required(VERSION 3.16)

# 1. 包含 ESP-Matter 提供的专属 CMake 函数（会自动导入 esp_matter 和 chip 组件）
include($ENV{ESP_MATTER_PATH}/cmake/esp_matter.cmake)

# 2. 引入你的源码目录 src
set(EXTRA_COMPONENT_DIRS "src")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(cradle-matter)
