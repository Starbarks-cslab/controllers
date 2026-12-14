set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components")
set(COMM_TEST_SETTINGS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.local")
if(NOT EXISTS "${COMM_TEST_SETTINGS}")
    message(FATAL_ERROR "Copy tests/communication/sdkconfig.local.example to sdkconfig.local and fill it in.")
endif()

set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_SOURCE_DIR}/sdkconfig.defaults" "${COMM_TEST_SETTINGS}")
set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
file(REMOVE "${SDKCONFIG}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${COMM_TEST_SETTINGS}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
