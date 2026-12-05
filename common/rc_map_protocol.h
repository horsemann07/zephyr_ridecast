/* RideCast v1.2 map transport (RCM1 + RCM2), independent of LOC1. SPDX-License-Identifier: MIT */
#ifndef RC_MAP_PROTOCOL_H
#define RC_MAP_PROTOCOL_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "rc_protocol.h"

/* TCP: RCM1 + width u16 BE + height u16 BE + JPEG length u32 BE + CRC32 u32 BE. */
#define RC_MAP_PORT 4244U
#define RC_MAP_WIDTH 480U
#define RC_MAP_HEIGHT 272U
#define RC_MAP_MAX_BYTES (48U * 1024U)
#define RC_MAP_HEADER_BYTES 16U
#define RC_MAP_GEO_HEADER_BYTES 32U
#define RC_MAP_GEO_BEGIN_BYTES (2U + RC_MAP_GEO_HEADER_BYTES)
/* UART map frames stay within the existing ESP's 124-byte payload cap. */
#define RC_MAP_CHUNK_HEADER 7U /* id u16, offset u32, credit requested u8 */
#define RC_MAP_CHUNK_BYTES 112U
#define RC_MAP_WINDOW_CHUNKS 16U
#define RC_MAP_BEGIN_BYTES (2U + RC_MAP_HEADER_BYTES)
#define RC_MAP_END_BYTES 2U
#define RC_MAP_TIMEOUT_MS 15000U

static inline uint32_t rc_map_read32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static inline void rc_map_write32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8U*(3U-i)));
}
static inline bool rc_map_header_valid(const uint8_t *h)
{
    return h != NULL && h[0]=='R' && h[1]=='C' && h[2]=='M' && h[3]=='1' &&
           rc_read_u16(h+4)==RC_MAP_WIDTH && rc_read_u16(h+6)==RC_MAP_HEIGHT &&
           rc_map_read32(h+8)>0 && rc_map_read32(h+8)<=RC_MAP_MAX_BYTES;
}
/* RCM2 retains the RCM1 prefix layout, adding signed center lat/lon E7
 * and positive lat/lon full-frame spans E7. North-up equirectangular. */
struct rc_map_geo {
    int32_t lat, lon;
    uint32_t lat_span, lon_span;
};
static inline int32_t rc_map_signed32(const uint8_t *p)
{
    uint32_t u = rc_map_read32(p);
    return (int32_t)((u <= INT32_MAX) ? (int64_t)u : (int64_t)u - 4294967296LL);
}
/* h must point to at least four readable bytes. */
static inline size_t rc_map_header_size(const uint8_t *h)
{
    if(!h || h[0]!='R' || h[1]!='C' || h[2]!='M') return 0;
    return h[3]=='1' ? RC_MAP_HEADER_BYTES : h[3]=='2' ? RC_MAP_GEO_HEADER_BYTES : 0;
}
static inline bool rc_map_parse_header(const uint8_t *h, size_t n, struct rc_map_geo *g)
{
    if(!g) return false;
    *g = (struct rc_map_geo){0};
    if(!h || n < RC_MAP_HEADER_BYTES || rc_map_header_size(h) != n ||
       rc_read_u16(h+4)!=RC_MAP_WIDTH || rc_read_u16(h+6)!=RC_MAP_HEIGHT ||
       !rc_map_read32(h+8) || rc_map_read32(h+8)>RC_MAP_MAX_BYTES) return false;
    if(n == RC_MAP_HEADER_BYTES) return true;
    g->lat=rc_map_signed32(h+16); g->lon=rc_map_signed32(h+20);
    g->lat_span=rc_map_read32(h+24); g->lon_span=rc_map_read32(h+28);
    return g->lat_span>=100 && g->lat_span<=10000000 &&
           g->lon_span>=100 && g->lon_span<=10000000 &&
           (int64_t)g->lat*2-g->lat_span>=-1800000000LL &&
           (int64_t)g->lat*2+g->lat_span<=1800000000LL &&
           (int64_t)g->lon*2-g->lon_span>=-3600000000LL &&
           (int64_t)g->lon*2+g->lon_span<=3600000000LL;
}
static inline bool rc_map_project(const struct rc_map_geo *g,int32_t lat,int32_t lon,int32_t *x,int32_t *y)
{
    if(!g || !x || !y || !g->lat_span || !g->lon_span) return false;
    int64_t dx=(int64_t)lon-g->lon, dy=(int64_t)lat-g->lat;
    if(dx*2 < -(int64_t)g->lon_span || dx*2 >= g->lon_span ||
       dy*2 > g->lat_span || dy*2 <= -(int64_t)g->lat_span) return false;
    *x=(int32_t)((dx*2+g->lon_span)*RC_MAP_WIDTH/(2LL*g->lon_span));
    *y=(int32_t)((g->lat_span-dy*2)*RC_MAP_HEIGHT/(2LL*g->lat_span));
    return true;
}
/* IEEE CRC32 (same as java.util.zip.CRC32 / Python zlib.crc32).
 * Update accepts an unfinalized CRC for streaming without a JPEG buffer. */
#define RC_MAP_CRC32_INIT 0xffffffffU
static inline uint32_t rc_map_crc32_update(uint32_t c, const uint8_t *data, size_t n)
{
    while(n--) {
        c ^= *data++;
        for(unsigned i=0;i<8;i++) c=(c>>1)^((c&1U)?0xedb88320U:0U);
    }
    return c;
}
static inline uint32_t rc_map_crc32(const uint8_t *data, size_t n)
{
    return rc_map_crc32_update(RC_MAP_CRC32_INIT, data, n) ^ RC_MAP_CRC32_INIT;
}
/* Accept baseline JPEG only, with exact dimensions and EOI. Android's JPEG
 * encoder emits baseline JPEG. This checks metadata, not full entropy data. */
static inline bool rc_map_jpeg_valid(const uint8_t *p, size_t n)
{
    if(!p || n<4 || p[0]!=0xff || p[1]!=0xd8 || p[n-2]!=0xff || p[n-1]!=0xd9) return false;
    size_t i=2; bool sof=false;
    while(i+1<n) {
        if(p[i++]!=0xff) return false;
        while(i<n && p[i]==0xff) i++;
        if(i>=n) return false;
        uint8_t marker=p[i++];
        if(marker==0xda) return sof && i+2<=n && (((size_t)p[i]<<8)|p[i+1])>=2 && (((size_t)p[i]<<8)|p[i+1])<=n-i-2;
        if(marker==0xd9 || marker==0xd8 || marker==0 || i+2>n) return false;
        size_t len=((size_t)p[i]<<8)|p[i+1];
        if(len<2 || len>n-i) return false;
        if(marker==0xc0) {
            if(sof || len<8 || p[i+2]!=8 || (((unsigned)p[i+3]<<8)|p[i+4])!=RC_MAP_HEIGHT || (((unsigned)p[i+5]<<8)|p[i+6])!=RC_MAP_WIDTH) return false;
            sof=true;
        } else if(marker>=0xc1 && marker<=0xcf && marker!=0xc4 && marker!=0xc8 && marker!=0xcc) return false;
        i+=len;
    }
    return false;
}
#endif
