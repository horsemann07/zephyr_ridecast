/*
 * RideCast common ESP firmware: ESP32 and ESP32-S3
 * UART event reporting to STM32H7 using the existing RideCast frame format.
 *
 * SPDX-License-Identifier: MIT
 *
 * Required protocol additions are listed after this source in the chat:
 * eRcMsgWifiApStarted          = 0x15
 * eRcMsgWifiApStartFailed      = 0x16
 * eRcMsgWifiClientAssociated   = 0x17
 * eRcMsgWifiClientDisconnected = 0x18
 * eRcMsgWifiDhcpAssigned       = 0x19
 * eRcMsgWifiApStopped          = 0x1A
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/net/dhcpv4_server.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/wifi_mgmt.h>
#include <zephyr/sys/atomic.h>

#include "rc_protocol.h"
#include "rc_demo_location.h"

/* --------------------------------------------------------------------------
 * Configuration
 * -------------------------------------------------------------------------- */

#define HOST_NODE DT_ALIAS(ridecast_uart)

#if !DT_NODE_EXISTS(HOST_NODE)
    #error "Provide a board overlay defining ridecast-uart"
#endif

#define DEMO_PORT              4242
#define MAP_UDP_PORT           4243
#define CLIENT_TIMEOUT_MS      5000
#define DHCP_SCAN_PERIOD_MS    500
#define WIFI_EVENT_PAYLOAD_MAX 80
#define DHCP_TRACKED_LEASES    8
#define UART_TX_PAYLOAD_MAX    124

BUILD_ASSERT(sizeof(CONFIG_RC_DEMO_SSID) > 1 && sizeof(CONFIG_RC_DEMO_SSID) <= 33,
             "CONFIG_RC_DEMO_SSID must contain 1..32 characters");

BUILD_ASSERT(sizeof(CONFIG_RC_DEMO_PSK) >= 9 && sizeof(CONFIG_RC_DEMO_PSK) <= 64,
             "CONFIG_RC_DEMO_PSK must contain 8..63 characters");

/*
 * Keep the event structure definition BEFORE K_MSGQ_DEFINE.
 * Wi-Fi callbacks enqueue events; only the main thread transmits UART frames.
 */
struct wifi_uart_event
{
    uint8_t message_id;
    char payload[WIFI_EVENT_PAYLOAD_MAX];
};

K_MSGQ_DEFINE(wifi_event_queue, sizeof(struct wifi_uart_event), 8, 4);

/* --------------------------------------------------------------------------
 * Global state
 * -------------------------------------------------------------------------- */

static const struct device* const host_uart = DEVICE_DT_GET(HOST_NODE);

static struct net_if* wifi_iface;
static struct net_mgmt_event_callback wifi_cb;

static atomic_t ap_ready;
static atomic_t station_count; /* Diagnostic only; never gates GPS reception. */
static atomic_t ap_changed;

static uint16_t tx_sequence;
static bool host_uart_ready;
static int udp_mirror_socket = -1;
static struct sockaddr_in udp_mirror_target;

static bool forwarding = true;
static bool dhcp_server_ready;
static struct net_in_addr dhcp_pool_addr;
static int64_t next_dhcp_attempt_ms;

/* --------------------------------------------------------------------------
 * UART frame transmit
 * -------------------------------------------------------------------------- */

/*
 * Only the main thread calls send_frame().
 * This prevents UART frames from interleaving when Wi-Fi events arrive.
 */
static void send_frame(uint8_t type, uint8_t id, uint8_t transport, const char* text)
{
    if(!host_uart_ready)
    {
        return;
    }

    uint8_t bytes[RC_FRAME_MIN_LEN + UART_TX_PAYLOAD_MAX];
    size_t len = (text == NULL) ? 0U : strlen(text);

    if(len > UART_TX_PAYLOAD_MAX)
    {
        printk("[UART] Payload too long; frame dropped\n");
        return;
    }

    bytes[0] = rc_make_header(RC_PROTOCOL_VERSION, type, RC_FLAG_NONE);
    bytes[1] = id;
    bytes[2] = transport;
    rc_write_u16(bytes + 3, ++tx_sequence);
    rc_write_u16(bytes + 5, (uint16_t)len);

    if(len > 0U)
    {
        memcpy(bytes + RC_FRAME_FIXED_LEN, text, len);
    }

    rc_write_u16(bytes + RC_FRAME_FIXED_LEN + len,
                 rc_crc16(bytes, (uint16_t)(RC_FRAME_FIXED_LEN + len)));

    for(size_t i = 0; i < RC_FRAME_MIN_LEN + len; ++i)
    {
        uart_poll_out(host_uart, bytes[i]);
    }
}

