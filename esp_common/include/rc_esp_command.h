/*
 * RideCast STM32H7 command dispatcher.
 * SPDX-License-Identifier: MIT
 */
#ifndef RIDecast_ESP_COMMAND_H
#define RIDecast_ESP_COMMAND_H

#include "rc_protocol.h"

void rc_esp_command_handle(const rc_frame_t *frame);

#endif /* RIDecast_ESP_COMMAND_H */
