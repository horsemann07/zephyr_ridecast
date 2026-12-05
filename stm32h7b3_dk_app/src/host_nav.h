#ifndef HOST_NAV_H
#define HOST_NAV_H
#include <stdbool.h>
#include <lvgl.h>
#include "rc_protocol.h"
void host_nav_init(lv_obj_t *map_parent, lv_obj_t *top);
bool host_nav_receive(const rc_frame_t *frame);
void host_nav_tick(bool gps_fresh);
bool host_nav_debug(void);
#endif