/* --------------------------------------------------------------------------
 * Windows map mirror: broadcast accepted LOC1 lines over UDP/4243.
 * This path is independent of STM32H7 and never affects the TCP ACK.
 * -------------------------------------------------------------------------- */
static void udp_mirror_init(void)
{
    int enabled = 1;

    udp_mirror_socket = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if(udp_mirror_socket < 0)
    {
        printk("[UDP] Windows mirror socket unavailable: errno=%d\n", errno);
        return;
    }

    if(zsock_setsockopt(udp_mirror_socket, ZSOCK_SOL_SOCKET, ZSOCK_SO_BROADCAST,
                        &enabled, sizeof(enabled)) < 0)
    {
        printk("[UDP] Cannot enable broadcast: errno=%d\n", errno);
        zsock_close(udp_mirror_socket);
        udp_mirror_socket = -1;
        return;
    }

    memset(&udp_mirror_target, 0, sizeof(udp_mirror_target));
    udp_mirror_target.sin_family      = AF_INET;
    udp_mirror_target.sin_port        = htons(MAP_UDP_PORT);
    udp_mirror_target.sin_addr.s_addr = htonl(0xC0A804FFU); /* 192.168.4.255 */

    printk("[UDP] Windows location mirror ready on broadcast port %d\n", MAP_UDP_PORT);
}

static void udp_mirror_location(const char* loc1_line)
{
    if(udp_mirror_socket < 0 || loc1_line == NULL)
    {
        return;
    }

    size_t len = strlen(loc1_line);
    int sent =
    zsock_sendto(udp_mirror_socket, loc1_line, len, 0,
                 (struct sockaddr*)&udp_mirror_target, sizeof(udp_mirror_target));
    if(sent < 0 || (size_t)sent != len)
    {
        /* A Windows mirror failure must never break Android's TCP ACK. */
        printk("[UDP] Windows mirror send failed: errno=%d\n", errno);
    }
}

/* --------------------------------------------------------------------------
 * Wi-Fi event queue
 * -------------------------------------------------------------------------- */

static void queue_wifi_event(uint8_t message_id, const char* message)
{
    struct wifi_uart_event event = {
        .message_id = message_id,
    };

    if(message != NULL)
    {
        snprintf(event.payload, sizeof(event.payload), "%s", message);
    }
    else
    {
        event.payload[0] = '\0';
    }

    if(k_msgq_put(&wifi_event_queue, &event, K_NO_WAIT) != 0)
    {
        printk("[WiFi] UART event queue full; event 0x%02X dropped\n", message_id);
    }
}

/*
 * Called only from the main thread.
 * This function drains every queued Wi-Fi event and forwards it to STM32H7.
 */
static void service_wifi_event_queue(void)
{
    struct wifi_uart_event event;

    while(k_msgq_get(&wifi_event_queue, &event, K_NO_WAIT) == 0)
    {
        send_frame(eRcTypeStatus, event.message_id, RC_TRANSPORT_WIFI, event.payload);
    }
}

/* --------------------------------------------------------------------------
 * DHCP lease reporting
 *
 * Zephyr's DHCPv4 server exposes active leases through
 * net_dhcpv4_server_foreach_lease(). We scan periodically and report each
 * newly observed allocated client address once. This is not a DHCP packet
 * trace; it reports an active lease after the server has allocated it.
 * -------------------------------------------------------------------------- */

struct dhcp_lease_scan
{
    char ip[DHCP_TRACKED_LEASES][16];
    size_t count;
};

static char reported_lease_ips[DHCP_TRACKED_LEASES][16];
static size_t reported_lease_count;

