/* SPDX-License-Identifier: MIT */
#ifndef RIDECast_HOST_MAP_H_INCLUDED
#define RIDECast_HOST_MAP_H_INCLUDED
#include <stdbool.h>
#include <lvgl.h>
#include <lvgl_private.h>
#include "rc_protocol.h"
/* 436x218 content panel: preserve the entire 480x272 JPEG at 384x218. */
#define HOST_MAP_X 26
#define HOST_MAP_Y 0
#define HOST_MAP_W 384U
#define HOST_MAP_H 218U
void host_map_init(lv_obj_t *parent);
bool host_map_receive(const rc_frame_t *frame);
void host_map_tick(void);
bool host_map_visible(void);
void host_map_abort(void);
bool host_map_geographic(void);
unsigned host_map_count(void);
const char *host_map_status(void);
bool host_map_position(int32_t lat, int32_t lon, bool fresh, int32_t *x, int32_t *y);
#endif
