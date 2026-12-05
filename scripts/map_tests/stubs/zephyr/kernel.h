#ifndef TEST_ZEPHYR_KERNEL_H
#define TEST_ZEPHYR_KERNEL_H
#include <stdint.h>
#include <stdio.h>
#define __aligned(x) __attribute__((aligned(x)))
#define printk printf
extern int64_t test_now;
static inline int64_t k_uptime_get(void) { return test_now; }
#endif
