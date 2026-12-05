/* NAV1 ASCII telemetry, sent on the existing GPS TCP stream. MIT. */
#ifndef RC_NAV_PROTOCOL_H
#define RC_NAV_PROTOCOL_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#define RC_NAV_MSG 0x45U
#define RC_NAV_MAX 96U
/* NAV1,state,maneuver,next_m,remaining_m,remaining_s
 * state: 0 idle, 1 preview, 2 active, 3 rerouting, 4 arrived, 5 unavailable
 * maneuver: 0 none, 1 straight, 2 left, 3 right, 4 U-turn, 5 roundabout,
 * 6 keep left, 7 keep right, 8 arrive, 9 merge, 10 exit. */
struct rc_nav { uint32_t state, turn, next_m, remaining_m, remaining_s; };
static inline bool rc_nav_parse(const uint8_t *p, size_t n, struct rc_nav *out) {
    if (!p || !out || n < 14 || n > RC_NAV_MAX || memcmp(p,"NAV1,",5)) return false;
    uint32_t vals[5]={0}; size_t j=5;
    for (size_t i=0;i<5;i++) {
        size_t start=j;
        while(j<n && p[j]>='0' && p[j]<='9') {
            uint32_t d=(uint32_t)(p[j++]-'0');
            if(vals[i]>(100000000U-d)/10U) return false;
            vals[i]=vals[i]*10U+d;
        }
        if(j==start || (i<4 && (j>=n || p[j++]!=','))) return false;
    }
    if(j!=n || vals[0]>5 || vals[1]>10 || vals[2]>vals[3]+100U || vals[4]>604800U) return false;
    *out=(struct rc_nav){vals[0],vals[1],vals[2],vals[3],vals[4]}; return true;
}
#endif
