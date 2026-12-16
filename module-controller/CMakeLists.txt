cmake_minimum_required(VERSION 3.22)

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common")

if(MODULE_HIL)
    if(CMAKE_BINARY_DIR STREQUAL "${CMAKE_CURRENT_LIST_DIR}/build")
        message(FATAL_ERROR "Use -B build-hil -D MODULE_HIL=1 for USB HIL")
    endif()
    set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
    set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults" "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.hil")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Build only main and the components it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(module-controller)
