cmake_minimum_required(VERSION 3.16)

# 1. 显式添加 src 目录以及 ESP-Matter 框架的 components 路径
set(EXTRA_COMPONENT_DIRS 
    "src"
    "$ENV{ESP_MATTER_PATH}/components"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(cradle-matter)
