#include <zephyr/kernel.h>
#include <lvgl.h>
#include <stdio.h>
#include <string.h>
#include "host_nav.h"
#include "rc_nav_protocol.h"
static struct rc_nav nav;
static int64_t received_at;
static bool seen, debug, had_route;
static uint32_t count, errors;
static lv_obj_t *mode, *card, *turn, *summary, *diag, *arrow;
static const lv_point_precise_t straight_arrow[]={{18,32},{18,4},{8,14},{18,4},{28,14}};
static const lv_point_precise_t left_arrow[]={{28,32},{28,14},{5,14},{15,4},{5,14},{15,24}};
static const lv_point_precise_t right_arrow[]={{5,32},{5,14},{28,14},{18,4},{28,14},{18,24}};
static const lv_point_precise_t u_arrow[]={{28,32},{28,9},{7,9},{7,29},{1,21},{7,29},{14,21}};
static const char *const turns[]={"Follow route","Straight","Turn left","Turn right","U-turn","Roundabout","Keep left","Keep right","Arrive","Merge","Exit"};
static void toggle(lv_event_t *e) { (void)e; debug=!debug; lv_label_set_text(mode,debug?"Debug mode":"User mode"); }
bool host_nav_debug(void) { return debug; }
static lv_obj_t *panel(lv_obj_t *parent,int x,int y,int w,int h) {
    lv_obj_t *o=lv_obj_create(parent); lv_obj_remove_style_all(o); lv_obj_set_pos(o,x,y); lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,lv_color_hex(0xffffff),0); lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_radius(o,5,0); lv_obj_set_style_border_color(o,lv_color_hex(0xcbd5e1),0); lv_obj_set_style_border_width(o,1,0);
    lv_obj_set_style_pad_all(o,0,0); lv_obj_set_clickable(o,false); lv_obj_set_scrollable(o,false); return o;
}
static lv_obj_t *label(lv_obj_t *p,int x,int y,int w) { lv_obj_t *o=lv_label_create(p); lv_obj_set_pos(o,x,y); lv_obj_set_width(o,w); lv_obj_set_style_text_color(o,lv_color_hex(0x081a35),0); return o; }
void host_nav_init(lv_obj_t *map_parent, lv_obj_t *top) {
    lv_obj_t *b=panel(top,116,2,108,20); lv_obj_set_clickable(b,true); lv_obj_add_event_cb(b,toggle,LV_EVENT_CLICKED,NULL);
    mode=label(b,5,2,98); lv_label_set_text(mode,"User mode");
    card=panel(map_parent,4,4,224,54); turn=label(card,49,4,171); summary=label(card,49,29,171);
    arrow=lv_line_create(card); lv_obj_set_pos(arrow,7,12); lv_obj_set_style_line_width(arrow,3,0); lv_obj_set_style_line_color(arrow,lv_color_hex(0x2563eb),0); lv_obj_set_style_line_rounded(arrow,true,0); lv_obj_set_clickable(arrow,false);
    diag=label(map_parent,4,200,300); lv_obj_set_style_bg_color(diag,lv_color_hex(0xffffff),0); lv_obj_set_style_bg_opa(diag,LV_OPA_COVER,0);
    lv_obj_set_hidden(card,true); lv_obj_set_hidden(diag,true);
}
bool host_nav_receive(const rc_frame_t *f) {
    if(f->type!=eRcTypeData || f->messageId!=RC_NAV_MSG || f->transport!=RC_TRANSPORT_WIFI) return false;
    struct rc_nav next;
    if(rc_nav_parse(f->payload,f->payloadLen,&next)) { nav=next; if(next.state!=0) had_route=true; received_at=k_uptime_get(); seen=true; count++; } else errors++;
    return true;
}
void host_nav_tick(bool gps_fresh) {
    if(!card) return;
    int64_t age=seen?k_uptime_get()-received_at:0;
    bool expired=seen && age>5000;
    bool active=seen && (nav.state!=0 || had_route);
    lv_obj_set_hidden(card,!active); lv_obj_set_hidden(diag,!debug);
    if(active) {
        char a[64],b[64];
        if(nav.state==0) {snprintf(a,sizeof(a),"Navigation stopped");snprintf(b,sizeof(b),"Last map - not guidance");}
        else if(expired || nav.state==5 || (nav.state==2 && !gps_fresh)) {snprintf(a,sizeof(a),"Guidance unavailable");snprintf(b,sizeof(b),"Check phone / GPS");}
        else if(nav.state==3) {snprintf(a,sizeof(a),"Recalculating route");snprintf(b,sizeof(b),"Follow road signs");}
        else if(nav.state==4) {snprintf(a,sizeof(a),"Destination reached");b[0]=0;}
        else { if(nav.state==1) snprintf(a,sizeof(a),"Route preview"); else snprintf(a,sizeof(a),"%s  %lu m",turns[nav.turn],(unsigned long)nav.next_m);
            snprintf(b,sizeof(b),"%lu.%lu km | %lu min",(unsigned long)(nav.remaining_m/1000),(unsigned long)((nav.remaining_m%1000)/100),(unsigned long)((nav.remaining_s+59)/60)); }
        if(strcmp(lv_label_get_text(turn),a)!=0) lv_label_set_text(turn,a);
        if(strcmp(lv_label_get_text(summary),b)!=0) lv_label_set_text(summary,b);
        bool show_arrow=!expired && gps_fresh && nav.state==2 && (nav.turn==1 || nav.turn==2 || nav.turn==3 || nav.turn==4 || nav.turn==6 || nav.turn==7);
        lv_obj_set_hidden(arrow,!show_arrow);
        if(show_arrow) {
            if(nav.turn==2||nav.turn==6) lv_line_set_points(arrow,left_arrow,6);
            else if(nav.turn==3||nav.turn==7) lv_line_set_points(arrow,right_arrow,6);
            else if(nav.turn==4) lv_line_set_points(arrow,u_arrow,7);
            else lv_line_set_points(arrow,straight_arrow,5);
        }
    }
    if(debug) {char s[96];snprintf(s,sizeof(s),"NAV rx:%lu bad:%lu age:%lu ms",(unsigned long)count,(unsigned long)errors,(unsigned long)age);if(strcmp(lv_label_get_text(diag),s)!=0) lv_label_set_text(diag,s);}
}
