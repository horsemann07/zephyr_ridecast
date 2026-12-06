/*
 * RideCast STM32H7 dashboard public interface.
 *
 * Keep this header beside dashboard.c (or in the matching public include
 * directory). The dashboard implementation uses the existing RideCast
 * protocol frame type; it does not define or modify the wire protocol.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef RIDECast_DASHBOARD_H
#define RIDECast_DASHBOARD_H

#include "rc_protocol.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /*
     * Create the 480x272 six-tab LVGL dashboard.
     *
     * Call once after the LVGL display and input devices have been initialized.
     */
    void dashboard_init(void);

    /*
     * Pass each fully decoded RideCast protocol frame to the dashboard.
     *
     * This function updates dashboard data/state. Call it from the normal
     * application context, not from a UART ISR.
     */
    void dashboard_receive(const rc_frame_t* frame);

    /*
     * Refresh dashboard widgets and stale-link/GPS state.
     *
     * Call periodically from the same thread/context that owns LVGL, typically
     * every 100 ms. Do not call concurrently with other LVGL operations.
     */
    void dashboard_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* RIDECast_DASHBOARD_H */
