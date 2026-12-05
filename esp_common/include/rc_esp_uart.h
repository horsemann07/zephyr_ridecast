/*
 * RideCast ESP UART transport interface.
 * SPDX-License-Identifier: MIT
 */
#ifndef RIDECAST_ESP_UART_H
#define RIDECAST_ESP_UART_H

#include <stdbool.h>
#include <stdint.h>

#include "rc_protocol.h"

/* Initialize UART and start independent heartbeat thread. */
int rc_esp_uart_init(void);

/* Local UART peripheral readiness, not remote H7 connectivity. */
bool rc_esp_uart_is_ready(void);

/* Process non-heartbeat commands from application main thread. */
void rc_esp_uart_service(void);

/* Thread-safe transmission. Do not call from ISR. */
void rc_esp_uart_send_frame(uint8_t type,
                           uint8_t message_id,
                           uint8_t transport,
                           const char *payload);

/* Binary-safe bounded frame; optionally return wire sequence for flow control. */
bool rc_esp_uart_send_binary(uint8_t type, uint8_t message_id, uint8_t transport,
                            const uint8_t *payload, uint16_t length, uint16_t *sequence);

/* Safe to call from network-management callbacks. */
void rc_esp_uart_queue_status(uint8_t message_id,
                             uint8_t transport,
                             const char *payload);

/* UART diagnostic counter. */
uint32_t rc_esp_uart_dropped_event_count(void);

#endif /* RIDECAST_ESP_UART_H */