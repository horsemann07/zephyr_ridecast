#ifndef RC_FAVORITES_STORAGE_H
#define RC_FAVORITES_STORAGE_H
#include <stdint.h>
#include <stdbool.h>
struct info_favorite { char name[49],number[21]; };
#ifdef CONFIG_RIDECAST_FAVORITES_NVS
bool favorites_load(struct info_favorite *f,unsigned *count);
void favorites_save(const struct info_favorite *f,unsigned count);
#else
static inline bool favorites_load(struct info_favorite *f,unsigned *count){(void)f;(void)count;return false;}
static inline void favorites_save(const struct info_favorite *f,unsigned count){(void)f;(void)count;}
#endif
#endif
