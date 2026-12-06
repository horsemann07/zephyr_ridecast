#include <assert.h>
#include "../../src/dashboard.c"
#include "rc_map_protocol.h"
int64_t fake_now=10000;
uint16_t host_uart_info_send(uint8_t id,uint16_t token){(void)id;return token?token:1;}
uint16_t host_uart_info_command(uint8_t id){return host_uart_info_send(id,0);}
static uint8_t jpg[RC_MAP_MAX_BYTES]; static size_t used,expected; static unsigned frames; static uint32_t crc; static struct rc_map_geo geo;
void host_map_init(lv_obj_t *p){(void)p;}
void host_map_tick(void){}
bool host_map_visible(void){return frames>0;}
unsigned host_map_count(void){return frames;}
const char *host_map_status(void){return frames?"Map ready":"Waiting";}
bool host_map_position(int32_t a,int32_t b,bool c,int32_t *x,int32_t *y){return c&&frames&&rc_map_project(&geo,a,b,x,y);}
bool host_map_receive(const rc_frame_t *f){
 if(f->transport!=RC_TRANSPORT_COMMON||f->type!=eRcTypeData)return false;
 const uint8_t *p=f->payload;
 if(f->messageId==eRcMsgMapBegin){assert(rc_map_parse_header(p+2,f->payloadLen-2,&geo));expected=rc_map_read32(p+10);crc=rc_map_read32(p+14);used=0;}
 else if(f->messageId==eRcMsgMapChunk){assert(rc_map_read32(p+2)==used);size_t n=f->payloadLen-7;assert(used+n<=expected);memcpy(jpg+used,p+7,n);used+=n;}
 else if(f->messageId==eRcMsgMapEnd){assert(used==expected&&rc_map_crc32(jpg,used)==crc&&rc_map_jpeg_valid(jpg,used));frames++;}
 else return false;
 return true;
}
static void at(unsigned sec){fake_now=10000+(int64_t)sec*1000;simulation_tick();dashboard_tick();}
int main(void){dashboard_init();simulation_init();at(0);assert(demo&&frames==1&&have_fix);assert(!strcmp(lv_label_get_text(home_speed),"0"));assert(!strcmp(lv_label_get_text(sim_battery),"SIM 85%"));at(10);assert(!strcmp(lv_label_get_text(home_speed),"25"));assert(!strcmp(lv_label_get_text(sim_rpm),"RPM 2300"));at(15);assert(playing);at(20);assert(unread==1&&!message_overlay->hidden);at(25);assert(call_state==1&&!call_overlay->hidden&&message_overlay->hidden);handle_action(UI_MAPS);dashboard_tick();assert(!map_page->hidden&&call_state);at(35);assert(!call_state);at(50);assert(wifi_ind.state==LINK_WAIT);at(54);assert(gps_ind.state==LINK_WAIT);at(55);assert(wifi_ind.state==LINK_UP&&gps_ind.state==LINK_UP);at(60);assert(!strcmp(host_nav_summary(),"Destination reached"));at(65);assert(frames==2);puts("Simulation frame and UI state tests passed");}
