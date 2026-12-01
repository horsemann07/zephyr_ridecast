/* RideCast STM32 host: UART4 protocol ingress + LCD status demo.
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/ring_buffer.h>
#include <lvgl.h>
#include <lvgl_zephyr.h>

#include "rc_protocol.h"
#include "dashboard.h"

#define HOST_UART_NODE       DT_ALIAS(ridecast_uart)
#define HOST_DISPLAY_NODE    DT_CHOSEN(zephyr_display)
#define HOST_RX_RING_SIZE    8192U
#define HOST_PING_PERIOD_MS  2000U
#define HOST_UI_PERIOD_MS    100U

#if !DT_NODE_EXISTS(HOST_UART_NODE)
#error "app.overlay must define the ridecast-uart alias"
#endif
#if !DT_NODE_EXISTS(HOST_DISPLAY_NODE)
#error "This board needs a zephyr,display chosen node"
#endif

static const struct device *const host_uart = DEVICE_DT_GET(HOST_UART_NODE);
static const struct device *const host_display = DEVICE_DT_GET(HOST_DISPLAY_NODE);
RING_BUF_DECLARE(host_rx_ring, HOST_RX_RING_SIZE);

static atomic_t host_rx_dropped;
static uint8_t host_frame_bytes[RC_FRAME_MAX_LEN];
static size_t host_frame_used;
static uint16_t host_tx_seq;

static bool host_config_requested;
static int64_t host_last_pong;


static void host_uart_isr(const struct device *dev, void *user_data);


static void host_uart_send_command(uint8_t message_id);
static void host_uart_receive_byte(uint8_t byte);
static void host_handle_frame(const rc_frame_t *frame);



int main(void)
{
    if (!device_is_ready(host_display) || !device_is_ready(host_uart)) {
        printk("RideCast: display or UART4 is not ready\n");
        return 0;
    }

    lvgl_lock();
    dashboard_init();
    lvgl_unlock();
    (void)display_blanking_off(host_display);

    int rc = uart_irq_callback_user_data_set(host_uart, host_uart_isr, NULL);
    if (rc != 0) {
        printk("RideCast: UART4 callback failed: %d\n", rc);
        return 0;
    }
    uart_irq_rx_enable(host_uart);
    printk("RideCast STM32 host ready (UART4, 921600 baud)\n");

    uint32_t last_ping = k_uptime_get_32() - HOST_PING_PERIOD_MS;
    uint32_t last_ui = k_uptime_get_32() - HOST_UI_PERIOD_MS;
    atomic_val_t last_dropped = 0;

    while (true) {
        uint8_t byte;
        atomic_val_t dropped = atomic_get(&host_rx_dropped);
        if (dropped != last_dropped) {
            host_frame_used = 0U;  /* Incomplete frame is no longer trustworthy. */
            last_dropped = dropped;
        }
        while (ring_buf_get(&host_rx_ring, &byte, 1U) == 1U) {
            host_uart_receive_byte(byte);
        }

        uint32_t now = k_uptime_get_32();
        if (host_config_requested && k_uptime_get() - host_last_pong >= 6000) {
            host_config_requested = false;
        }
        if ((uint32_t)(now - last_ping) >= HOST_PING_PERIOD_MS) {
            host_uart_send_command(eRcMsgPing);
            last_ping = now;
        }
        if ((uint32_t)(now - last_ui) >= HOST_UI_PERIOD_MS) {
            lvgl_lock();
            dashboard_tick();
            lvgl_unlock();
            last_ui = now;
        }
        #ifndef CONFIG_LV_Z_RUN_LVGL_ON_WORKQUEUE
        lvgl_lock();
        lv_timer_handler();
        lvgl_unlock();
        #endif
        k_msleep(10);
    }
}

static void host_uart_isr(const struct device *dev, void *user_data)
{
    ARG_UNUSED(user_data);

    uart_irq_update(dev);

    while (uart_irq_rx_ready(dev)) {
        uint8_t chunk[64];
        int count = uart_fifo_read(dev, chunk, sizeof(chunk));

        if (count <= 0) {
            break;
        }

        uint32_t written = ring_buf_put(&host_rx_ring, chunk, (uint32_t)count);

        if (written < (uint32_t)count) {
            atomic_add(&host_rx_dropped,
                       (atomic_val_t)((uint32_t)count - written));
        }
    }
}

static void host_uart_send_command(uint8_t message_id)
{
    uint8_t bytes[RC_FRAME_MIN_LEN];
    uint16_t size = rc_encode_simple(bytes, sizeof(bytes), eRcTypeCmd,
                                     RC_FLAG_NONE, message_id,
                                     RC_TRANSPORT_COMMON, ++host_tx_seq);
    for (uint16_t i = 0U; i < size; ++i) {
        uart_poll_out(host_uart, bytes[i]);
    }
}

/* Complete-frame reconstruction over a byte-stream (no new wire framing). */
static void host_uart_receive_byte(uint8_t byte)
{
    if (host_frame_used >= sizeof(host_frame_bytes)) {
        host_frame_used = 0U;
    }
    host_frame_bytes[host_frame_used++] = byte;

    while (host_frame_used >= RC_FRAME_FIXED_LEN) {
        if (rc_get_version(host_frame_bytes[0]) != RC_PROTOCOL_VERSION ||
            rc_get_flags(host_frame_bytes[0]) != RC_FLAG_NONE) {
            memmove(host_frame_bytes, host_frame_bytes + 1, --host_frame_used);
            continue;
        }

        uint16_t payload_len = rc_read_u16(&host_frame_bytes[5]);
        uint16_t frame_len = rc_get_frame_length(payload_len);
        if (frame_len == 0U) {
            memmove(host_frame_bytes, host_frame_bytes + 1, --host_frame_used);
            continue;
        }
        if (host_frame_used < frame_len) {
            return;
        }

        rc_frame_t frame;
        if (rc_frame_decode(host_frame_bytes, frame_len, &frame) == RC_OK) {
            host_handle_frame(&frame);
            host_frame_used = 0U;
            return;
        }
        memmove(host_frame_bytes, host_frame_bytes + 1, --host_frame_used);
    }
}

static void host_handle_frame(const rc_frame_t *frame)
{
    dashboard_receive(frame);
    if (frame->type == eRcTypeStatus && frame->messageId == eRcMsgPong) {
        host_last_pong = k_uptime_get();
        if (!host_config_requested) {
            host_uart_send_command(eRcMsgWifiGetConfig);
            host_uart_send_command(eRcMsgGetStatus);
            host_config_requested = true;
        }
    }
}
