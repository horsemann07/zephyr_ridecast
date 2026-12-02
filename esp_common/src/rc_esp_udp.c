/*
 * RideCast Windows map UDP broadcast mirror.
 * UDP failure is deliberately independent of the Android TCP ACK.
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>

#include "rc_esp_config.h"
#include "rc_esp_udp.h"

static int udp_socket = -1;
static struct sockaddr_in udp_target;

int rc_esp_udp_init(void)
{
    int enabled = 1;

    udp_socket = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (udp_socket < 0) {
        printk("[UDP] Windows mirror unavailable errno=%d\n", errno);
        return -errno;
    }

    if (zsock_setsockopt(udp_socket,
                         ZSOCK_SOL_SOCKET,
                         ZSOCK_SO_BROADCAST,
                         &enabled, sizeof(enabled)) < 0) {
        int error = errno;
        zsock_close(udp_socket);
        udp_socket = -1;
        printk("[UDP] Enable broadcast failed errno=%d\n", error);
        return -error;
    }

    memset(&udp_target, 0, sizeof(udp_target));
    udp_target.sin_family = AF_INET;
    udp_target.sin_port = htons(CONFIG_RC_ESP_UDP_PORT);

    if (net_addr_pton(NET_AF_INET,
                      CONFIG_RC_ESP_UDP_BROADCAST,
                      &udp_target.sin_addr) != 0) {
        zsock_close(udp_socket);
        udp_socket = -1;
        return -EINVAL;
    }

    printk("[UDP] Windows mirror broadcast %s:%u\n",
           CONFIG_RC_ESP_UDP_BROADCAST,
           (unsigned int)CONFIG_RC_ESP_UDP_PORT);
    return 0;
}

void rc_esp_udp_send_location(const char *loc1_line)
{
    if (udp_socket < 0 || loc1_line == NULL) {
        return;
    }

    size_t length = strlen(loc1_line);
    int sent = zsock_sendto(
        udp_socket, loc1_line, length, ZSOCK_MSG_DONTWAIT,
        (struct sockaddr *)&udp_target, sizeof(udp_target));

    if (sent < 0 || (size_t)sent != length) {
        printk("[UDP] Windows mirror send failed errno=%d\n", errno);
    }
}
