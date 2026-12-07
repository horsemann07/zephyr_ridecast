/*
 * RideCast STM32H7 command dispatcher.
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>

#include "rc_protocol.h"
#include "rc_infotainment.h"
#include "rc_esp_ble.h"
#include "rc_esp_config.h"
#include "rc_esp_uart.h"
#include "rc_esp_wifi.h"
#include "rc_esp_dhcp.h"
#include "rc_esp_tcp.h"
#include "rc_esp_command.h"

void rc_esp_command_handle(const rc_frame_t *frame)
{
    if (frame == NULL || frame->type != eRcTypeCmd) {
        return;
    }

    if (rc_info_command(frame->messageId)) { rc_esp_ble_command(frame->messageId,frame->sequence); return; }
    switch (frame->messageId) {
    case eRcMsgPing:
        /* H7 heartbeat is diagnostic only; it never gates Android GPS. */
        rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgPong,
                               RC_TRANSPORT_COMMON, NULL);
        break;

    case eRcMsgGetVersion:
        rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgGetVersion,
                               RC_TRANSPORT_COMMON,
                               "RideCast ESP common LOC1 v2");
        break;

    case eRcMsgWifiGetConfig:
        {
            char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
            snprintf(message, sizeof(message),
                     "SSID=%s IP=%s TCP=%u UDP=%u",
                     CONFIG_RC_DEMO_SSID,
                     CONFIG_RC_ESP_AP_IP,
                     (unsigned int)CONFIG_RC_ESP_TCP_PORT,
                     (unsigned int)CONFIG_RC_ESP_UDP_PORT);
            rc_esp_uart_send_frame(
                eRcTypeStatus, eRcMsgWifiGetConfig,
                RC_TRANSPORT_WIFI, message);
        }
        break;

    case eRcMsgGetStatus:
        /*
         * Send a state snapshot, not only events that occurred after H7 boot.
         * Each response uses existing message IDs and frame format.
         */
        rc_esp_wifi_report_status();
        rc_esp_dhcp_report_status();
        rc_esp_tcp_report_status();
        rc_esp_ble_report();
        break;

    case eRcMsgWifiStatus:
        rc_esp_wifi_report_status();
        rc_esp_dhcp_report_status();
        rc_esp_tcp_report_status();
        break;

    case eRcMsgWifiStart:
    case eRcMsgStartAll:
        rc_esp_tcp_set_enabled(true);
        {
            int rc = rc_esp_wifi_set_enabled(true);
            if (rc != 0) {
                char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
                snprintf(message, sizeof(message),
                         "AP start request failed; rc=%d", rc);
                rc_esp_uart_send_frame(
                    eRcTypeStatus, eRcMsgWifiApStartFailed,
                    RC_TRANSPORT_WIFI, message);
            }
        }
        break;

    case eRcMsgWifiStop:
    case eRcMsgStopAll:
        rc_esp_tcp_set_enabled(false);
        {
            int rc = rc_esp_wifi_set_enabled(false);
            if (rc != 0) {
                rc_esp_uart_send_frame(
                    eRcTypeStatus, eRcMsgConnectionFailed,
                    RC_TRANSPORT_WIFI, "AP stop request failed");
            }
        }
        break;

    default:
        rc_esp_uart_send_frame(
            eRcTypeStatus, eRcMsgGetStatus,
            RC_TRANSPORT_COMMON, "unsupported demo command");
        break;
    }
}
