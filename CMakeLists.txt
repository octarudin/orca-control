cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/common"
    "${CMAKE_CURRENT_LIST_DIR}/protocols")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32_ir_transmitter_example)
