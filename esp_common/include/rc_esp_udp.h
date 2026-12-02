/*
 * RideCast Windows map UDP mirror.
 * SPDX-License-Identifier: MIT
 */
#ifndef RIDecast_ESP_UDP_H
#define RIDecast_ESP_UDP_H

int rc_esp_udp_init(void);
void rc_esp_udp_send_location(const char *loc1_line);

#endif /* RIDecast_ESP_UDP_H */