static bool ip_in_list(const char* ip, char list[][16], size_t count)
{
    for(size_t i = 0; i < count; ++i)
    {
        if(strcmp(ip, list[i]) == 0)
        {
            return true;
        }
    }

    return false;
}

static void dhcp_lease_scan_cb(struct net_if* iface, struct dhcpv4_addr_slot* lease, void* user_data)
{
    ARG_UNUSED(iface);

    struct dhcp_lease_scan* scan = user_data;

    if(lease == NULL || lease->state != DHCPV4_SERVER_ADDR_ALLOCATED ||
       scan->count >= DHCP_TRACKED_LEASES)
    {
        return;
    }

    char ip[16];

    if(net_addr_ntop(NET_AF_INET, &lease->addr, ip, sizeof(ip)) == NULL)
    {
        return;
    }

    /* Report only newly observed leases, not every periodic scan. */
    if(!ip_in_list(ip, reported_lease_ips, reported_lease_count))
    {
        char message[WIFI_EVENT_PAYLOAD_MAX];

        snprintf(message, sizeof(message), "Client IP=%s", ip);
        queue_wifi_event(eRcMsgWifiDhcpAssigned, message);

        printk("[DHCP] Client lease assigned: %s\n", ip);
    }

    snprintf(scan->ip[scan->count], sizeof(scan->ip[scan->count]), "%s", ip);
    scan->count++;
}

static void poll_dhcp_leases(void)
{
    struct dhcp_lease_scan scan = { 0 };

    if(!dhcp_server_ready || wifi_iface == NULL)
    {
        return;
    }

    int rc = net_dhcpv4_server_foreach_lease(wifi_iface, dhcp_lease_scan_cb, &scan);
    if(rc != 0)
    {
        printk("[DHCP] Lease scan failed: %d\n", rc);
        return;
    }

    memcpy(reported_lease_ips, scan.ip, sizeof(reported_lease_ips));
    reported_lease_count = scan.count;
}

/* --------------------------------------------------------------------------
 * Wi-Fi management events
 * -------------------------------------------------------------------------- */

static void wifi_event(struct net_mgmt_event_callback* cb, uint64_t event, struct net_if* iface)
{
    if(iface != wifi_iface || cb->info == NULL)
    {
        return;
    }

    if(event == NET_EVENT_WIFI_AP_ENABLE_RESULT)
    {
        const struct wifi_status* result = cb->info;

        if(result->status == 0)
        {
            atomic_set(&ap_ready, 1);

            printk("[WiFi] AP STARTED\n");
            printk("[WiFi] SSID: %s\n", CONFIG_RC_DEMO_SSID);
            printk("[WiFi] AP IP: 192.168.4.1\n");

            queue_wifi_event(eRcMsgWifiApStarted,
                             "ESP32 AP started; IP=192.168.4.1");
        }
        else
        {
            char message[WIFI_EVENT_PAYLOAD_MAX];

            atomic_clear(&ap_ready);
            atomic_set(&station_count, 0);

            snprintf(message, sizeof(message), "AP start failed; status=%d",
                     result->status);

            printk("[WiFi] AP START FAILED: %d\n", result->status);

            queue_wifi_event(eRcMsgWifiApStartFailed, message);
        }

        atomic_set(&ap_changed, 1);
    }
    else if(event == NET_EVENT_WIFI_AP_DISABLE_RESULT)
    {
        const struct wifi_status* result = cb->info;

        if(result->status == 0)
        {
            atomic_clear(&ap_ready);
            atomic_set(&station_count, 0);

            printk("[WiFi] AP STOPPED\n");

            queue_wifi_event(eRcMsgWifiApStopped, "ESP32 AP stopped");
        }
        else
        {
            char message[WIFI_EVENT_PAYLOAD_MAX];

            snprintf(message, sizeof(message), "AP stop failed; status=%d",
                     result->status);

            printk("[WiFi] AP STOP FAILED: %d\n", result->status);

            queue_wifi_event(eRcMsgConnectionFailed, message);
        }

        atomic_set(&ap_changed, 1);
    }
    else if(event == NET_EVENT_WIFI_AP_STA_CONNECTED)
    {
        const struct wifi_ap_sta_info* sta = cb->info;
        char message[WIFI_EVENT_PAYLOAD_MAX];

        /* Keep AP association count for diagnostics only; never gate TCP GPS. */
        atomic_inc(&station_count);
        printk("[WiFi] AP station count=%ld\n", (long)atomic_get(&station_count));

        snprintf(message, sizeof(message), "MAC=%02X:%02X:%02X:%02X:%02X:%02X",
                 sta->mac[0], sta->mac[1], sta->mac[2], sta->mac[3],
                 sta->mac[4], sta->mac[5]);

        printk("[WiFi] CLIENT ASSOCIATED: %s\n", message);

        queue_wifi_event(eRcMsgWifiClientAssociated, message);
        atomic_set(&ap_changed, 1);
    }
    else if(event == NET_EVENT_WIFI_AP_STA_DISCONNECTED)
    {
        const struct wifi_ap_sta_info* sta = cb->info;
        char message[WIFI_EVENT_PAYLOAD_MAX];

        /* Association count is diagnostic only. TCP socket state is authoritative. */
        if(atomic_get(&station_count) > 0)
        {
            atomic_dec(&station_count);
        }

        snprintf(message, sizeof(message), "MAC=%02X:%02X:%02X:%02X:%02X:%02X",
                 sta->mac[0], sta->mac[1], sta->mac[2], sta->mac[3],
                 sta->mac[4], sta->mac[5]);

        printk("[WiFi] CLIENT DISCONNECTED: %s\n", message);

        queue_wifi_event(eRcMsgWifiClientDisconnected, message);
        atomic_set(&ap_changed, 1);
    }
}

