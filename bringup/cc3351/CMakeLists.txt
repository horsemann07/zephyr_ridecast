# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20.0)
# Inject only this repository's out-of-tree module, without editing the west manifest.
list(APPEND EXTRA_ZEPHYR_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/../../cc335x_port)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cc3351_module_smoke)
target_sources(app PRIVATE src/main.c)
