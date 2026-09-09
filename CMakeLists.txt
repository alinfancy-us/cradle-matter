cmake_minimum_required(VERSION 3.16)

# 1. 确保将 ESP_MATTER_PATH 设置为 CMake 变量，防止内部 include 丢失绝对路径
if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "Please set ESP_MATTER_PATH environment variable")
endif()
set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})

# 2. 追加源码目录与 ESP-Matter 组件路径
list(APPEND EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/src"
    "${ESP_MATTER_PATH}/components"
)

# 3. 引入 ESP-IDF 官方构建主入口（必须放在 set(EXTRA_COMPONENT_DIRS) 之后）
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# 4. 引入 ESP-Matter 专属的扩展脚本
include(${ESP_MATTER_PATH}/cmake/esp_matter.cmake)

project(cradle-matter)
