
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
#ifdef CONFIG_RIDECAST_SIMULATION
#include "simulation.h"
#endif
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(host_main, LOG_LEVEL_DBG);

#define HOST_DISPLAY_NODE  DT_CHOSEN(zephyr_display)

#define HOST_UI_PERIOD_MS  100U
#define HOST_LOOP_DELAY_MS 10U

#if !DT_NODE_EXISTS(HOST_DISPLAY_NODE)
    #error "Board must define zephyr,display"
#endif

static const struct device* const host_display = DEVICE_DT_GET(HOST_DISPLAY_NODE);


int main(void)
{
    LOG_INF("RideCast H7 boot started");

    if(!device_is_ready(host_display))
    {
        LOG_ERR("Display device not ready");
        return 0;
    }

    LOG_INF("Display device ready");

    if(lv_display_get_default() == NULL)
    {
        LOG_ERR("LVGL display initialization failed");
        return 0;
    }

    LOG_INF("LVGL display ready");

    lvgl_lock();

    LOG_INF("Initializing dashboard");
    dashboard_init();
    LOG_INF("Dashboard initialized");

    lvgl_unlock();

    int rc = display_blanking_off(host_display);

    if(rc != 0)
    {
        LOG_ERR("Display blanking off failed: %d", rc);
    }
    else
    {
        LOG_INF("LCD enabled");
    }

#ifdef CONFIG_RIDECAST_SIMULATION
    lvgl_lock();
    simulation_init();
    lvgl_unlock();
    LOG_WRN("SIMULATION build: physical RideCast UART disabled");
#else
    rc = host_uart_init();

    if(rc != 0)
    {
        LOG_ERR("UART unavailable: %d", rc);
    }

#endif

    LOG_INF("RideCast H7 application started");

    uint32_t last_ui = k_uptime_get_32() - HOST_UI_PERIOD_MS;

    while(true)
    {
        /* UART processing: every 10 ms */
#ifndef CONFIG_RIDECAST_SIMULATION
        lvgl_lock();
        host_uart_process();
        lvgl_unlock();
#endif

        uint32_t now = k_uptime_get_32();

        /* Dashboard update: every 100 ms */
        if((uint32_t)(now - last_ui) >= HOST_UI_PERIOD_MS)
        {
            lvgl_lock();

#ifdef CONFIG_RIDECAST_SIMULATION
            simulation_tick();
#endif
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
