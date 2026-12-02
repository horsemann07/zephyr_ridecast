
/*
 * RideCast STM32H7 application entry point.
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/display.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include "dashboard.h"
#include "host_uart.h"

#define HOST_DISPLAY_NODE DT_CHOSEN(zephyr_display)

#define HOST_UI_PERIOD_MS 100U
#define HOST_LOOP_DELAY_MS 10U

#if !DT_NODE_EXISTS(HOST_DISPLAY_NODE)
#error "Board must define zephyr,display"
#endif

static const struct device *const host_display =
    DEVICE_DT_GET(HOST_DISPLAY_NODE);


int main(void)
{
    /* Initialize display */
    if (!device_is_ready(host_display)) {
        printk("RideCast: Display not ready\n");
        return 0;
    }

    /* Initialize dashboard */
    lvgl_lock();
    dashboard_init();
    lvgl_unlock();

    display_blanking_off(host_display);

    /* Initialize UART communication */
    int rc = host_uart_init();

    if (rc != 0) {
        printk("RideCast: UART unavailable: %d\n", rc);
    }

    printk("RideCast STM32H7 application started\n");

    uint32_t last_ui =
        k_uptime_get_32() - HOST_UI_PERIOD_MS;

    while (true) {

        /* UART processing: every 10 ms */
        host_uart_process();

        uint32_t now = k_uptime_get_32();

        /* Dashboard update: every 100 ms */
        if ((uint32_t)(now - last_ui) >=
                HOST_UI_PERIOD_MS) {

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

        k_msleep(HOST_LOOP_DELAY_MS);
    }

    return 0;
}
