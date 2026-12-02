/*
 * RideCast ESP Wi-Fi AP interface.
 * SPDX-License-Identifier: MIT
 */
#ifndef RIDecast_ESP_WIFI_H
#define RIDecast_ESP_WIFI_H

#include <stdbool.h>
#include <stdint.h>
#include <zephyr/net/net_if.h>

int rc_esp_wifi_init(void);
struct net_if *rc_esp_wifi_iface(void);
bool rc_esp_wifi_ap_is_ready(void);
unsigned int rc_esp_wifi_station_count(void);
int rc_esp_wifi_set_enabled(bool enabled);
void rc_esp_wifi_report_status(void);

#endif /* RIDecast_ESP_WIFI_H */