/* --------------------------------------------------------------------------
 * AP setup and status
 * -------------------------------------------------------------------------- */

static int set_ap(bool enabled)
{
    if(!enabled)
    {
        return net_mgmt(NET_REQUEST_WIFI_AP_DISABLE, wifi_iface, NULL, 0);
    }

    struct wifi_connect_req_params params = {
        .ssid        = (const uint8_t*)CONFIG_RC_DEMO_SSID,
        .ssid_length = sizeof(CONFIG_RC_DEMO_SSID) - 1,
        .psk         = (const uint8_t*)CONFIG_RC_DEMO_PSK,
        .psk_length  = sizeof(CONFIG_RC_DEMO_PSK) - 1,
        .channel     = 6,
        .band        = WIFI_FREQ_BAND_2_4_GHZ,
        .security    = WIFI_SECURITY_TYPE_PSK,
    };

    return net_mgmt(NET_REQUEST_WIFI_AP_ENABLE, wifi_iface, &params, sizeof(params));
}

static void report_wifi(void)
{
    send_frame(eRcTypeStatus, eRcMsgWifiStatus, RC_TRANSPORT_WIFI,
               atomic_get(&ap_ready) ?
               "AP ready 192.168.4.1 TCP=4242 DHCP=server" :
               "AP down");
}

/* --------------------------------------------------------------------------
 * Commands received from STM32H7
 * -------------------------------------------------------------------------- */

static void command(const rc_frame_t* frame)
{
    switch(frame->messageId)
    {
        case eRcMsgPing:
            /* H7 heartbeat is diagnostic only; it never gates phone GPS. */
            send_frame(eRcTypeStatus, eRcMsgPong, RC_TRANSPORT_COMMON, NULL);
            break;

        case eRcMsgGetVersion:
            send_frame(eRcTypeStatus, eRcMsgGetVersion, RC_TRANSPORT_COMMON, "ESP bench LOC1 v1");
            break;

        case eRcMsgWifiGetConfig:
            send_frame(eRcTypeStatus, eRcMsgWifiGetConfig, RC_TRANSPORT_WIFI,
                       "SSID=" CONFIG_RC_DEMO_SSID
                       " IP=192.168.4.1 TCP=4242 UDP=4243");
            break;

        case eRcMsgGetStatus:
            report_wifi();
            send_frame(eRcTypeStatus, eRcMsgBleStatus, RC_TRANSPORT_BLE, "disabled for demo");
            break;

        case eRcMsgWifiStatus:
            report_wifi();
            break;

        case eRcMsgWifiStart:
        case eRcMsgStartAll:
            forwarding = true;

            if(!atomic_get(&ap_ready))
            {
                int rc = set_ap(true);

                if(rc != 0)
                {
                    char message[WIFI_EVENT_PAYLOAD_MAX];

                    snprintf(message, sizeof(message), "AP start request failed; rc=%d", rc);

                    send_frame(eRcTypeStatus, eRcMsgWifiApStartFailed,
                               RC_TRANSPORT_WIFI, message);
                }
            }
            break;

        case eRcMsgWifiStop:
        case eRcMsgStopAll:
            forwarding = false;

            if(set_ap(false) != 0)
            {
                send_frame(eRcTypeStatus, eRcMsgConnectionFailed,
                           RC_TRANSPORT_WIFI, "AP stop request failed");
            }
            break;

        default:
            send_frame(eRcTypeStatus, eRcMsgGetStatus, RC_TRANSPORT_COMMON,
                       "unsupported demo command");
            break;
    }
}

