cmake_minimum_required(VERSION 3.16)

# 1. 拼接 ESP-Matter 官方组件库路径（必须放在 include project.cmake 之前）
list(APPEND EXTRA_COMPONENT_DIRS
    "src"
    "$ENV{ESP_MATTER_PATH}/components"
    "$ENV{ESP_MATTER_PATH}/device_hal/device"
)

# 2. 引入 ESP-IDF 官方构建系统
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# 3. 引入 ESP-Matter 专属 CMake 扩展（必须放在 project 命令之后或之前）
include($ENV{ESP_MATTER_PATH}/cmake/esp_matter.cmake)

project(cradle-matter)
