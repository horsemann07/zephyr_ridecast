/* Host-side C11 regression tests. No Zephyr or hardware required. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rc_demo_location.h"
#include "rc_map_protocol.h"
#define LOC(s) rc_demo_location_valid((const uint8_t *)(s), sizeof(s)-1)
int main(void)
{
    assert(LOC("LOC1,174000000,784000000,100,35999,100,0"));
    assert(LOC("LOC1,-900000000,-1800000000,10000,0,100000,3000"));
    assert(!LOC("LOC1,0,0,0,0,0,3001"));
    assert(!LOC("LOC1,0,0,0,36000,0,0"));
    assert(!LOC("LOC1,\r1,0,0,0,0,0"));
    assert(!LOC("LOC1,0,0,0,0,0,\v0"));
    assert(!LOC("LOC1,0,0,0,0,0,0,0"));
    assert(!LOC("LOC1,0,0,0,0,0,0\0"));
    assert(!LOC("LOC1,99999999999999999999999,0,0,0,0,0"));
    assert(!LOC("LOC1,0,0,0,0,0,"));
    const uint8_t crc_data[] = "123456789";
    assert(rc_crc16(crc_data, 9)==0x29b1);
    assert(rc_map_crc32(crc_data, 9)==0xcbf43926U);
    for (size_t split=0; split<=9; ++split) {
        uint32_t c=rc_map_crc32_update(RC_MAP_CRC32_INIT,crc_data,split);
        c=rc_map_crc32_update(c,crc_data+split,9-split);
        assert((c^RC_MAP_CRC32_INIT)==0xcbf43926U);
    }
    uint8_t h[RC_MAP_GEO_HEADER_BYTES]={ 'R','C','M','1' };
    struct rc_map_geo g;
    rc_write_u16(h+4,480); rc_write_u16(h+6,272);
    rc_map_write32(h+8,RC_MAP_MAX_BYTES); rc_map_write32(h+12,0xcbf43926U);
    assert(rc_map_header_valid(h));
    assert(rc_map_parse_header(h,16,&g));
    assert(!g.lat_span && !g.lon_span);
    assert(!rc_map_parse_header(h,15,&g));
    assert(!rc_map_parse_header(h,32,&g));
    assert(!rc_map_parse_header(NULL,16,&g));
    assert(!rc_map_parse_header(h,16,NULL));
    rc_map_write32(h+8,RC_MAP_MAX_BYTES+1);
    assert(!rc_map_parse_header(h,16,&g));
    rc_map_write32(h+8,1);
    h[3]='2';
    rc_map_write32(h+16,(uint32_t)-100000000);
    rc_map_write32(h+20,780000000);
    rc_map_write32(h+24,10000); rc_map_write32(h+28,20000);
    assert(rc_map_parse_header(h,32,&g));
    assert(g.lat==-100000000 && g.lon==780000000);
    int32_t x,y;
    assert(rc_map_project(&g,g.lat,g.lon,&x,&y) && x==240 && y==136);
    assert(!rc_map_project(&g,g.lat,g.lon+10000,&x,&y));
    assert(!rc_map_project(&g,g.lat,g.lon,NULL,&y));
    rc_map_write32(h+24,0);
    assert(!rc_map_parse_header(h,32,&g));
    uint8_t ack[RC_FRAME_MIN_LEN]; rc_frame_t frame;
    assert(rc_encode_simple(ack,sizeof ack,eRcTypeCmd,RC_FLAG_NONE,eRcMsgMapAck,RC_TRANSPORT_COMMON,0xbeef)==sizeof ack);
    assert(rc_frame_decode(ack,sizeof ack,&frame)==RC_OK);
    assert(frame.sequence==0xbeef && frame.messageId==0x44 && frame.payloadLen==0);
    ack[3]^=1; assert(rc_frame_decode(ack,sizeof ack,&frame)!=RC_OK);
    assert(RC_MAP_CHUNK_BYTES+RC_MAP_CHUNK_HEADER==119);
    assert(!rc_map_jpeg_valid(NULL,4));
    puts("PASS: LOC1, RCM1/RCM2, CRC16, streaming CRC32, projection and UART ACK");
    return 0;
}
