#include <assert.h>
#include "../../src/dashboard.c"
int64_t fake_now=10000;
uint16_t host_uart_info_send(uint8_t id,uint16_t token){(void)id;return token?token:1;}
uint16_t host_uart_info_command(uint8_t id){return host_uart_info_send(id,0);}
static unsigned map_ticks;
static lv_obj_t *map_parent;
void host_map_init(lv_obj_t *p){map_parent=p;}
void host_map_tick(void){map_ticks++;}
bool host_map_visible(void){return true;}
unsigned host_map_count(void){return 1;}
const char *host_map_status(void){return "Map ready";}
bool host_map_position(int32_t a,int32_t b,bool c,int32_t *x,int32_t *y){return false;}
static void action(unsigned a){lv_event_t e={(void *)(uintptr_t)a};event_action(&e);dashboard_tick();}
int main(void){
 dashboard_init(); assert(selected==UI_HOME && map_page->hidden && map_footer->hidden); assert(map_parent==map_page);
 const char loc[]="LOC1,174000000,783000000,1000,9000,330,0"; rc_frame_t f={.type=eRcTypeData,.transport=RC_TRANSPORT_WIFI,.messageId=eRcMsgSendData,.payload=(const uint8_t*)loc,.payloadLen=sizeof(loc)-1}; dashboard_receive(&f); dashboard_tick();assert(!strcmp(lv_label_get_text(home_speed),"36"));assert(home_arc->value==36);
 const char navmsg[]="NAV1,2,3,200,4200,720"; f.messageId=0x45; f.payload=(const uint8_t*)navmsg; f.payloadLen=sizeof(navmsg)-1; assert(host_nav_receive(&f)); dashboard_tick(); assert(!strcmp(lv_label_get_text(home_turn),"Turn right  200 m")); assert(!strcmp(lv_label_get_text(home_eta),"4.2 km | 12 min"));
 for(unsigned i=0;i<UI_TABS;i++){action(i);assert(selected==i);assert(map_page->hidden==(i!=UI_MAPS));assert(map_footer->hidden==(i!=UI_MAPS));assert(map_parent==map_page);}
 action(A_MORE);action(A_MODE);action(A_DEMO);assert(demo && host_nav_debug()); action(A_MESSAGE);assert(unread==1&&!message_overlay->hidden); action(A_PRIORITY);assert(unread==2&&message_priority==1);action(A_MESSAGE);assert(unread==3&&message_priority==1);action(A_CALL);assert(!call_overlay->hidden&&message_overlay->hidden);action(UI_MAPS);assert(!call_overlay->hidden);action(A_ACCEPT);assert(call_state==2&&call_overlay->hidden&&!call_dot->hidden);action(A_END);assert(call_dot->hidden);assert(call_overlay->hidden&&message_overlay->hidden);action(A_MESSAGE);assert(!message_overlay->hidden);fake_now+=1000;dashboard_tick();assert(message_overlay->hidden);
 action(UI_SETTINGS);action(A_MORE);action(A_POLICY);assert(policy==1);action(A_MESSAGE);assert(message_overlay->hidden);action(A_CALL);assert(!call_overlay->hidden);action(A_POLICY);assert(policy==2&&call_overlay->hidden);action(A_MESSAGE);assert(!message_overlay->hidden);action(A_POLICY);assert(policy==3&&message_overlay->hidden);action(A_CALL);assert(call_overlay->hidden); action(UI_ALERTS);action(A_READ);assert(!unread&&alert_count);action(A_CLEAR);assert(!alert_count);action(UI_SETTINGS);action(A_MORE);action(A_THEME);assert(dark); action(A_POLICY);assert(policy==0);action(A_DELAY_MESSAGE);action(UI_MUSIC);fake_now+=3000;dashboard_tick();assert(selected==UI_MUSIC&&!message_overlay->hidden);action(UI_SETTINGS);action(A_MORE);action(A_MODE);assert(!demo&&!host_nav_debug());action(UI_HOME);assert(map_ticks>20);fake_now+=6000;dashboard_tick();assert(!strcmp(lv_label_get_text(home_speed),"--")); assert(!strcmp(lv_label_get_text(home_turn),"Guidance unavailable")); puts("UI state tests passed");
}
