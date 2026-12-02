/*
 * RideCast Android GPS TCP receiver.
 * ACK is sent for each valid LOC1 line before optional UART/UDP mirroring.
 * Neither mirror is allowed to gate the Android ACK.
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>

#include "rc_protocol.h"
#include "rc_demo_location.h"
#include "rc_esp_config.h"
#include "rc_esp_uart.h"
#include "rc_esp_wifi.h"
#include "rc_esp_udp.h"
#include "rc_esp_tcp.h"

static int server_fd = -1;
static int client_fd = -1;
static bool tcp_enabled = true;

static int64_t next_server_retry_ms;
static int64_t last_client_input_ms;
static int64_t last_location_forward_ms;
static int64_t last_valid_location_ms;

static char client_ip[16] = "";
static char line_buffer[RC_DEMO_LINE_MAX + 1U];
static size_t line_used;
static bool line_overflow;

static char latest_location[RC_DEMO_LINE_MAX + 1U];
static bool have_latest_location;

static bool tcp_send_all(int fd, const char *data, size_t length)
{
    size_t sent = 0U;

    while (sent < length) {
        int rc = zsock_send(fd, data + sent, length - sent, 0);
        if (rc < 0 && errno == EINTR) {
            continue;
        }
        if (rc <= 0) {
            return false;
        }
        sent += (size_t)rc;
    }

    return true;
}

static void reset_line_state(void)
{
    line_used = 0U;
    line_overflow = false;
    line_buffer[0] = '\0';
}

static void close_client(const char *reason)
{
    if (client_fd < 0) {
        return;
    }

    zsock_close(client_fd);
    client_fd = -1;
    client_ip[0] = '\0';
    have_latest_location = false;
    reset_line_state();

    rc_esp_uart_send_frame(eRcTypeStatus,
                           eRcMsgDisconnected,
                           RC_TRANSPORT_WIFI,
                           reason != NULL ? reason : "TCP client disconnected");

    printk("[TCP] Client disconnected: %s\n",
           reason != NULL ? reason : "closed");
}

static int open_server(void)
{
    int reuse = 1;

    int fd = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) {
        return -errno;
    }

    (void)zsock_setsockopt(fd, ZSOCK_SOL_SOCKET,
                           ZSOCK_SO_REUSEADDR, &reuse, sizeof(reuse));

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(CONFIG_RC_ESP_TCP_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    if (zsock_bind(fd, (struct sockaddr *)&address,
                   sizeof(address)) < 0 ||
        zsock_listen(fd, 1) < 0) {
        int error = errno;
        zsock_close(fd);
        return -error;
    }

    server_fd = fd;
    printk("[TCP] GPS receiver listening on %s:%u\n",
           CONFIG_RC_ESP_AP_IP,
           (unsigned int)CONFIG_RC_ESP_TCP_PORT);
    return 0;
}

int rc_esp_tcp_init(void)
{
    server_fd = -1;
    client_fd = -1;
    tcp_enabled = true;
    next_server_retry_ms = 0;
    last_valid_location_ms = 0;
    have_latest_location = false;
    reset_line_state();

    int rc = open_server();
    if (rc != 0) {
        next_server_retry_ms =
            k_uptime_get() + CONFIG_RC_ESP_DHCP_RETRY_MS;
        printk("[TCP] Initial server setup failed: %d; retry scheduled\n", rc);
    }
    return rc;
}

void rc_esp_tcp_set_enabled(bool enabled)
{
    tcp_enabled = enabled;

    if (!enabled) {
        close_client("TCP forwarding disabled");
    }
}

bool rc_esp_tcp_is_connected(void)
{
    return client_fd >= 0;
}

void rc_esp_tcp_report_status(void)
{
    if (client_fd >= 0) {
        char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
        snprintf(message, sizeof(message),
                 "TCP client connected IP=%s",
                 client_ip[0] != '\0' ? client_ip : "unknown");

        rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgConnected,
                               RC_TRANSPORT_WIFI, message);
    } else {
        rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgDisconnected,
                               RC_TRANSPORT_WIFI,
                               "TCP client disconnected");
    }

    /* Replay only a fresh fix, including time spent cached on the ESP.
     * LOC1 validation caps age_ms at 3000. Never refresh an expired fix. */
    int64_t elapsed = k_uptime_get() - last_valid_location_ms;
    if (client_fd >= 0 && have_latest_location && elapsed >= 0 &&
        elapsed <= CONFIG_RC_ESP_GPS_STALE_MS) {
        const char *age_field = strrchr(latest_location, ',');
        if (age_field != NULL) {
            unsigned long age = strtoul(age_field + 1, NULL, 10);
            uint64_t total_age = (uint64_t)age + (uint64_t)elapsed;
            if (total_age <= 3000U) {
                char replay[RC_DEMO_LINE_MAX + 1U];
                int n = snprintf(replay, sizeof(replay), "%.*s,%u",
                                 (int)(age_field - latest_location),
                                 latest_location, (unsigned int)total_age);
                if (n > 0 && (size_t)n < sizeof(replay)) {
                    rc_esp_uart_send_frame(eRcTypeData, eRcMsgSendData,
                                           RC_TRANSPORT_WIFI, replay);
                }
            }
        }
    }
}

