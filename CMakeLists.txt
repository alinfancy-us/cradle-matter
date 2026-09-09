cmake_minimum_required(VERSION 3.16)

# 1. 补全 src、esp-matter 组件库以及 chip (connectedhomeip) 路径
set(EXTRA_COMPONENT_DIRS 
    "src"
    "$ENV{ESP_MATTER_PATH}/components"
    "$ENV{ESP_MATTER_PATH}/connectedhomeip/config/esp32/components"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(cradle-matter)
