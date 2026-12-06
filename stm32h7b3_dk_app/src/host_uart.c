
/*
 * RideCast STM32H7 UART4 communication module.
 * SPDX-License-Identifier: MIT
 */

#include <string.h>
#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/ring_buffer.h>

#include "rc_protocol.h"
#include "dashboard.h"
#include "host_nav.h"
#include "host_uart.h"
#include "host_map.h"

#define HOST_UART_NODE       DT_ALIAS(ridecast_uart)
#define HOST_RX_RING_SIZE    8192U
#define HOST_PING_PERIOD_MS  2000U
/* All current ESP data/status frames use its 124-byte TX limit. */
#define HOST_RX_PAYLOAD_LIMIT 124U

#if !DT_NODE_EXISTS(HOST_UART_NODE)
#error "app.overlay must define ridecast-uart alias"
#endif

static const struct device *const host_uart =
    DEVICE_DT_GET(HOST_UART_NODE);

RING_BUF_DECLARE(host_rx_ring, HOST_RX_RING_SIZE);

static atomic_t host_rx_dropped;

static uint8_t host_frame_bytes[RC_FRAME_MAX_LEN];
static size_t host_frame_used;
static int64_t host_partial_ms;

static uint16_t host_tx_seq;

static bool host_uart_ready;
static bool host_config_requested;

static int64_t host_last_pong;
static uint32_t host_last_ping;

/* Internal functions */
static void host_uart_isr(const struct device *dev, void *user_data);
static void host_uart_send_command(uint8_t message_id);
static void host_uart_receive_byte(uint8_t byte);
static void host_handle_frame(const rc_frame_t *frame);


/* --------------------------------------------------------- */
/* Initialize UART4                                         */
/* --------------------------------------------------------- */

int host_uart_init(void)
{
    if (!device_is_ready(host_uart)) {
        printk("RideCast: UART4 device not ready\n");
        return -ENODEV;
    }

    int rc = uart_irq_callback_user_data_set(
        host_uart, host_uart_isr, NULL);

    if (rc != 0) {
        printk("RideCast: UART callback failed: %d\n", rc);
        return rc;
    }

    uart_irq_rx_enable(host_uart);

    host_frame_used = 0U;
    host_tx_seq = 0U;
    host_config_requested = false;
    host_last_pong = 0;

    host_last_ping =
        k_uptime_get_32() - HOST_PING_PERIOD_MS;

    host_uart_ready = true;

    printk("RideCast: UART4 initialized at 921600 baud\n");

    return 0;
}


/* --------------------------------------------------------- */
/* UART interrupt - receive bytes only                       */
/* --------------------------------------------------------- */

static void host_uart_isr(
    const struct device *dev,
    void *user_data)
{
    ARG_UNUSED(user_data);

    uart_irq_update(dev);

    while (uart_irq_rx_ready(dev)) {

        uint8_t chunk[64];

        int count = uart_fifo_read(
            dev, chunk, sizeof(chunk));

        if (count <= 0) {
            break;
        }

        uint32_t written = ring_buf_put(
            &host_rx_ring,
            chunk,
            (uint32_t)count);

        if (written < (uint32_t)count) {

            atomic_add(
                &host_rx_dropped,
                (atomic_val_t)(
                    (uint32_t)count - written));
        }
    }
}


/* --------------------------------------------------------- */
/* Send RideCast protocol command                            */
/* --------------------------------------------------------- */

static void host_uart_send_command(uint8_t message_id)
{
    uint8_t bytes[RC_FRAME_MIN_LEN];

    uint16_t size = rc_encode_simple(
        bytes,
        sizeof(bytes),
        eRcTypeCmd,
        RC_FLAG_NONE,
        message_id,
        RC_TRANSPORT_COMMON,
        ++host_tx_seq);

    if (size == 0U || size > sizeof(bytes)) {
        printk("RideCast: command encoding failed\n");
        return;
    }

    for (uint16_t i = 0U; i < size; i++) {
        uart_poll_out(host_uart, bytes[i]);
    }
}


uint16_t host_uart_info_send(uint8_t id, uint16_t token) {
#ifdef CONFIG_RIDECAST_SIMULATION
    (void)id; (void)token; return 0;
#else
    if(!host_uart_ready) return 0;
    uint8_t bytes[RC_FRAME_MIN_LEN]; uint16_t seq=token ? token : ++host_tx_seq;
    if(!seq) seq=++host_tx_seq;
    uint16_t n=rc_encode_simple(bytes,sizeof(bytes),eRcTypeCmd,RC_FLAG_NONE,id,RC_TRANSPORT_COMMON,seq);
    for(uint16_t i=0;i<n;i++) uart_poll_out(host_uart,bytes[i]);
    return seq;
#endif
}
uint16_t host_uart_info_command(uint8_t id) { return host_uart_info_send(id,0); }

