
cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(ridecast_stm32_host C)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../common
)


# Expose LVGL internal TJpgDec decoder headers
target_include_directories(app PRIVATE
    ${ZEPHYR_LVGL_MODULE_DIR}
)

target_sources(app PRIVATE
    src/main.c
    src/host_uart.c
    src/host_nav.c
    src/host_map.c
    src/dashboard.c
)

target_sources_ifdef(CONFIG_RIDECAST_SIMULATION app PRIVATE src/simulation.c)

target_sources_ifdef(CONFIG_RIDECAST_FAVORITES_NVS app PRIVATE src/favorites_storage.c)