/* --------------------------------------------------------------------------
 * UART RX: STM32H7 commands
 *
 * This demo accepts zero-payload host commands. The sliding nine-byte window
 * resynchronizes after corrupt, partial or oversized input.
 * -------------------------------------------------------------------------- */

static void service_uart(void)
{
    if(!host_uart_ready)
    {
        return;
    }

    static uint8_t bytes[RC_FRAME_MIN_LEN];
    static size_t used;
    static int64_t last_byte;

    uint8_t byte;

    if(k_uptime_get() - last_byte > 100)
    {
        used = 0;
    }

    for(unsigned budget = 0; budget < 128 && uart_poll_in(host_uart, &byte) == 0; ++budget)
    {
        last_byte     = k_uptime_get();
        bytes[used++] = byte;

        if(used == sizeof(bytes))
        {
            rc_frame_t frame;

            if(rc_frame_decode(bytes, sizeof(bytes), &frame) == RC_OK &&
               frame.type == eRcTypeCmd && frame.flags == RC_FLAG_NONE &&
               frame.transport == RC_TRANSPORT_COMMON && frame.payloadLen == 0U)
            {
                command(&frame);
                used = 0;
            }
            else
            {
                memmove(bytes, bytes + 1, --used);
            }
        }
    }
}

/* --------------------------------------------------------------------------
 * Network initialization
 * -------------------------------------------------------------------------- */

static int network_init(void)
{
    wifi_iface = net_if_get_first_wifi();
    if(wifi_iface == NULL)
    {
        return -ENODEV;
    }

    net_mgmt_init_event_callback(&wifi_cb, wifi_event,
                                 NET_EVENT_WIFI_AP_ENABLE_RESULT |
                                 NET_EVENT_WIFI_AP_DISABLE_RESULT | NET_EVENT_WIFI_AP_STA_CONNECTED |
                                 NET_EVENT_WIFI_AP_STA_DISCONNECTED);
    net_mgmt_add_event_callback(&wifi_cb);

    struct net_in_addr addr;
    struct net_in_addr mask;

    if(net_addr_pton(NET_AF_INET, "192.168.4.1", &addr) != 0 ||
       net_addr_pton(NET_AF_INET, "255.255.255.0", &mask) != 0 ||
       net_addr_pton(NET_AF_INET, "192.168.4.10", &dhcp_pool_addr) != 0)
    {
        return -EINVAL;
    }

    if(net_if_ipv4_addr_add(wifi_iface, &addr, NET_ADDR_MANUAL, 0) == NULL ||
       !net_if_ipv4_set_netmask_by_addr(wifi_iface, &addr, &mask))
    {
        return -EINVAL;
    }

    /* Start the AP first. DHCP server starts after AP_ENABLE_RESULT. */
    return set_ap(true);
}

/*
 * ESP32 AP interfaces can report carrier/interface state transitions after
 * the AP enable request. Prepare carrier and start DHCP only after the AP
 * reports success. ICMP conflict probing is disabled in prj.conf for this
 * embedded AP use case; see README for the reason and configuration.
 */
