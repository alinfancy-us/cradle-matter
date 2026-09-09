cmake_minimum_required(VERSION 3.16)

# 将 src 目录作为主组件目录引入
set(EXTRA_COMPONENT_DIRS "src")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(cradle-matter)