/* --------------------------------------------------------- */
/* Receive and reconstruct protocol frames                   */
/* --------------------------------------------------------- */

void host_uart_map_ack(uint16_t sequence)
{
#ifdef CONFIG_RIDECAST_SIMULATION
    (void)sequence;
    return; /* Offline simulation has no physical sender. */
#endif
    uint8_t bytes[RC_FRAME_MIN_LEN];
    uint16_t n=rc_encode_simple(bytes,sizeof(bytes),eRcTypeCmd,RC_FLAG_NONE,
                               eRcMsgMapAck,RC_TRANSPORT_COMMON,sequence);
    for(uint16_t i=0;i<n;i++) uart_poll_out(host_uart,bytes[i]);
}

static void host_uart_receive_byte(uint8_t byte)
{
    host_partial_ms=k_uptime_get();
    if (host_frame_used >= sizeof(host_frame_bytes)) {
        host_frame_used = 0U;
    }

    host_frame_bytes[host_frame_used++] = byte;

    while (host_frame_used >= RC_FRAME_FIXED_LEN) {

        if (rc_get_version(host_frame_bytes[0]) !=
                RC_PROTOCOL_VERSION ||
            rc_get_flags(host_frame_bytes[0]) !=
                RC_FLAG_NONE) {

            memmove(
                host_frame_bytes,
                host_frame_bytes + 1,
                --host_frame_used);

            continue;
        }

        uint16_t payload_len =
            rc_read_u16(&host_frame_bytes[5]);

        uint16_t frame_len =
            rc_get_frame_length(payload_len);

        if (payload_len > HOST_RX_PAYLOAD_LIMIT || frame_len == 0U ||
            frame_len > sizeof(host_frame_bytes)) {

            memmove(
                host_frame_bytes,
                host_frame_bytes + 1,
                --host_frame_used);

            continue;
        }

        if (host_frame_used < frame_len) {
            return;
        }

        rc_frame_t frame;

        if (rc_frame_decode(
                host_frame_bytes,
                frame_len,
                &frame) == RC_OK) {

            host_handle_frame(&frame);

            host_frame_used -= frame_len;
            if(host_frame_used) memmove(host_frame_bytes,host_frame_bytes+frame_len,host_frame_used);
            continue;
        }

        memmove(
            host_frame_bytes,
            host_frame_bytes + 1,
            --host_frame_used);
    }
}


/* --------------------------------------------------------- */
/* Handle decoded frames                                     */
/* --------------------------------------------------------- */

static void host_handle_frame(const rc_frame_t *frame)
{
    if(host_map_receive(frame)) return;
    /* Dashboard owns GPS and connection-state interpretation. */
    if (host_nav_receive(frame)) return;
    dashboard_receive(frame);

    /* ESP32 heartbeat response */
    if (frame->type == eRcTypeStatus &&
        frame->messageId == eRcMsgPong) {

        host_last_pong = k_uptime_get();

        if (!host_config_requested) {

            printk("RideCast: ESP32 heartbeat received\n");

            host_uart_send_command(eRcMsgWifiGetConfig);
            host_uart_send_command(eRcMsgGetStatus);

            host_config_requested = true;
        }
    }
}


/* --------------------------------------------------------- */
/* Main-context UART processing                              */
/* Call every 10 ms from main.c                              */
/* --------------------------------------------------------- */

void host_uart_process(void)
{
    if (!host_uart_ready) {
        return;
    }

    uint8_t byte;

    static atomic_val_t last_dropped;

    atomic_val_t dropped =
        atomic_get(&host_rx_dropped);

    if (dropped != last_dropped) {

        printk("RideCast: UART RX overflow detected\n");

        /* Discard incomplete frame after byte loss. */
        host_frame_used = 0U;
        host_map_abort();

        last_dropped = dropped;
    }

    if(host_frame_used && k_uptime_get()-host_partial_ms>100) host_frame_used=0;

    /* Process all available bytes outside the ISR. */
    while (ring_buf_get(&host_rx_ring, &byte, 1U) == 1U) {
        host_uart_receive_byte(byte);
    }

    uint32_t now = k_uptime_get_32();

    /* Retry status/config request if heartbeat is lost. */
    if (host_config_requested &&
        (k_uptime_get() - host_last_pong) >= 6000) {

        host_config_requested = false;

        printk("RideCast: ESP32 heartbeat timeout\n");
    }

    /* Periodic heartbeat */
    if ((uint32_t)(now - host_last_ping) >=
            HOST_PING_PERIOD_MS) {

        host_uart_send_command(eRcMsgPing);

        host_last_ping = now;
    }
}