static void service_dhcp_server(void)
{
    int64_t now = k_uptime_get();

    if(!atomic_get(&ap_ready))
    {
        if(dhcp_server_ready)
        {
            int rc = net_dhcpv4_server_stop(wifi_iface);
            printk("[DHCP] Server stopped (rc=%d)\n", rc);
            dhcp_server_ready    = false;
            reported_lease_count = 0U;
            memset(reported_lease_ips, 0, sizeof(reported_lease_ips));
        }
        return;
    }

    if(dhcp_server_ready || now < next_dhcp_attempt_ms)
    {
        return;
    }

    /* Give the Wi-Fi driver a short time to finish bringing up the AP. */
    k_sleep(K_MSEC(200));
    net_if_carrier_on(wifi_iface);

    for(int retry = 0; retry < 20 && !net_if_is_carrier_ok(wifi_iface); ++retry)
    {
        k_sleep(K_MSEC(100));
    }

    int rc = net_dhcpv4_server_start(wifi_iface, &dhcp_pool_addr);
    if(rc == 0)
    {
        dhcp_server_ready    = true;
        next_dhcp_attempt_ms = 0;
        printk("[DHCP] Server ready; pool starts at 192.168.4.10 (%d leases)\n",
               DHCP_TRACKED_LEASES);
    }
    else
    {
        next_dhcp_attempt_ms = k_uptime_get() + 2000;
        printk("[DHCP] Server start failed: %d; retrying\n", rc);
        queue_wifi_event(eRcMsgConnectionFailed,
                         "DHCP server start failed; retrying");
    }
}

/* Send the complete small TCP ACK; never use MSG_DONTWAIT for the ACK. */
static bool tcp_send_all(int fd, const char* data, size_t length)
{
    size_t sent = 0U;

    while(sent < length)
    {
        int rc = zsock_send(fd, data + sent, length - sent, 0);
        if(rc <= 0)
        {
            return false;
        }
        sent += (size_t)rc;
    }

    return true;
}

/* --------------------------------------------------------------------------
 * Main
 * -------------------------------------------------------------------------- */

