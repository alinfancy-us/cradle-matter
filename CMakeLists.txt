cmake_minimum_required(VERSION 3.16)

# 1. 检查 ESP_MATTER_PATH 环境变量
if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "Please set ESP_MATTER_PATH environment variable")
endif()
set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})

# 2. 告诉 ESP-Matter 使用框架自带的默认 zap-generated 路径
set(ZAP_GENERATED_PATH "${ESP_MATTER_PATH}/components/esp_matter/zap_common")

# 3. 指定源码组件目录 src
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/src")

# 4. 引入 ESP-Matter 官方示例项目入口
include(${ESP_MATTER_PATH}/cmake/sample_project.cmake)

project(cradle-matter)
