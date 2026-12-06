/* Real companion model. Included by dashboard_ui.inc; UI-thread only. */
#include <stdlib.h>
#include "rc_infotainment.h"
#include "host_uart.h"
#include "favorites_storage.h"
#include "rc_map_protocol.h"
#define ART_BYTES 3200U
static uint16_t art_pixels[2][1600];
static lv_image_dsc_t art_desc[2];
static unsigned art_active,art_used,art_rev,art_expected;
static uint32_t art_crc;
static bool art_valid,art_receiving;
static int hexval(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;}
static struct info_favorite real_favorites[10], staging_favorites[10];
static unsigned real_count, staging_count, staging_mask;
static uint16_t staging_revision, pending_command, sms_result_token;
static int64_t pending_until, info_last;
static bool info_online, favorites_ready, media_available;
static char real_title[41]="No media session",real_artist[33],real_caller[71],info_result[40]="Phone not connected";
static unsigned real_pos,real_duration; static uint64_t real_actions;
static uint16_t real_call_token;
static bool charging,headset_available,call_control,dial_control;
static char audio_name[49]="No Bluetooth audio";
static unsigned reply_token, media_volume;
static bool sms_control,volume_known;
static lv_obj_t *volume_label;
static char reply_label[66],reply_presets[3][49];
static lv_obj_t *headset_label;
static int battery=-1;static char clock_text[6]="--:--";
static lv_obj_t *phone_battery,*phone_clock,*media_time,*media_bar,*home_music;
static bool info_unsigned(const char *s,unsigned max,unsigned *out) {
    if(!s || !*s)return false; unsigned n=0; for(;*s;s++){if(*s<'0'||*s>'9')return false;unsigned d=(unsigned)(*s-'0');if(d>max||n>(max-d)/10U)return false;n=n*10+d;}*out=n;return true;
}
static unsigned info_split(char *b,char **f,unsigned cap){unsigned n=1;f[0]=b;for(;*b;b++)if(*b=='|'){if(n==cap)return 0;*b=0;f[n++]=b+1;}return n;}
static void info_command(uint8_t id){
    if(!info_online||demo||pending_command)return;
    sms_result_token=0;
    if(id>=RC_INFO_DIAL_BASE&&id<=RC_INFO_DIAL_LAST&&call_state!=0)return;
    pending_command=((id>=RC_INFO_ACCEPT&&id<=RC_INFO_END)||(id>=RC_INFO_CALL_SMS_BASE&&id<=RC_INFO_CALL_SMS_LAST))?host_uart_info_send(id,real_call_token):(id>=RC_INFO_REPLY_BASE&&id<=RC_INFO_REPLY_LAST)?host_uart_info_send(id,(uint16_t)reply_token):host_uart_info_command(id);pending_until=k_uptime_get()+4000;
    snprintf(info_result,sizeof(info_result),"%s",pending_command?"Waiting for phone...":"Command unavailable");
    if(selected==UI_MUSIC||selected==UI_CALLS)rebuild=true;
}
static void info_alert(const char *source,const char *text,bool priority){
    if(alert_count==ARRAY_SIZE(alerts)){if(alerts[alert_count-1].unread)--unread;--alert_count;}
    memmove(alerts+1,alerts,alert_count*sizeof(alerts[0]));++alert_count;++unread;
    alerts[0].unread=true;alerts[0].priority=priority;snprintf(alerts[0].source,sizeof(alerts[0].source),"%s",source);snprintf(alerts[0].text,sizeof(alerts[0].text),"%s",text);
    int64_t now=k_uptime_get();if(!ringing_popup()&&messages_allowed()&&(now>=message_until||(unsigned)priority>=message_priority)){
        message_priority=priority;message_until=now+1000;message_pending=true;char msg[110];snprintf(msg,sizeof(msg),"%.15s | %.80s",source,text);lv_label_set_text(message_text,msg);}
    if(selected==UI_ALERTS)rebuild=true;
}
static void info_receive(const rc_frame_t *frame){
    if(demo||!rc_info_text(frame->payload,frame->payloadLen))return;
    char b[RC_INFO_MAX+1],*f[8];memcpy(b,frame->payload,frame->payloadLen);b[frame->payloadLen]=0;unsigned n=info_split(b,f,ARRAY_SIZE(f)),a=0,z=0;
    if(!n)return;
    if(!strcmp(f[0],"SYS")&&n==5&&strlen(f[2])==5){
        if(!strcmp(f[1],"-1"))battery=-1;else if(info_unsigned(f[1],100,&a))battery=(int)a;else return;
        if(!info_unsigned(f[3],1,&a)||!info_unsigned(f[4],1,&z))return;charging=a;headset_available=z;
        ble_ind.state=LINK_UP;
        if(!info_online){info_online=true;if(selected==UI_CALLS||selected==UI_MUSIC||selected==UI_ALERTS)rebuild=true;}
        info_last=k_uptime_get();snprintf(clock_text,sizeof(clock_text),"%s",f[2]);
    }else if(!strcmp(f[0],"CAP")&&n==3&&info_unsigned(f[1],1,&a)&&info_unsigned(f[2],1,&z)){
        if(call_control!=(bool)a||dial_control!=(bool)z){call_control=a;dial_control=z;if(selected==UI_CALLS)rebuild=true;}
    }else if(!strcmp(f[0],"SMSCAP")&&n==2&&info_unsigned(f[1],1,&a)){sms_control=a;
    }else if(!strcmp(f[0],"SMSRES")&&n==3&&info_unsigned(f[1],65535,&a)&&a==real_call_token){sms_result_token=(uint16_t)a;snprintf(info_result,sizeof(info_result),"%s",f[2]);if(selected==UI_CALLS)rebuild=true;
    }else if(!strcmp(f[0],"VOL")&&n==2&&info_unsigned(f[1],100,&a)){if(!volume_known&&selected==UI_MUSIC)rebuild=true;media_volume=a;volume_known=true;
    }else if(!strcmp(f[0],"AUDIO")&&n==2){snprintf(audio_name,sizeof(audio_name),"%s",f[1]);
    }else if(!strcmp(f[0],"PRESET")&&n==3&&info_unsigned(f[1],2,&a)){
        if(strcmp(reply_presets[a],f[2])){snprintf(reply_presets[a],sizeof(reply_presets[a]),"%s",f[2]);if(selected==UI_ALERTS)rebuild=true;}
    }else if(!strcmp(f[0],"REPLY")&&(n==2||n==3)&&info_unsigned(f[1],65535,&a)){
        reply_token=(n==3)?a:0;snprintf(reply_label,sizeof(reply_label),"Reply: %.56s",n==3?f[2]:"");if(selected==UI_ALERTS)rebuild=true;
    }else if(!strcmp(f[0],"FBEGIN")&&n==3&&info_unsigned(f[1],65535,&a)&&a&&info_unsigned(f[2],10,&z)){
        staging_revision=(uint16_t)a;staging_count=z;staging_mask=0;memset(staging_favorites,0,sizeof(staging_favorites));favorites_ready=false; if(selected==UI_CALLS)rebuild=true;
    }else if(!strcmp(f[0],"FAV")&&n==5&&info_unsigned(f[1],65535,&a)&&a==staging_revision&&info_unsigned(f[2],9,&z)&&z<staging_count&&strlen(f[3])<=48&&strlen(f[4])<=20){
        snprintf(staging_favorites[z].name,sizeof(staging_favorites[z].name),"%s",f[3]);snprintf(staging_favorites[z].number,sizeof(staging_favorites[z].number),"%s",f[4]);staging_mask|=1U<<z;
    }else if(!strcmp(f[0],"FEND")&&n==2&&info_unsigned(f[1],65535,&a)&&a&&a==staging_revision&&staging_mask==((1U<<staging_count)-1U)){
        bool changed=real_count!=staging_count||memcmp(real_favorites,staging_favorites,staging_count*sizeof(real_favorites[0]));
        memcpy(real_favorites,staging_favorites,staging_count*sizeof(real_favorites[0]));real_count=staging_count;favorites_ready=true;staging_revision=0;
        if(changed)favorites_save(real_favorites,real_count);
        host_uart_info_send(RC_INFO_FAVORITES_ACK,(uint16_t)a);if(selected==UI_CALLS)rebuild=true;
    }else if(!strcmp(f[0],"SET")&&n==5&&info_unsigned(f[1],3,&a)&&info_unsigned(f[2],1,&z)){
        unsigned d,g;if(!info_unsigned(f[3],1,&d)||!info_unsigned(f[4],1,&g))return;
        bool change=policy!=a||popups!=(bool)z||dark!=(bool)d||host_nav_debug()!=(bool)g;
        policy=a;popups=z;dark=d;host_nav_set_debug(g);if(change){message_until=0;message_pending=false;rebuild=true;}
    }else if(!strcmp(f[0],"CALL")&&n==4&&info_unsigned(f[1],2,&a)&&info_unsigned(f[3],65535,&z)&&z){
        info_online=true;info_last=k_uptime_get();if(real_call_token!=(uint16_t)z){call_reply_open=false;sms_control=false;}real_call_token=(uint16_t)z;if(call_state!=a||strcmp(real_caller,f[2])){call_state=a;snprintf(real_caller,sizeof(real_caller),"%s",f[2]);if(a==1){message_until=0;message_pending=false;}if(selected==UI_CALLS)rebuild=true;lv_label_set_text(call_title,a==1?"Incoming call":"Phone call");lv_label_set_text(call_name,real_caller);lv_obj_set_hidden(accept_btn,a!=1);lv_obj_set_hidden(reject_btn,a!=1);}
    }else if(!strcmp(f[0],"MEDIA")&&n==8&&info_unsigned(f[1],1,&a)&&info_unsigned(f[4],86400,&z)){
        unsigned dur,rev;if(!info_unsigned(f[5],86400,&dur)||!info_unsigned(f[7],65535,&rev)||!rev)return;char *end;uint64_t acts=strtoull(f[6],&end,10);if(*end)return;
        bool art_changed=art_rev!=rev;if(art_changed){art_rev=rev;art_valid=false;art_receiving=false;}
        bool changed=art_changed||strcmp(real_title,f[2])||strcmp(real_artist,f[3])||playing!=(bool)a||real_actions!=acts;
        snprintf(real_title,sizeof(real_title),"%s",f[2]);snprintf(real_artist,sizeof(real_artist),"%s",f[3]);real_pos=z;real_duration=dur;playing=a;real_actions=acts;media_available=acts!=0;
        if(changed&&selected==UI_MUSIC)rebuild=true;
    }else if(!strcmp(f[0],"ARTBEGIN")&&n==3&&info_unsigned(f[1],65535,&a)&&a==art_rev){
        char *end;unsigned long long crc=strtoull(f[2],&end,10);if(*end||crc>UINT32_MAX)return;art_crc=(uint32_t)crc;art_used=0;art_expected=a;art_receiving=true;
    }else if(!strcmp(f[0],"ART")&&n==4&&info_unsigned(f[1],65535,&a)&&info_unsigned(f[2],ART_BYTES,&z)&&art_receiving&&a==art_expected){
        size_t len=strlen(f[3]);if(z!=art_used||!len||len%2||len/2>ART_BYTES-art_used){art_receiving=false;return;}uint8_t *dest=(uint8_t*)art_pixels[art_active^1U];
        for(size_t i=0;i<len;i+=2){int h=hexval(f[3][i]),l=hexval(f[3][i+1]);if(h<0||l<0){art_receiving=false;return;}dest[art_used++]=(uint8_t)((h<<4)|l);}
    }else if(!strcmp(f[0],"ARTEND")&&n==2&&info_unsigned(f[1],65535,&a)&&art_receiving&&a==art_expected){
        art_receiving=false;unsigned target=art_active^1U;if(art_used!=ART_BYTES||rc_map_crc32((uint8_t*)art_pixels[target],ART_BYTES)!=art_crc)return;
        lv_image_dsc_t *d=&art_desc[target];memset(d,0,sizeof(*d));d->header.magic=LV_IMAGE_HEADER_MAGIC;d->header.cf=LV_COLOR_FORMAT_RGB565;d->header.w=40;d->header.h=40;d->header.stride=80;d->data_size=ART_BYTES;d->data=(const uint8_t*)art_pixels[target];
        lv_image_cache_drop(d);lv_image_header_cache_drop(d);art_active=target;art_valid=true;if(selected==UI_MUSIC)rebuild=true;
    }else if(!strcmp(f[0],"ALERT")&&n==4&&info_unsigned(f[1],1,&a)){info_online=true;info_last=k_uptime_get();info_alert(f[2],f[3],a);}
    else if(!strcmp(f[0],"ACK")&&n==3&&info_unsigned(f[1],65535,&a)&&a&&a==pending_command&&info_unsigned(f[2],1,&z)){
        pending_command=0;if(sms_result_token!=a)snprintf(info_result,sizeof(info_result),"%s",z?"Command submitted":"Phone rejected command");sms_result_token=0;if(selected==UI_CALLS||selected==UI_MUSIC||selected==UI_ALERTS)rebuild=true;
    }
}
static void info_tick(int64_t now){
    if(!demo&&info_online&&(now-info_last>7000||uart_ind.state==LINK_UNKNOWN)){
        info_online=false;call_control=dial_control=sms_control=volume_known=false;reply_token=0;favorites_ready=false;call_state=0;message_until=0;message_pending=false;playing=false;battery=-1;charging=false;headset_available=false;media_available=false;real_actions=0;art_valid=false;art_receiving=false;strcpy(clock_text,"--:--");strcpy(real_title,"No media session");real_artist[0]=0;pending_command=0;strcpy(info_result,"Phone disconnected");if(selected==UI_CALLS||selected==UI_MUSIC||selected==UI_ALERTS)rebuild=true;
    }
    if(pending_command&&now>=pending_until){pending_command=0;strcpy(info_result,"Command timed out");if(selected==UI_CALLS||selected==UI_MUSIC||selected==UI_ALERTS)rebuild=true;}
    if(demo)return;char b[48];if(battery>=0)snprintf(b,sizeof(b),"%d%%%s",battery,charging?"+":"");else strcpy(b,"--%");update_label(phone_battery,b);update_label(phone_clock,clock_text);
    if(volume_label){if(volume_known)snprintf(b,sizeof(b),"Vol %u%%",media_volume);else strcpy(b,"Vol --");update_label(volume_label,b);}
    if(home_music)update_label(home_music,real_title);
    if(headset_label)update_label(headset_label,info_online?(headset_available?audio_name:"No BT audio device"):"Phone offline");
    if(media_time){snprintf(b,sizeof(b),"%u:%02u / %u:%02u",real_pos/60,real_pos%60,real_duration/60,real_duration%60);update_label(media_time,b);}
    if(media_bar)lv_obj_set_size(media_bar,real_duration?1+271*MIN(real_pos,real_duration)/real_duration:1,6);
}
