/*
 * RideCast ESP DHCPv4 server manager.
 * DHCP startup and retry are non-blocking; no sleeps in the main loop.
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/dhcpv4_server.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_if.h>

#include "rc_protocol.h"
#include "rc_esp_config.h"
#include "rc_esp_uart.h"
#include "rc_esp_wifi.h"
#include "rc_esp_dhcp.h"

struct lease_scan {
    char ip[RC_ESP_DHCP_TRACKED_LEASES][16];
    size_t count;
};

static struct net_if *dhcp_interface;
static struct net_in_addr pool_start;

static bool server_ready;
static bool carrier_requested;
static int64_t next_start_attempt_ms;
static int64_t next_lease_scan_ms;

static char active_lease_ips[RC_ESP_DHCP_TRACKED_LEASES][16];
static size_t active_lease_count;

static bool ip_in_list(const char *ip,
                       char list[][16],
                       size_t count)
{
    for (size_t i = 0U; i < count; ++i) {
        if (strcmp(ip, list[i]) == 0) {
            return true;
        }
    }
    return false;
}

static void lease_scan_callback(struct net_if *iface,
                                struct dhcpv4_addr_slot *lease,
                                void *user_data)
{
    ARG_UNUSED(iface);

    struct lease_scan *scan = user_data;

    if (lease == NULL ||
        lease->state != DHCPV4_SERVER_ADDR_ALLOCATED ||
        scan->count >= RC_ESP_DHCP_TRACKED_LEASES) {
        return;
    }

    char ip[16];
    if (net_addr_ntop(NET_AF_INET, &lease->addr,
                      ip, sizeof(ip)) == NULL) {
        return;
    }

    if (!ip_in_list(ip, active_lease_ips, active_lease_count)) {
        char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
        snprintf(message, sizeof(message), "Client IP=%s", ip);
        rc_esp_uart_queue_status(
            eRcMsgWifiDhcpAssigned, RC_TRANSPORT_WIFI, message);
        printk("[DHCP] Lease assigned: %s\n", ip);
    }

    snprintf(scan->ip[scan->count],
             sizeof(scan->ip[scan->count]), "%s", ip);
    scan->count++;
}

static void scan_leases(void)
{
    struct lease_scan scan = { 0 };

    if (!server_ready || dhcp_interface == NULL) {
        return;
    }

    int rc = net_dhcpv4_server_foreach_lease(
        dhcp_interface, lease_scan_callback, &scan);

    if (rc != 0) {
        printk("[DHCP] Lease scan failed: %d\n", rc);
        return;
    }

    memset(active_lease_ips, 0, sizeof(active_lease_ips));
    memcpy(active_lease_ips, scan.ip, sizeof(active_lease_ips));
    active_lease_count = scan.count;
}

int rc_esp_dhcp_init(struct net_if *iface)
{
    if (iface == NULL) {
        return -ENODEV;
    }

    dhcp_interface = iface;

    if (net_addr_pton(NET_AF_INET,
                      CONFIG_RC_ESP_DHCP_POOL_START,
                      &pool_start) != 0) {
        return -EINVAL;
    }

    server_ready = false;
    carrier_requested = false;
    next_start_attempt_ms = 0;
    next_lease_scan_ms = 0;
    active_lease_count = 0U;
    memset(active_lease_ips, 0, sizeof(active_lease_ips));

    return 0;
}

bool rc_esp_dhcp_is_ready(void)
{
    return server_ready;
}

void rc_esp_dhcp_service(void)
{
    if (dhcp_interface == NULL) {
        return;
    }

    int64_t now = k_uptime_get();

    if (!rc_esp_wifi_ap_is_ready()) {
        if (server_ready) {
            int rc = net_dhcpv4_server_stop(dhcp_interface);
            printk("[DHCP] Server stopped rc=%d\n", rc);
        }

        server_ready = false;
        carrier_requested = false;
        active_lease_count = 0U;
        memset(active_lease_ips, 0, sizeof(active_lease_ips));
        return;
    }

    if (!server_ready) {
        if (now < next_start_attempt_ms) {
            return;
        }

        if (!carrier_requested) {
            net_if_carrier_on(dhcp_interface);
            carrier_requested = true;
            next_start_attempt_ms = now + 100;
            return;
        }

        if (!net_if_is_carrier_ok(dhcp_interface)) {
            next_start_attempt_ms = now + 100;
            return;
        }

        int rc = net_dhcpv4_server_start(dhcp_interface, &pool_start);
        if (rc == 0) {
            server_ready = true;
            next_lease_scan_ms = now;
            printk("[DHCP] Server ready; pool starts at %s\n",
                   CONFIG_RC_ESP_DHCP_POOL_START);
        } else {
            carrier_requested = false;
            next_start_attempt_ms =
                now + CONFIG_RC_ESP_DHCP_RETRY_MS;
            printk("[DHCP] Start failed: %d; retry scheduled\n", rc);
            rc_esp_uart_queue_status(
                eRcMsgConnectionFailed, RC_TRANSPORT_WIFI,
                "DHCP server start failed; retrying");
        }
        return;
    }

    if (now >= next_lease_scan_ms) {
        scan_leases();
        next_lease_scan_ms =
            now + CONFIG_RC_ESP_DHCP_SCAN_PERIOD_MS;
    }
}

void rc_esp_dhcp_report_status(void)
{
    for (size_t i = 0U; i < active_lease_count; ++i) {
        char message[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
        snprintf(message, sizeof(message),
                 "Client IP=%s", active_lease_ips[i]);

        rc_esp_uart_send_frame(eRcTypeStatus,
                               eRcMsgWifiDhcpAssigned,
                               RC_TRANSPORT_WIFI,
                               message);
    }
}
