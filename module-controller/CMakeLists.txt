cmake_minimum_required(VERSION 3.22)

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common")

if(MODULE_HIL)
    if(COMM_TEST OR CMAKE_BINARY_DIR STREQUAL "${CMAKE_CURRENT_LIST_DIR}/build")
        message(FATAL_ERROR "Use -B build-hil -D MODULE_HIL=1 separately from communication tests")
    endif()
    set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
    set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults" "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.hil")
endif()

# Communication test build (make comm-test): adds the local settings in
# ../comm-test.sdkconfig and keeps its configuration inside its own build
# folder, regenerated on every configure so edited settings always apply.
if(COMM_TEST)
    list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components")
    # Include the optional component in ESP-IDF's minimal build before Kconfig.
    list(APPEND TEST_COMPONENTS comm_test)
    set(COMM_TEST_SETTINGS "${CMAKE_CURRENT_LIST_DIR}/../comm-test.sdkconfig")
    if(NOT EXISTS "${COMM_TEST_SETTINGS}")
        message(FATAL_ERROR "Copy comm-test.sdkconfig.example to comm-test.sdkconfig and fill it in.")
    endif()
    set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults" "${COMM_TEST_SETTINGS}")
    set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
    file(REMOVE "${SDKCONFIG}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${COMM_TEST_SETTINGS}")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Build only main and the components it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(module-controller)
