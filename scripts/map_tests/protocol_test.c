/* Native-host smoke test; no Zephyr or LVGL required. */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "rc_map_protocol.h"
int main(int argc,char **argv)
{
    assert(argc==3);
    static uint8_t bytes[RC_MAP_MAX_BYTES+1];
    FILE *f=fopen(argv[1],"rb");assert(f);
    size_t n=fread(bytes,1,sizeof(bytes),f);fclose(f);
    assert(n<=RC_MAP_MAX_BYTES && rc_map_jpeg_valid(bytes,n));
    assert(rc_map_crc32((const uint8_t*)"123456789",9)==0xcbf43926U);
    uint8_t hdr[RC_MAP_HEADER_BYTES];
    f=fopen(argv[2],"rb");assert(f);assert(fread(hdr,1,sizeof(hdr),f)==sizeof(hdr));fclose(f);
    assert(rc_map_header_valid(hdr));assert(rc_map_read32(hdr+8)==n);
    assert(rc_map_read32(hdr+12)==rc_map_crc32(bytes,n));
    hdr[4]^=1;assert(!rc_map_header_valid(hdr));hdr[4]^=1;
    rc_map_write32(hdr+8,RC_MAP_MAX_BYTES+1);assert(!rc_map_header_valid(hdr));
    assert(!rc_map_jpeg_valid(bytes,n-1));
    bytes[n-1]=0;assert(!rc_map_jpeg_valid(bytes,n));
    uint8_t cmd[RC_FRAME_MIN_LEN];rc_frame_t frame;
    uint16_t len=rc_encode_simple(cmd,sizeof(cmd),eRcTypeCmd,RC_FLAG_NONE,eRcMsgMapAck,RC_TRANSPORT_COMMON,0x1234);
    assert(len==sizeof(cmd));assert(rc_frame_decode(cmd,len,&frame)==RC_OK);
    assert(frame.messageId==eRcMsgMapAck && frame.sequence==0x1234 && frame.payloadLen==0);
    puts("C protocol / JPEG metadata / CRC / ACK tests passed");return 0;
}