static void accept_client(void)
{
    struct sockaddr_in peer;
    socklen_t peer_length = sizeof(peer);

    int fd = zsock_accept(server_fd,
                          (struct sockaddr *)&peer,
                          &peer_length);
    if (fd < 0) {
        return;
    }

    if (!tcp_enabled || !rc_esp_wifi_ap_is_ready()) {
        zsock_close(fd);
        return;
    }

    client_fd = fd;
    if (net_addr_ntop(NET_AF_INET, &peer.sin_addr,
                      client_ip, sizeof(client_ip)) == NULL) {
        snprintf(client_ip, sizeof(client_ip), "unknown");
    }

    int64_t now = k_uptime_get();
    last_client_input_ms = now;
    last_location_forward_ms = now - 200;
    reset_line_state();

    char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
    snprintf(message, sizeof(message),
             "TCP client connected IP=%s", client_ip);

    rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgConnected,
                           RC_TRANSPORT_WIFI, message);
    printk("[TCP] Client connected IP=%s\n", client_ip);
}

static void process_complete_line(int64_t now)
{
    if (!line_overflow && line_used > 0U &&
        line_buffer[line_used - 1U] == '\r') {
        --line_used;
    }

    bool valid = !line_overflow &&
                 rc_demo_location_valid((const uint8_t *)line_buffer,
                                         (uint16_t)line_used);

    const char *reply = valid ? "OK\n" : "ERR invalid\n";

    if (valid) {
        line_buffer[line_used] = '\0';
    }

    /*
     * This ACK is independent of UART availability and UDP success.
     * A valid sample always receives OK, even if mirror rate-limited.
     */
    if (!tcp_send_all(client_fd, reply, strlen(reply))) {
        close_client("TCP ACK write failed");
        return;
    }

    if (valid) {
        snprintf(latest_location, sizeof(latest_location),
                 "%s", line_buffer);
        have_latest_location = true;
        last_valid_location_ms = now;

        if ((now - last_location_forward_ms) >= 200) {
            rc_esp_uart_send_frame(eRcTypeData, eRcMsgSendData,
                                   RC_TRANSPORT_WIFI, latest_location);
            rc_esp_udp_send_location(latest_location);
            last_location_forward_ms = now;
        }
    }

    reset_line_state();
}

static void receive_client_data(void)
{
    char chunk[RC_ESP_TCP_RX_CHUNK_SIZE];

    int received = zsock_recv(client_fd, chunk,
                              sizeof(chunk), ZSOCK_MSG_DONTWAIT);

    if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        return;
    }

    if (received <= 0) {
        close_client("TCP peer closed");
        return;
    }

    last_client_input_ms = k_uptime_get();

    for (int i = 0; i < received && client_fd >= 0; ++i) {
        if (chunk[i] == '\n') {
            process_complete_line(k_uptime_get());
        } else if (!line_overflow) {
            if (line_used < RC_DEMO_LINE_MAX) {
                line_buffer[line_used++] = chunk[i];
            } else {
                line_overflow = true;
            }
        }
    }
}

void rc_esp_tcp_service(void)
{
    int64_t now = k_uptime_get();

    if (server_fd < 0) {
        if (now >= next_server_retry_ms) {
            int rc = open_server();
            if (rc != 0) {
                next_server_retry_ms =
                    now + CONFIG_RC_ESP_DHCP_RETRY_MS;
                printk("[TCP] Server retry failed: %d\n", rc);
            }
        }
        return;
    }

    if (client_fd >= 0 &&
        (!tcp_enabled ||
         !rc_esp_wifi_ap_is_ready() ||
         (now - last_client_input_ms) >
             CONFIG_RC_ESP_CLIENT_TIMEOUT_MS)) {
        close_client("TCP idle timeout or AP unavailable");
    }

    struct zsock_pollfd pfd = {
        .fd = (client_fd >= 0) ? client_fd : server_fd,
        .events = ZSOCK_POLLIN,
    };

    int poll_rc = zsock_poll(&pfd, 1, 0);
    if (poll_rc <= 0) {
        return;
    }

    if ((pfd.revents & (ZSOCK_POLLERR | ZSOCK_POLLHUP | ZSOCK_POLLNVAL)) != 0) {
        if (client_fd >= 0) {
            close_client("TCP socket error");
        }
        return;
    }

    if ((pfd.revents & ZSOCK_POLLIN) == 0) {
        return;
    }

    if (client_fd < 0) {
        accept_client();
    } else {
        receive_client_data();
    }
}
