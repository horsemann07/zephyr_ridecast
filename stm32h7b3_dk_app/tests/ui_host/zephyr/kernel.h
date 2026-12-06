#include <stdint.h>
extern int64_t fake_now;
static inline int64_t k_uptime_get(void){return fake_now;}
