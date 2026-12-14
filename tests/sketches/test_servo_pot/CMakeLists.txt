cmake_minimum_required(VERSION 3.22)

# Regenerated on every configure, so edited settings always apply.
file(REMOVE "${CMAKE_CURRENT_LIST_DIR}/sdkconfig")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(test-servo-pot)
