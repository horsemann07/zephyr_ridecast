/*
 * RideCast ESP Wi-Fi SoftAP manager.
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/wifi_mgmt.h>
#include <zephyr/sys/atomic.h>

#include "rc_protocol.h"
#include "rc_esp_config.h"
#include "rc_esp_uart.h"
#include "rc_esp_wifi.h"
#include "rc_esp_dhcp.h"
#include "rc_esp_tcp.h"

static struct net_if *wifi_interface;
static struct net_mgmt_event_callback wifi_callback;

static atomic_t ap_ready;
static atomic_t station_count;

static void wifi_event_handler(struct net_mgmt_event_callback *cb,
                               uint64_t event,
                               struct net_if *iface)
{
    if (iface != wifi_interface || cb->info == NULL) {
        return;
    }

    if (event == NET_EVENT_WIFI_AP_ENABLE_RESULT) {
        const struct wifi_status *result = cb->info;

        if (result->status == 0) {
            atomic_set(&ap_ready, 1);
            printk("[WiFi] AP STARTED SSID=%s IP=%s\n",
                   CONFIG_RC_DEMO_SSID, CONFIG_RC_ESP_AP_IP);
            rc_esp_uart_queue_status(
                eRcMsgWifiApStarted, RC_TRANSPORT_WIFI,
                "ESP32 AP started; IP=" CONFIG_RC_ESP_AP_IP);
        } else {
            atomic_clear(&ap_ready);
            atomic_set(&station_count, 0);
            char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
            snprintf(message, sizeof(message),
                     "AP start failed; status=%d", result->status);
            printk("[WiFi] AP START FAILED: %d\n", result->status);
            rc_esp_uart_queue_status(
                eRcMsgWifiApStartFailed, RC_TRANSPORT_WIFI, message);
        }
    } else if (event == NET_EVENT_WIFI_AP_DISABLE_RESULT) {
        const struct wifi_status *result = cb->info;

        if (result->status == 0) {
            atomic_clear(&ap_ready);
            atomic_set(&station_count, 0);
            printk("[WiFi] AP STOPPED\n");
            rc_esp_uart_queue_status(
                eRcMsgWifiApStopped, RC_TRANSPORT_WIFI,
                "ESP32 AP stopped");
        } else {
            char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
            snprintf(message, sizeof(message),
                     "AP stop failed; status=%d", result->status);
            rc_esp_uart_queue_status(
                eRcMsgConnectionFailed, RC_TRANSPORT_WIFI, message);
        }
    } else if (event == NET_EVENT_WIFI_AP_STA_CONNECTED) {
        const struct wifi_ap_sta_info *sta = cb->info;
        char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];

        atomic_inc(&station_count);
        snprintf(message, sizeof(message),
                 "MAC=%02X:%02X:%02X:%02X:%02X:%02X",
                 sta->mac[0], sta->mac[1], sta->mac[2],
                 sta->mac[3], sta->mac[4], sta->mac[5]);

        printk("[WiFi] CLIENT ASSOCIATED: %s stations=%u\n",
               message, rc_esp_wifi_station_count());
        rc_esp_uart_queue_status(
            eRcMsgWifiClientAssociated, RC_TRANSPORT_WIFI, message);
    } else if (event == NET_EVENT_WIFI_AP_STA_DISCONNECTED) {
        const struct wifi_ap_sta_info *sta = cb->info;
        char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];

        if (atomic_get(&station_count) > 0) {
            atomic_dec(&station_count);
        }

        snprintf(message, sizeof(message),
                 "MAC=%02X:%02X:%02X:%02X:%02X:%02X",
                 sta->mac[0], sta->mac[1], sta->mac[2],
                 sta->mac[3], sta->mac[4], sta->mac[5]);

        printk("[WiFi] CLIENT DISCONNECTED: %s stations=%u\n",
               message, rc_esp_wifi_station_count());
        rc_esp_uart_queue_status(
            eRcMsgWifiClientDisconnected, RC_TRANSPORT_WIFI, message);
    }
}

static int configure_ap_ipv4(void)
{
    struct net_in_addr address;
    struct net_in_addr netmask;

    if (net_addr_pton(NET_AF_INET, CONFIG_RC_ESP_AP_IP, &address) != 0 ||
        net_addr_pton(NET_AF_INET, CONFIG_RC_ESP_AP_NETMASK, &netmask) != 0) {
        return -EINVAL;
    }

    if (net_if_ipv4_addr_add(wifi_interface, &address,
                             NET_ADDR_MANUAL, 0) == NULL) {
        return -EADDRNOTAVAIL;
    }

    if (!net_if_ipv4_set_netmask_by_addr(wifi_interface,
                                         &address, &netmask)) {
        return -EINVAL;
    }

    return 0;
}

int rc_esp_wifi_set_enabled(bool enabled)
{
    if (wifi_interface == NULL) {
        return -ENODEV;
    }

    if (!enabled) {
        if (!rc_esp_wifi_ap_is_ready()) {
            return 0;
        }
        return net_mgmt(NET_REQUEST_WIFI_AP_DISABLE,
                        wifi_interface, NULL, 0);
    }

    if (rc_esp_wifi_ap_is_ready()) {
        return 0;
    }

    struct wifi_connect_req_params params = {
        .ssid = (const uint8_t *)CONFIG_RC_DEMO_SSID,
        .ssid_length = sizeof(CONFIG_RC_DEMO_SSID) - 1U,
        .psk = (const uint8_t *)CONFIG_RC_DEMO_PSK,
        .psk_length = sizeof(CONFIG_RC_DEMO_PSK) - 1U,
        .channel = CONFIG_RC_ESP_AP_CHANNEL,
        .band = WIFI_FREQ_BAND_2_4_GHZ,
        .security = WIFI_SECURITY_TYPE_PSK,
    };

    return net_mgmt(NET_REQUEST_WIFI_AP_ENABLE,
                    wifi_interface, &params, sizeof(params));
}

int rc_esp_wifi_init(void)
{
    wifi_interface = net_if_get_first_wifi();
    if (wifi_interface == NULL) {
        printk("[WiFi] No Wi-Fi network interface found\n");
        return -ENODEV;
    }

    net_mgmt_init_event_callback(
        &wifi_callback,
        wifi_event_handler,
        NET_EVENT_WIFI_AP_ENABLE_RESULT |
        NET_EVENT_WIFI_AP_DISABLE_RESULT |
        NET_EVENT_WIFI_AP_STA_CONNECTED |
        NET_EVENT_WIFI_AP_STA_DISCONNECTED);

    net_mgmt_add_event_callback(&wifi_callback);

    int rc = configure_ap_ipv4();
    if (rc != 0) {
        printk("[WiFi] IPv4 AP configuration failed: %d\n", rc);
        return rc;
    }

    rc = rc_esp_wifi_set_enabled(true);
    if (rc != 0) {
        printk("[WiFi] AP enable request failed: %d\n", rc);
    }

    return rc;
}

struct net_if *rc_esp_wifi_iface(void)
{
    return wifi_interface;
}

bool rc_esp_wifi_ap_is_ready(void)
{
    return atomic_get(&ap_ready) != 0;
}

unsigned int rc_esp_wifi_station_count(void)
{
    return (unsigned int)atomic_get(&station_count);
}

void rc_esp_wifi_report_status(void)
{
    char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];

    if (!rc_esp_wifi_ap_is_ready()) {
        snprintf(message, sizeof(message), "AP down");
        rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgWifiApStopped,
                               RC_TRANSPORT_WIFI, "ESP32 AP stopped");
    } else {
        unsigned int stations = rc_esp_wifi_station_count();

        snprintf(message, sizeof(message),
                 "AP ready %s TCP=%u DHCP=%s clients=%u",
                 CONFIG_RC_ESP_AP_IP,
                 (unsigned int)CONFIG_RC_ESP_TCP_PORT,
                 rc_esp_dhcp_is_ready() ? "ready" : "starting",
                 stations);

        rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgWifiApStarted,
                               RC_TRANSPORT_WIFI,
                               "ESP32 AP started; IP=" CONFIG_RC_ESP_AP_IP);

        if (stations > 0U) {
            char station_message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
            snprintf(station_message, sizeof(station_message),
                     "Associated stations=%u", stations);
            rc_esp_uart_send_frame(eRcTypeStatus,
                                   eRcMsgWifiClientAssociated,
                                   RC_TRANSPORT_WIFI,
                                   station_message);
        }
    }

    rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgWifiStatus,
                           RC_TRANSPORT_WIFI, message);
}
