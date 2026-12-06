/* RideCast H7 standalone simulator. No real calls, UART or network I/O. */
#include "simulation.h"
#if defined(CONFIG_RIDECAST_SIMULATION)
#include <zephyr/kernel.h>
#include <stdio.h>
#include <string.h>
#include "dashboard.h"
#include "host_map.h"
#include "host_nav.h"
#include "rc_map_protocol.h"
#include "rc_nav_protocol.h"

static const uint8_t test_jpeg[] = {
#include "simulation_map.inc"
};
#define SIM_LAT 170000000
#define SIM_LON 780000000
#define SIM_SPAN_LAT 120000U
#define SIM_SPAN_LON 210000U
struct sim_values sim_values;
static int64_t started, last_sample;
static unsigned previous, sequence, image_id;
static bool initialized;
static void send_frame(uint8_t type,uint8_t msg,uint8_t transport,const void *p,uint16_t n)
{
    rc_frame_t f={.type=type,.messageId=msg,.transport=transport,
                  .sequence=(uint16_t)++sequence,.payloadLen=n,.payload=p};
    if(!host_map_receive(&f) && !host_nav_receive(&f)) dashboard_receive(&f);
}
static void status(uint8_t msg,uint8_t transport,const char *text)
{
    send_frame(eRcTypeStatus,msg,transport,text,(uint16_t)strlen(text));
}
static void links_up(void)
{
    status(eRcMsgWifiApStarted,RC_TRANSPORT_WIFI,"SIM AP started");
    status(eRcMsgWifiClientAssociated,RC_TRANSPORT_WIFI,"SIM phone associated");
    status(eRcMsgWifiDhcpAssigned,RC_TRANSPORT_WIFI,"Client IP=192.168.4.10");
    status(eRcMsgConnected,RC_TRANSPORT_WIFI,"SIM connected");
    status(eRcMsgConnected,RC_TRANSPORT_BLE,"SIM connected");
}
static void send_map(void)
{
    uint8_t b[RC_MAP_CHUNK_HEADER+RC_MAP_CHUNK_BYTES];
    uint16_t id=(uint16_t)++image_id;
    rc_write_u16(b,id); memcpy(b+2,"RCM2",4);
    rc_write_u16(b+6,RC_MAP_WIDTH); rc_write_u16(b+8,RC_MAP_HEIGHT);
    rc_map_write32(b+10,sizeof(test_jpeg));
    rc_map_write32(b+14,rc_map_crc32(test_jpeg,sizeof(test_jpeg)));
    rc_map_write32(b+18,SIM_LAT); rc_map_write32(b+22,SIM_LON);
    rc_map_write32(b+26,SIM_SPAN_LAT); rc_map_write32(b+30,SIM_SPAN_LON);
    send_frame(eRcTypeData,eRcMsgMapBegin,RC_TRANSPORT_COMMON,b,RC_MAP_GEO_BEGIN_BYTES);
    for(uint32_t off=0;off<sizeof(test_jpeg);) {
        uint32_t n=sizeof(test_jpeg)-off;
        if(n>RC_MAP_CHUNK_BYTES) n=RC_MAP_CHUNK_BYTES;
        rc_map_write32(b+2,off); b[6]=0;
        memcpy(b+RC_MAP_CHUNK_HEADER,test_jpeg+off,n);
        send_frame(eRcTypeData,eRcMsgMapChunk,RC_TRANSPORT_COMMON,b,(uint16_t)(n+RC_MAP_CHUNK_HEADER));
        off+=n;
    }
    send_frame(eRcTypeData,eRcMsgMapEnd,RC_TRANSPORT_COMMON,b,RC_MAP_END_BYTES);
}
void simulation_init(void)
{
    started=k_uptime_get(); last_sample=started-1000; previous=0; initialized=true;
    sim_values=(struct sim_values){.rpm=800,.fuel=78,.battery=85,.minute=631,.odo_tenths=124800};
    dashboard_sim_init(); links_up(); send_map();
}
/* 65-second repeatable cycle. Runs with the existing LVGL lock, never sleeps. */
void simulation_tick(void)
{
    if(!initialized) return;
    int64_t now=k_uptime_get(); unsigned sec=(unsigned)((now-started)/1000);
    if(now-last_sample<500) return;
    last_sample=now;
    unsigned t=sec%65;
    if(sec/65!=previous/65) { links_up(); send_map(); dashboard_sim_event(SIM_END); }
    /* Trigger every crossed event, including when a UI refresh is delayed. */
    unsigned first=previous+1; if(sec>previous+65) first=sec-64;
    for(unsigned i=first;i<=sec && i>0;i++) switch(i%65) {
        case 15: dashboard_sim_event(SIM_PLAY); break;
        case 20: dashboard_sim_event(SIM_SMS); break;
        case 25: dashboard_sim_event(SIM_PRIORITY); dashboard_sim_event(SIM_CALL); break;
        case 35: dashboard_sim_event(SIM_END); dashboard_sim_event(SIM_NEXT); break;
        case 50: status(eRcMsgWifiClientDisconnected,RC_TRANSPORT_WIFI,"SIM phone disconnected"); status(eRcMsgDisconnected,RC_TRANSPORT_BLE,"SIM BLE disconnected"); break;
        case 55: links_up(); break;
    }
    previous=sec;
    unsigned speed=t<5?0:t<20?(t-5)*5:t<40?75:t<50?(50-t)*7:t<55?0:t<60?30:0;
    sim_values.rpm=800+speed*60; sim_values.gear=speed?1+speed/20:0;
    sim_values.fuel=78-(sec/65)%20; sim_values.battery=85-(sec/65)%35;
    sim_values.minute=(631+sec/60)%1440; sim_values.odo_tenths=124800+sec/12;
    sim_values.turn=t>=38&&t<43?2:t>=10&&t<15?1:0;
    /* PONG remains fresh even when phone Wi-Fi/GPS is lost. */
    status(eRcMsgPong,RC_TRANSPORT_COMMON,"");
    if(t>=50&&t<55) return;
    char line[96];
    int32_t lat=SIM_LAT,lon=SIM_LON-48000+(int32_t)(t<60?t:60)*1600;
    int n=snprintf(line,sizeof(line),"LOC1,%ld,%ld,%u,9000,330,0",(long)lat,(long)lon,(speed*1000+18)/36);
    if(n>0 && n<(int)sizeof(line)) send_frame(eRcTypeData,eRcMsgSendData,RC_TRANSPORT_WIFI,line,(uint16_t)n);
    unsigned state=t<10?1:t<60?2:4, turn=t<40?3:t<60?2:8;
    unsigned remaining=t<60?(60-t)*70:0, next=remaining<200?remaining:200;
    n=snprintf(line,sizeof(line),"NAV1,%u,%u,%u,%u,%u",state,turn,next,remaining,t<60?(60-t)*12:0);
    if(n>0 && n<(int)sizeof(line)) send_frame(eRcTypeData,RC_NAV_MSG,RC_TRANSPORT_WIFI,line,(uint16_t)n);
}
#endif
