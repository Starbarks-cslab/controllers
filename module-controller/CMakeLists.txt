cmake_minimum_required(VERSION 3.22)

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Build only main and the components it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(module-controller)
