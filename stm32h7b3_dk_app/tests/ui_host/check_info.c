#include <assert.h>
#include "../../src/dashboard.c"
int64_t fake_now=10000;
static uint8_t last_id;static uint16_t last_token, seq=100;
uint16_t host_uart_info_send(uint8_t id,uint16_t token){last_id=id;last_token=token?token:++seq;return last_token;}
uint16_t host_uart_info_command(uint8_t id){return host_uart_info_send(id,0);}
void host_map_init(lv_obj_t *p){(void)p;}
void host_map_tick(void){}
bool host_map_visible(void){return false;}
unsigned host_map_count(void){return 0;}
const char *host_map_status(void){return "Waiting";}
bool host_map_position(int32_t a,int32_t b,bool c,int32_t *x,int32_t *y){return false;}
static void rx(const char *s){rc_frame_t f={.type=eRcTypeData,.messageId=RC_INFO_EVENT,.transport=RC_TRANSPORT_BLE,.payload=(const uint8_t*)s,.payloadLen=strlen(s)};dashboard_receive(&f);dashboard_tick();}
static void status_rx(const char *s){rc_frame_t f={.type=eRcTypeStatus,.messageId=eRcMsgBleStatus,.transport=RC_TRANSPORT_BLE,.payload=(const uint8_t*)s,.payloadLen=strlen(s)};dashboard_receive(&f);dashboard_tick();}
int main(void){
 dashboard_init();
 status_rx("pair:001234");assert(pair_overlay&&!pair_overlay->hidden&&modal_shade->hidden&&root->child==pair_overlay);status_rx("pairing");assert(pair_overlay);status_rx("pair:clear");assert(!pair_overlay&&modal_shade->hidden);
 rx("ALERT|0|SMS|Early notification");assert(info_online&&unread==1&&!message_overlay->hidden&&root->child==message_overlay);handle_action(A_CLEAR);dashboard_tick();pending_command=0;assert(!unread&&message_overlay->hidden);
 {const char *msg="ALERT|0|SMS|Delayed banner";rc_frame_t f={.type=eRcTypeData,.messageId=RC_INFO_EVENT,.transport=RC_TRANSPORT_BLE,.payload=(const uint8_t*)msg,.payloadLen=strlen(msg)};dashboard_receive(&f);fake_now+=1500;dashboard_tick();assert(!message_overlay->hidden&&message_until==fake_now+1000);fake_now+=1000;dashboard_tick();assert(message_overlay->hidden);handle_action(A_CLEAR);dashboard_tick();pending_command=0;}
 rx("SYS|85|10:31|1|1");assert(info_online&&battery==85&&charging&&headset_available&&!strcmp(lv_label_get_text(phone_clock),"10:31"));
 rx("FBEGIN|12|2");rx("FAV|12|0|Alex|+911234567890");rx("FEND|12");assert(!favorites_ready&&!real_count);
 rx("FAV|12|1|Priya|+919876543210");rx("FEND|12");assert(favorites_ready&&real_count==2&&last_id==RC_INFO_FAVORITES_ACK&&last_token==12);
 handle_action(UI_CALLS);dashboard_tick();handle_action(201);assert(!pending_command);rx("CAP|1|1");handle_action(201);dashboard_tick();assert(last_id==RC_INFO_DIAL_BASE+1&&pending_command);
 char b[124];snprintf(b,sizeof(b),"ACK|%u|1",pending_command);rx(b);assert(!pending_command&&!strcmp(info_result,"Command submitted"));
 rx("FBEGIN|13|1");handle_action(200);assert(!favorites_ready&&!pending_command);rx("FAV|12|0|Old|12345");rx("FEND|13");assert(!favorites_ready);rx("FAV|13|0|New|12345");rx("FEND|13");assert(real_count==1&&favorites_ready);
 handle_action(UI_MAPS);dashboard_tick();rx("ALERT|1|WhatsApp|Hello");assert(unread==1&&!message_overlay->hidden);rx("CALL|1|Alex|24");assert(!call_overlay->hidden&&message_overlay->hidden&&root->child==call_overlay);handle_action(A_ACCEPT);assert(last_id==RC_INFO_ACCEPT&&last_token==24&&call_state==1);rx("ACK|24|1");assert(call_state==1&&!pending_command);rx("CALL|2|Alex|24");assert(call_state==2&&call_overlay->hidden&&!call_dot->hidden&&modal_shade->hidden);
 rx("ALERT|0|SMS|While active");assert(!message_overlay->hidden&&unread==2);handle_action(UI_CALLS);dashboard_tick();assert(!call_dot->hidden&&call_overlay->hidden);handle_action(A_END);assert(last_id==RC_INFO_END&&last_token==24);rx("ACK|24|1");rx("CALL|0|Unknown|25");assert(call_overlay->hidden&&call_dot->hidden);
 rx("SET|3|1|1|0");rx("ALERT|0|SMS|Silent");assert(unread==3&&message_overlay->hidden&&dark);rx("CALL|1|Alex|26");assert(call_overlay->hidden);rx("SET|0|1|0|0");assert(!call_overlay->hidden);rx("CALL|0|Unknown|27");
 rx("MEDIA|1|Track|Artist|35|120|822|7");assert(playing&&real_pos==35&&real_duration==120&&media_available);handle_action(UI_MUSIC);dashboard_tick();
 uint8_t data[ART_BYTES];memset(data,0x5a,sizeof(data));snprintf(b,sizeof(b),"ARTBEGIN|7|%u",rc_map_crc32(data,sizeof(data)));rx(b);
 for(unsigned offset=0;offset<ART_BYTES;offset+=50){int n=snprintf(b,sizeof(b),"ART|7|%u|",offset);for(unsigned j=0;j<50;j++){b[n++]='5';b[n++]='a';}b[n]=0;rx(b);}rx("ARTEND|7");assert(art_valid&&!memcmp(art_pixels[art_active],data,sizeof(data)));
 rx("MEDIA|0|New track|Artist|0|100|4|8");assert(!art_valid);rx("ARTBEGIN|8|0");rx("ART|8|50|12");rx("ARTEND|8");assert(!art_valid);
 status_rx("pair:001234");assert(pair_overlay&&!strcmp(lv_label_get_text(pair_code),"001234"));status_rx("connected");assert(!pair_overlay);status_rx("pair:badpin");assert(!pair_overlay);status_rx("pair:123456");assert(pair_overlay);fake_now+=60000;dashboard_tick();assert(!pair_overlay);rx("SYS|85|10:31|1|1");
 rx("PRESET|0|I am riding");rx("PRESET|1|Call later");rx("PRESET|2|On my way");rx("REPLY|55|WhatsApp: Test contact");handle_action(UI_ALERTS);dashboard_tick();assert(reply_token==55);handle_action(A_REPLY_1);assert(last_id==RC_INFO_REPLY_BASE+1&&last_token==55);rx("ACK|55|1");rx("REPLY|0");assert(!reply_token&&!pending_command);
 rx("CAP|0|0");rx("CALL|1|Unknown|60");assert(!call_overlay->hidden&&accept_btn->hidden&&reject_btn->hidden);handle_action(A_ACCEPT);assert(!pending_command);rx("CALL|0|Unknown|61");
 rx("CAP|1|1");rx("CALL|1|Saved contact|70");rx("SMSCAP|1");handle_action(A_CALL_MESSAGE);dashboard_tick();assert(call_reply_open&&!call_reply_panel->hidden&&call_overlay->hidden&&modal_shade->hidden);
 handle_action(A_CALL_SMS_1);dashboard_tick();assert(last_id==RC_INFO_CALL_SMS_BASE+1&&last_token==70&&pending_command==70&&!call_reply_open);
 rx("SMSRES|70|Reject + SMS submitted");rx("ACK|70|1");assert(!strcmp(info_result,"Reject + SMS submitted"));rx("CALL|0|Unknown|70");assert(call_overlay->hidden&&call_reply_panel->hidden);
 rx("CALL|1|Other contact|71");rx("SMSCAP|1");handle_action(A_CALL_MESSAGE);dashboard_tick();assert(call_reply_open);rx("CALL|1|New contact|72");assert(!call_reply_open&&call_reply_panel->hidden);rx("CALL|0|Unknown|72");
 handle_action(UI_MUSIC);dashboard_tick();rx("VOL|55");assert(volume_known&&media_volume==55&&!strcmp(lv_label_get_text(volume_label),"Vol 55%"));handle_action(A_VOL_UP);assert(last_id==RC_INFO_VOL_UP);snprintf(b,sizeof(b),"ACK|%u|1",pending_command);rx(b);rx("VOL|60");assert(media_volume==60);
 handle_action(UI_CALLS);dashboard_tick();assert(!favorites_expanded);handle_action(A_FAVORITES);dashboard_tick();assert(favorites_expanded);handle_action(A_FAVORITES);dashboard_tick();assert(!favorites_expanded);
 handle_action(UI_SETTINGS);dashboard_tick();policy=0;handle_action(A_POLICY_PREV);dashboard_tick();assert(policy==3);handle_action(A_POLICY);dashboard_tick();assert(policy==0);assert(!top_speed->hidden&&!top_fuel->hidden);handle_action(UI_HOME);dashboard_tick();assert(top_speed->hidden&&top_fuel->hidden);
 fake_now+=8000;dashboard_tick();assert(!info_online&&!favorites_ready&&battery==-1&&!call_state);
 puts("Companion event, favorites transaction, command ACK, DND, artwork CRC and stale-state tests passed");
}
