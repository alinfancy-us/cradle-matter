cmake_minimum_required(VERSION 3.16)

# 1. 检查并设置 ESP_MATTER_PATH 环境变量
if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "Please set ESP_MATTER_PATH environment variable")
endif()
set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})

# 2. 指定框架默认的 ZAP 描述符路径，解决 /zzz_generated 缺失报错
set(ZAP_GENERATED_PATH "${ESP_MATTER_PATH}/components/esp_matter/zap_common")

# 3. 追加应用源码目录与设备抽象层路径（必须在 project.cmake 之前设置）
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/src"
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/device_hal/device"
)

# 4. 引入 ESP-IDF 主构建入口
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# 5. 引入 ESP-Matter 官方专属配置（它会自动向 CMake 注册 chip 组件）
include(${ESP_MATTER_PATH}/cmake/esp_matter.cmake)

project(cradle-matter)
