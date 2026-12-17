cmake_minimum_required(VERSION 3.22)

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common")

option(MACHINE_ANALYSIS "Enable SystemView scheduling analysis" OFF)
option(MACHINE_ANALYSIS_SERIAL "Stream analysis over native USB serial" OFF)
if(MACHINE_ANALYSIS_SERIAL)
    set(MACHINE_ANALYSIS ON)
endif()
if(MACHINE_ANALYSIS)
    list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/analysis")
    set(COMPONENTS main analysis)
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Build only main and the components it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(main-controller)
