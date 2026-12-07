#ifndef RC_ESP_BLE_H
#define RC_ESP_BLE_H
#include <stdint.h>
int rc_esp_ble_init(void);
void rc_esp_ble_report(void);
void rc_esp_ble_command(uint8_t id,uint16_t seq);
#endif
