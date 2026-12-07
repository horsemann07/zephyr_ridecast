/* SPDX-License-Identifier: MIT */
#ifndef HOST_UART_H
#define HOST_UART_H
#include <stdint.h>

/* Initialize UART reception and heartbeat state; returns 0 on success. */
int host_uart_init(void);

/* Echo the accepted ESP map-frame sequence (zero-payload command). */
void host_uart_map_ack(uint16_t sequence);

/* Drain received frames and service heartbeats from the main loop. */
void host_uart_process(void);

uint16_t host_uart_info_send(uint8_t id,uint16_t token);
uint16_t host_uart_info_command(uint8_t id);
#endif /* HOST_UART_H */
