#ifndef RIDECAST_DASHBOARD_H
#define RIDECAST_DASHBOARD_H
#include "rc_protocol.h"
/* Called by the main thread. init/tick require the LVGL lock. */
void dashboard_init(void);
void dashboard_receive(const rc_frame_t *frame);
void dashboard_tick(void);
#endif
