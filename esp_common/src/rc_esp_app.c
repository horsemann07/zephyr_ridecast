/*
 * RideCast shared ESP application entry point.
 * Used by ESP32, ESP32-S3 and ESP32-S2 board applications when supported
 * by the selected Zephyr Wi-Fi driver and board configuration.
 * SPDX-License-Identifier: MIT
 */
#include <zephyr/kernel.h>
#include "rc_esp_app.h"

#include "rc_esp_uart.h"
#include "rc_esp_ble.h"
#include "rc_esp_wifi.h"
#include "rc_esp_dhcp.h"
#include "rc_esp_udp.h"
#include "rc_esp_tcp.h"
#include "rc_esp_map.h"

#define RC_ESP_MAIN_LOOP_DELAY_MS 10

int rc_esp_app_run(void)
{
    printk("\nRideCast ESP common firmware starting\n");

    /* UART is optional: keep Wi-Fi/TCP GPS operating if H7 is absent. */
    if (rc_esp_uart_init() != 0) {
        printk("[BOOT] Continuing in standalone mode without H7 UART\n");
    }

    int wifi_rc = rc_esp_wifi_init();
    if (wifi_rc != 0) {
        printk("[BOOT] Wi-Fi initialization/AP request returned: %d\n", wifi_rc);
    }

    /* Keep DHCP configured even if AP enable must be retried from the H7. */
    if (rc_esp_wifi_iface() != NULL) {
        int dhcp_rc = rc_esp_dhcp_init(rc_esp_wifi_iface());
        if (dhcp_rc != 0) {
            printk("[BOOT] DHCP configuration failed: %d\n", dhcp_rc);
        }
    }

    /* Windows mirror is optional and must never stop the GPS TCP server. */
    if (rc_esp_udp_init() != 0) {
        printk("[BOOT] Windows UDP mirror disabled\n");
    }

    /* TCP listener retries setup failures from its service function. */
    if (rc_esp_tcp_init() != 0) {
        printk("[BOOT] TCP listener will retry initialization\n");
    }

    rc_esp_map_start();
    (void)rc_esp_ble_init();

    printk("[BOOT] Main services running\n");

    while (true) {
        rc_esp_uart_service();
        rc_esp_dhcp_service();
        rc_esp_tcp_service();

        k_msleep(RC_ESP_MAIN_LOOP_DELAY_MS);
    }

    return 0;
}
