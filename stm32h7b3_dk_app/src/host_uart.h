/* SPDX-License-Identifier: MIT */
#ifndef HOST_UART_H
#define HOST_UART_H

/* Initialize UART reception and heartbeat state; returns 0 on success. */
int host_uart_init(void);

/* Drain received frames and service heartbeats from the main loop. */
void host_uart_process(void);

#endif /* HOST_UART_H */
