target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_LIST_DIR}/../common
)

target_sources(app PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_app.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_ble.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_uart.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_command.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_wifi.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_dhcp.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_tcp.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_udp.c
    ${CMAKE_CURRENT_LIST_DIR}/src/rc_esp_map.c
)

# The shared protocol/LOC1 helpers may be implemented as .c files in common/.
# Add them when present; remove duplicate entries from the board app CMakeLists.
foreach(common_source
        ${CMAKE_CURRENT_LIST_DIR}/../common/rc_protocol.c
        ${CMAKE_CURRENT_LIST_DIR}/../common/rc_demo_location.c)
    if(EXISTS ${common_source})
        target_sources(app PRIVATE ${common_source})
    endif()
endforeach()
