#
# CMakeLists.txt - LVGL port for Linux
#
# Build:
#   cmake -B build
#   cmake --build build -j
# Binary: build/demo (or: cmake -B build && make -C build)
#
cmake_minimum_required(VERSION 3.12.4)

project(lv_port_linux C)

# Match the Makefile build (uses -O3): default to Release unless the user picked one
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_subdirectory(lvgl)
# lv_conf.h lives at the project root. lvgl's env_support/cmake/custom.cmake only
# adds its own dir (and optionally LV_CONF_DIR), so put the root on its include
# path explicitly - matches how the Makefile passes -I$(LVGL_DIR)/.
target_include_directories(lvgl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_subdirectory(lv_drivers)
# lv_drivers sources include "lv_drv_conf.h" (and it in turn includes "lv_conf.h"),
# both of which live at the project root - same include layout as the Makefile
target_include_directories(lv_drivers PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Same warning set as the Makefile (trimmed to the meaningful ones)
add_compile_options(
  -Wall -Wextra -Wshadow -Wundef -Wpointer-arith -Wno-unused-parameter
  -Wno-missing-field-initializers -Wtype-limits -Wdouble-promotion
  -fno-strict-aliasing -Wno-sign-compare -Wno-unused-function)

# main.c / mouse_cursor_icon.c use `#include "lvgl/lvgl.h"` relative to the root
# User code (my_project/): ui sources + bmp image data, globbed so new files are picked up
file(GLOB_RECURSE MY_SOURCES my_project/mysrc/*.c my_project/mydata/*.c my_project/myinclude/*.c)
add_executable(demo main.c mouse_cursor_icon.c ${MY_SOURCES})
target_include_directories(demo PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/my_project/myinclude
  ${CMAKE_CURRENT_SOURCE_DIR}/my_project/mysrc
  ${CMAKE_CURRENT_SOURCE_DIR}/my_project/mysrc/ui)
target_link_libraries(demo PRIVATE lvgl::lvgl lvgl::demos lvgl::drivers m pthread)
set_target_properties(demo PROPERTIES OUTPUT_NAME demo)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
