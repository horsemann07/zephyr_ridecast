/* Compiles real host_map.c with tiny clock and LVGL stubs. Does NOT test decoding. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "host_map.h"
#include "rc_map_protocol.h"
int64_t test_now;
const lv_image_dsc_t *test_image;
bool test_decoder_reject;
static unsigned ack_count;
static uint16_t last_ack;
void host_uart_map_ack(uint16_t s){ack_count++;last_ack=s;}
static void feed(uint8_t message,const uint8_t *p,uint16_t n,uint16_t seq){
    rc_frame_t f={.type=eRcTypeData,.transport=RC_TRANSPORT_COMMON,.messageId=message,.payloadLen=n,.payload=p,.sequence=seq};
    assert(host_map_receive(&f));
}
static void send(const uint8_t *jpg,size_t size,const uint8_t *hdr,bool corrupt,bool gap){
    uint8_t b[RC_MAP_BEGIN_BYTES];rc_write_u16(b,1);memcpy(b+2,hdr,16);if(corrupt)b[17]^=1;
    unsigned before=ack_count;feed(eRcMsgMapBegin,b,sizeof(b),10);assert(ack_count==before+1 && last_ack==10);
    uint8_t chunk[RC_MAP_CHUNK_HEADER+RC_MAP_CHUNK_BYTES];uint32_t off=0;uint16_t seq=11;
    while(off<size){
        size_t n=size-off;if(n>RC_MAP_CHUNK_BYTES)n=RC_MAP_CHUNK_BYTES;
        rc_write_u16(chunk,1);rc_map_write32(chunk+2,off+(gap?1:0));chunk[6]=1;memcpy(chunk+7,jpg+off,n);
        before=ack_count;feed(eRcMsgMapChunk,chunk,(uint16_t)(n+7),seq);
        if(gap){assert(ack_count==before);break;}
        assert(ack_count==before+1 && last_ack==seq);seq++;off+=(uint32_t)n;
    }
    uint8_t e[2];rc_write_u16(e,1);before=ack_count;feed(eRcMsgMapEnd,e,2,seq);assert(ack_count==before);
    host_map_tick();assert(ack_count==before+((corrupt||gap||test_decoder_reject)?0:1));
    if(!corrupt&&!gap&&!test_decoder_reject)assert(last_ack==seq && test_image->data_size==size && memcmp(test_image->data,jpg,size)==0);
}
int main(int argc,char **argv){
    assert(argc==3);static uint8_t jpg[RC_MAP_MAX_BYTES];uint8_t hdr[16];
    FILE *f=fopen(argv[1],"rb");assert(f);size_t n=fread(jpg,1,sizeof(jpg),f);fclose(f);
    f=fopen(argv[2],"rb");assert(f);assert(fread(hdr,1,16,f)==16);fclose(f);
    lv_obj_t parent;host_map_init(&parent);assert(!host_map_visible());
    send(jpg,n,hdr,false,false);assert(host_map_visible());const lv_image_dsc_t *original=test_image;
    send(jpg,n,hdr,true,false);assert(test_image==original);
    send(jpg,n,hdr,false,true);assert(test_image==original);
    test_decoder_reject=true;send(jpg,n,hdr,false,false);assert(test_image==original);
    test_decoder_reject=false;send(jpg,n,hdr,false,false);assert(test_image!=original);
    puts("H7 receiver state tests passed (mock LVGL, no hardware/decoder test)");return 0;
}
