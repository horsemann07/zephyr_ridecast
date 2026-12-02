/*
 * RideCast ESP DHCP server interface.
 * SPDX-License-Identifier: MIT
 */
#ifndef RIDecast_ESP_DHCP_H
#define RIDecast_ESP_DHCP_H

#include <stdbool.h>
#include <zephyr/net/net_if.h>

int rc_esp_dhcp_init(struct net_if *iface);

/* Non-blocking; call frequently from the main loop. */
void rc_esp_dhcp_service(void);

bool rc_esp_dhcp_is_ready(void);
void rc_esp_dhcp_report_status(void);

#endif /* RIDecast_ESP_DHCP_H */
