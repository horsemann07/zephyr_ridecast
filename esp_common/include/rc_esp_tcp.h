/*
 * RideCast Android GPS TCP server.
 * SPDX-License-Identifier: MIT
 */
#ifndef RIDecast_ESP_TCP_H
#define RIDecast_ESP_TCP_H

#include <stdbool.h>

int rc_esp_tcp_init(void);

/* Non-blocking; call frequently from the main loop. */
void rc_esp_tcp_service(void);

void rc_esp_tcp_set_enabled(bool enabled);
bool rc_esp_tcp_is_connected(void);
void rc_esp_tcp_report_status(void);

#endif /* RIDecast_ESP_TCP_H */
