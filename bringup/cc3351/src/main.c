/* SPDX-License-Identifier: Apache-2.0 */
/* Phase 3.2.1: build-only integration test. No CC3351 GPIO or SPI traffic. */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(cc3351_port_smoke, LOG_LEVEL_INF);

int main(void)
{
    LOG_INF("CC3351 Zephyr 4.5 port module configured; hardware access disabled");
    return 0;
}
