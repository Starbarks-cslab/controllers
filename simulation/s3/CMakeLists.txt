cmake_minimum_required(VERSION 3.22)

set(controller "${CMAKE_CURRENT_LIST_DIR}/../../main-controller")
set(EXTRA_COMPONENT_DIRS "${controller}/main" "${CMAKE_CURRENT_LIST_DIR}/../../common")
set(COMPONENTS main lcd_mirror)
set(SDKCONFIG_DEFAULTS "${controller}/sdkconfig.defaults" "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(s3-display)
