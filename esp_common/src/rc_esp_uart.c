/*
 * RideCast ESP UART transport.
 * Independent UART heartbeat; network commands remain in main context.
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include "rc_protocol.h"
#include "rc_esp_config.h"
#include "rc_esp_uart.h"
#include "rc_esp_command.h"

#define HOST_NODE DT_ALIAS(ridecast_uart)
#define UART_STACK_SIZE 4096
#define UART_PRIORITY 2
#define UART_POLL_MS 1
#define COMMAND_QUEUE_LEN 16
#define STATUS_DRAIN_BUDGET 4

#if DT_NODE_HAS_STATUS(HOST_NODE, okay)
static const struct device *const host_uart = DEVICE_DT_GET(HOST_NODE);
#else
static const struct device *const host_uart = NULL;
#endif

struct queued_status_event {
    uint8_t message_id;
    uint8_t transport;
    char payload[RC_ESP_WIFI_EVENT_PAYLOAD_MAX];
};

/* Store raw bytes: rc_frame_t may reference the decoder's input buffer. */
struct queued_command {
    uint8_t bytes[RC_FRAME_MIN_LEN];
};

K_MSGQ_DEFINE(rc_esp_status_queue, sizeof(struct queued_status_event),
              RC_ESP_WIFI_EVENT_QUEUE_LEN, 4);
K_MSGQ_DEFINE(rc_esp_command_queue, sizeof(struct queued_command),
              COMMAND_QUEUE_LEN, 4);
K_MUTEX_DEFINE(uart_tx_lock);
K_THREAD_STACK_DEFINE(uart_stack, UART_STACK_SIZE);
static struct k_thread uart_thread;

static atomic_t uart_ready;
static atomic_t dropped_events;
static atomic_t dropped_commands;
static uint16_t tx_sequence;

/* Owned exclusively by the UART worker. */
static uint8_t command_bytes[RC_FRAME_MIN_LEN];
static size_t command_used;
static int64_t command_last_byte_ms;

static void uart_worker(void *p1, void *p2, void *p3);

int rc_esp_uart_init(void)
{
    /* Startup API: call once from main before network initialization. */
    if (atomic_get(&uart_ready)) {
        return 0;
    }
    if (host_uart == NULL || !device_is_ready(host_uart)) {
        printk("[UART] ridecast-uart unavailable; running standalone\n");
        return -ENODEV;
    }

    command_used = 0U;
    command_last_byte_ms = 0;
    tx_sequence = 0U;
    atomic_set(&uart_ready, 1);

    k_thread_create(&uart_thread, uart_stack,
                    K_THREAD_STACK_SIZEOF(uart_stack), uart_worker,
                    NULL, NULL, NULL, UART_PRIORITY, 0, K_NO_WAIT);
#if defined(CONFIG_THREAD_NAME)
    (void)k_thread_name_set(&uart_thread, "ridecast_uart");
#endif
    printk("[UART] RideCast ready; independent heartbeat started\n");
    return 0;
}

bool rc_esp_uart_is_ready(void)
{
    return atomic_get(&uart_ready) != 0;
}

void rc_esp_uart_send_frame(uint8_t type, uint8_t message_id,
                            uint8_t transport, const char *payload)
{
    if (!rc_esp_uart_is_ready()) {
        return;
    }
    /* Polling TX and mutex require thread context. Use queue_status in ISR. */
    if (k_is_in_isr()) {
        printk("[UART] direct TX from ISR rejected\n");
        return;
    }

    uint8_t bytes[RC_FRAME_MIN_LEN + RC_ESP_UART_TX_PAYLOAD_MAX];
    size_t payload_len = (payload == NULL) ? 0U : strlen(payload);
    if (payload_len > RC_ESP_UART_TX_PAYLOAD_MAX) {
        printk("[UART] Payload too long; dropped (%u bytes)\n",
               (unsigned int)payload_len);
        return;
    }

    /* Serialize sequence assignment and the entire wire frame. */
    k_mutex_lock(&uart_tx_lock, K_FOREVER);
    bytes[0] = rc_make_header(RC_PROTOCOL_VERSION, type, RC_FLAG_NONE);
    bytes[1] = message_id;
    bytes[2] = transport;
    rc_write_u16(bytes + 3, ++tx_sequence);
    rc_write_u16(bytes + 5, (uint16_t)payload_len);
    if (payload_len > 0U) {
        memcpy(bytes + RC_FRAME_FIXED_LEN, payload, payload_len);
    }
    rc_write_u16(bytes + RC_FRAME_FIXED_LEN + payload_len,
                 rc_crc16(bytes, (uint16_t)(RC_FRAME_FIXED_LEN + payload_len)));
    for (size_t i = 0U; i < RC_FRAME_MIN_LEN + payload_len; ++i) {
        uart_poll_out(host_uart, bytes[i]);
    }
    k_mutex_unlock(&uart_tx_lock);
}

