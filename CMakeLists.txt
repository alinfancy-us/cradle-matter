cmake_minimum_required(VERSION 3.16)

# 1. 检查并设置 ESP_MATTER_PATH 路径
if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "Please set ESP_MATTER_PATH environment variable")
endif()
set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})

# 2. 必须在 include project.cmake 之前，把 esp_matter 以及 chip 的路径补全
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/src"
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip/config/esp32/components"
)

# 3. 引入 ESP-IDF 核心构建框架
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# 4. 引入 ESP-Matter 的构建扩展
include(${ESP_MATTER_PATH}/cmake/esp_matter.cmake)

project(cradle-matter)