int main(void)
{
    host_uart_ready = device_is_ready(host_uart);

    printk("RideCast ESP common firmware starting\n");
    if(host_uart_ready)
    {
        printk("[UART] UART1 ready at 921600 baud; H7 may be absent\n");
    }
    else
    {
        printk("[UART] UART1 not ready; continuing in Wi-Fi standalone mode\n");
    }

    int rc = network_init();

    if(rc != 0)
    {
        char message[WIFI_EVENT_PAYLOAD_MAX];

        snprintf(message, sizeof(message), "Network/AP initialization failed; rc=%d", rc);

        printk("RideCast: network setup failed: %d\n", rc);

        send_frame(eRcTypeStatus, eRcMsgWifiApStartFailed, RC_TRANSPORT_WIFI, message);
        return 0;
    }

    udp_mirror_init();

    int server = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    struct sockaddr_in address = {
        .sin_family      = AF_INET,
        .sin_port        = htons(DEMO_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    if(server < 0 || zsock_bind(server, (struct sockaddr*)&address, sizeof(address)) < 0 ||
       zsock_listen(server, 1) < 0)
    {
        int socket_error = errno;

        printk("RideCast: TCP setup failed errno=%d\n", socket_error);

        send_frame(eRcTypeStatus, eRcMsgConnectionFailed, RC_TRANSPORT_WIFI,
                   "TCP server setup failed");

        if(server >= 0)
        {
            zsock_close(server);
        }

        return 0;
    }

    printk("RideCast TCP receiver: 192.168.4.1:%d\n", DEMO_PORT);
    printk("RideCast host UART: 921600 baud\n");

    int client = -1;

    char line[RC_DEMO_LINE_MAX + 1];
    size_t used   = 0;
    bool overflow = false;

    int64_t last_input     = 0;
    int64_t last_forward   = -200;
    int64_t last_dhcp_scan = 0;

    while(true)
    {
        /* Receive commands from STM32H7. */
        service_uart();

        /* Forward queued Wi-Fi events to STM32H7 over UART. */
        service_wifi_event_queue();

        /* AP state drives DHCP lifecycle; client association is diagnostic only. */
        if(atomic_cas(&ap_changed, 1, 0))
        {
            service_dhcp_server();
            report_wifi();
        }
        else if(atomic_get(&ap_ready) && !dhcp_server_ready && k_uptime_get() >= next_dhcp_attempt_ms)
        {
            service_dhcp_server();
        }

        int64_t now = k_uptime_get();

        /* Report newly allocated DHCP client leases. */
        if(now - last_dhcp_scan >= DHCP_SCAN_PERIOD_MS)
        {
            poll_dhcp_leases();
            last_dhcp_scan = now;
        }

        /*
         * STM32H7 heartbeat, UART presence and AP station-count events do not
         * gate the Android TCP stream. The TCP socket and idle timeout decide
         * whether the phone session is alive.
         */
        if(client >= 0 && (!forwarding || !atomic_get(&ap_ready) ||
                           (now - last_input > CLIENT_TIMEOUT_MS)))
        {
            zsock_close(client);
            client = -1;

            send_frame(eRcTypeStatus, eRcMsgDisconnected, RC_TRANSPORT_WIFI,
                       "TCP client disconnected");

            used     = 0;
            overflow = false;
        }

        struct zsock_pollfd pollfd = {
            .fd     = (client >= 0) ? client : server,
            .events = ZSOCK_POLLIN,
        };

        if(zsock_poll(&pollfd, 1, 10) <= 0)
        {
            continue;
        }

        if(client < 0)
        {
            client = zsock_accept(server, NULL, NULL);

            if(client < 0)
            {
                continue;
            }

            if(!forwarding || !atomic_get(&ap_ready))
            {
                zsock_close(client);
                client = -1;
                continue;
            }

            used         = 0;
            overflow     = false;
            last_input   = now;
            last_forward = now - 200;

            send_frame(eRcTypeStatus, eRcMsgConnected, RC_TRANSPORT_WIFI, "TCP client connected");

            printk("[TCP] Client connected\n");
            continue;
        }

        char chunk[128];

        int received = zsock_recv(client, chunk, sizeof(chunk), ZSOCK_MSG_DONTWAIT);

        if(received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
        {
            continue;
        }

        if(received <= 0)
        {
            zsock_close(client);
            client = -1;

            send_frame(eRcTypeStatus, eRcMsgDisconnected, RC_TRANSPORT_WIFI,
                       "TCP client disconnected");

            printk("[TCP] Client disconnected\n");

            used     = 0;
            overflow = false;
            continue;
        }

        last_input = now;

        for(int i = 0; i < received; ++i)
        {
            if(chunk[i] == '\n')
            {
                if(!overflow && used > 0U && line[used - 1U] == '\r')
                {
                    --used;
                }

                bool valid = !overflow && rc_demo_location_valid((uint8_t*)line, used);
                bool forward_sample = valid && (now - last_forward >= 200);

                const char* reply = valid ? "OK\n" : "ERR invalid\n";
                if(valid)
                {
                    line[used] = '\0';
                }

                /*
                 * ACK every valid LOC1 sample to Android. The optional UART
                 * and UDP mirrors are serviced after the ACK and have their
                 * own rate limit. A missing H7 never causes a false ACK error.
                 */
                size_t reply_len = strlen(reply);
                if(!tcp_send_all(client, reply, reply_len))
                {
                    zsock_close(client);
                    client = -1;

                    send_frame(eRcTypeStatus, eRcMsgDisconnected,
                               RC_TRANSPORT_WIFI, "TCP response failed");
                    printk("[TCP] Response failed; client closed\n");

                    used     = 0;
                    overflow = false;
                    break;
                }

                if(forward_sample)
                {
                    send_frame(eRcTypeData, eRcMsgSendData, RC_TRANSPORT_WIFI, line);
                    udp_mirror_location(line);
                    last_forward = now;
                }

                used     = 0;
                overflow = false;
            }
            else if(used < RC_DEMO_LINE_MAX)
            {
                line[used++] = chunk[i];
            }
            else
            {
                overflow = true;
            }
        }
    }

    /* Not reached during normal operation. */
    zsock_close(server);
    return 0;
}