void rc_esp_uart_queue_status(uint8_t message_id, uint8_t transport,
                              const char *payload)
{
    if (!rc_esp_uart_is_ready()) {
        return;
    }
    struct queued_status_event event = {
        .message_id = message_id,
        .transport = transport,
    };
    if (payload != NULL) {
        snprintf(event.payload, sizeof(event.payload), "%s", payload);
    }
    if (k_msgq_put(&rc_esp_status_queue, &event, K_NO_WAIT) != 0) {
        struct queued_status_event discarded;
        if (k_msgq_get(&rc_esp_status_queue, &discarded, K_NO_WAIT) == 0) {
            atomic_inc(&dropped_events);
        }
        if (k_msgq_put(&rc_esp_status_queue, &event, K_NO_WAIT) != 0) {
            atomic_inc(&dropped_events);
        }
        printk("[UART] status queue overflow; dropped total=%u\n",
               (unsigned int)rc_esp_uart_dropped_event_count());
    }
}

uint32_t rc_esp_uart_dropped_event_count(void)
{
    return (uint32_t)atomic_get(&dropped_events);
}

static bool decode_command(uint8_t *bytes, rc_frame_t *frame)
{
    return rc_frame_decode(bytes, RC_FRAME_MIN_LEN, frame) == RC_OK &&
           frame->type == eRcTypeCmd && frame->flags == RC_FLAG_NONE &&
           frame->transport == RC_TRANSPORT_COMMON && frame->payloadLen == 0U;
}

static void service_command_rx(void)
{
    if (command_used > 0U &&
        k_uptime_get() - command_last_byte_ms > RC_ESP_UART_PARTIAL_TIMEOUT_MS) {
        command_used = 0U;
    }
    for (unsigned int budget = 0U; budget < RC_ESP_UART_RX_BUDGET; ++budget) {
        uint8_t byte;
        if (uart_poll_in(host_uart, &byte) != 0) {
            break;
        }
        command_last_byte_ms = k_uptime_get();
        command_bytes[command_used++] = byte;
        if (command_used != sizeof(command_bytes)) {
            continue;
        }
        rc_frame_t frame;
        if (!decode_command(command_bytes, &frame)) {
            memmove(command_bytes, command_bytes + 1, --command_used);
            continue;
        }
        command_used = 0U;
        if (frame.messageId == eRcMsgPing) {
            /* Local heartbeat: never call Wi-Fi, BLE or TCP code. */
            rc_esp_uart_send_frame(eRcTypeStatus, eRcMsgPong,
                                   RC_TRANSPORT_COMMON, NULL);
            printk("[UART RX] PING | [UART TX] PONG\n");
        } else {
            struct queued_command cmd;
            memcpy(cmd.bytes, command_bytes, sizeof(cmd.bytes));
            if (k_msgq_put(&rc_esp_command_queue, &cmd, K_NO_WAIT) != 0) {
                atomic_inc(&dropped_commands);
                printk("[UART] command queue full; dropped total=%u\n",
                       (unsigned int)atomic_get(&dropped_commands));
            }
        }
    }
}

static void service_queued_events(void)
{
    struct queued_status_event event;
    for (unsigned int i = 0U; i < STATUS_DRAIN_BUDGET; ++i) {
        if (k_msgq_get(&rc_esp_status_queue, &event, K_NO_WAIT) != 0) {
            break;
        }
        rc_esp_uart_send_frame(eRcTypeStatus, event.message_id,
                              event.transport, event.payload);
    }
}

static void uart_worker(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);
    while (true) {
        service_command_rx();
        service_queued_events();
        k_msleep(UART_POLL_MS);
    }
}

/* Keep existing main-loop call. Only non-heartbeat commands run here,
 * preserving the existing command handler's network/main context.
 * Do not call from multiple threads.
 */
void rc_esp_uart_service(void)
{
    if (!rc_esp_uart_is_ready()) {
        return;
    }
    struct queued_command cmd;
    for (unsigned int i = 0U; i < COMMAND_QUEUE_LEN; ++i) {
        if (k_msgq_get(&rc_esp_command_queue, &cmd, K_NO_WAIT) != 0) {
            break;
        }
        rc_frame_t frame;
        if (decode_command(cmd.bytes, &frame)) {
            printk("[UART RX] CMD=0x%02X\n", (unsigned int)frame.messageId);
            rc_esp_command_handle(&frame);
        }
    }
}
