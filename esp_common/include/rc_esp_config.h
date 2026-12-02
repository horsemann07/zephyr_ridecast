/*
 * RideCast shared ESP application configuration.
 * SPDX-License-Identifier: MIT
 */
#ifndef RIDecast_ESP_CONFIG_H
#define RIDecast_ESP_CONFIG_H

#include <zephyr/kernel.h>

#ifndef CONFIG_RC_DEMO_SSID
#error "Define CONFIG_RC_DEMO_SSID in the application's Kconfig/prj.conf"
#endif

#ifndef CONFIG_RC_DEMO_PSK
#error "Define CONFIG_RC_DEMO_PSK in the application's Kconfig/prj.conf"
#endif

BUILD_ASSERT(sizeof(CONFIG_RC_DEMO_SSID) > 1 &&
             sizeof(CONFIG_RC_DEMO_SSID) <= 33,
             "CONFIG_RC_DEMO_SSID must contain 1..32 characters");

BUILD_ASSERT(sizeof(CONFIG_RC_DEMO_PSK) >= 9 &&
             sizeof(CONFIG_RC_DEMO_PSK) <= 64,
             "CONFIG_RC_DEMO_PSK must contain 8..63 characters");

#ifndef CONFIG_RC_ESP_TCP_PORT
#define CONFIG_RC_ESP_TCP_PORT 4242
#endif

#ifndef CONFIG_RC_ESP_UDP_PORT
#define CONFIG_RC_ESP_UDP_PORT 4243
#endif

#ifndef CONFIG_RC_ESP_AP_CHANNEL
#define CONFIG_RC_ESP_AP_CHANNEL 6
#endif

#ifndef CONFIG_RC_ESP_CLIENT_TIMEOUT_MS
#define CONFIG_RC_ESP_CLIENT_TIMEOUT_MS 5000
#endif

#ifndef CONFIG_RC_ESP_GPS_STALE_MS
#define CONFIG_RC_ESP_GPS_STALE_MS 5000
#endif

#ifndef CONFIG_RC_ESP_DHCP_SCAN_PERIOD_MS
#define CONFIG_RC_ESP_DHCP_SCAN_PERIOD_MS 500
#endif

#ifndef CONFIG_RC_ESP_DHCP_RETRY_MS
#define CONFIG_RC_ESP_DHCP_RETRY_MS 2000
#endif

#ifndef CONFIG_RC_ESP_AP_IP
#define CONFIG_RC_ESP_AP_IP "192.168.4.1"
#endif

#ifndef CONFIG_RC_ESP_AP_NETMASK
#define CONFIG_RC_ESP_AP_NETMASK "255.255.255.0"
#endif

#ifndef CONFIG_RC_ESP_DHCP_POOL_START
#define CONFIG_RC_ESP_DHCP_POOL_START "192.168.4.10"
#endif

#ifndef CONFIG_RC_ESP_UDP_BROADCAST
#define CONFIG_RC_ESP_UDP_BROADCAST "192.168.4.255"
#endif

#define RC_ESP_WIFI_EVENT_PAYLOAD_MAX  80U
#define RC_ESP_WIFI_EVENT_QUEUE_LEN    16U
#define RC_ESP_UART_TX_PAYLOAD_MAX     124U
#define RC_ESP_DHCP_TRACKED_LEASES     8U
#define RC_ESP_TCP_RX_CHUNK_SIZE       128U
#define RC_ESP_UART_RX_BUDGET          128U
#define RC_ESP_UART_PARTIAL_TIMEOUT_MS 100

#endif /* RIDecast_ESP_CONFIG_H */
