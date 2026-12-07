/* Native LVGL UI shell; included by dashboard.c to reuse its validated live model.
 * All synthetic actions are local Debug demonstrations. No phone commands. */
#ifdef CONFIG_RIDECAST_SIMULATION
#include "simulation.h"
static lv_obj_t *sim_battery, *sim_clock, *sim_gear, *sim_fuel, *sim_rpm, *sim_odo, *sim_left, *sim_right, *sim_fuel_bar, *sim_media_bar, *sim_media_time;
static unsigned sim_play_seconds;
static int64_t sim_media_last;
#define SIM_BIND(v) v =
#else
#define SIM_BIND(v)
#endif
enum ui_tab { UI_HOME, UI_MAPS, UI_CALLS, UI_MUSIC, UI_ALERTS, UI_SETTINGS, UI_TABS };
enum ui_action { A_MORE=20, A_BACK, A_THEME, A_MODE, A_POLICY, A_POPUP, A_DIAG,
                 A_DEMO, A_CALL, A_MESSAGE, A_PRIORITY, A_ACCEPT, A_REJECT,
                 A_END, A_CLEAR, A_PLAY, A_PREV, A_NEXT, A_READ, A_NORMAL,
                 A_DELAY_CALL, A_DELAY_MESSAGE, A_DELAY_PRIORITY, A_PAIR_RESET, A_SEEK_BACK, A_SEEK_FORWARD, A_REPLY_0, A_REPLY_1, A_REPLY_2, A_FAVORITES, A_POLICY_PREV, A_CALL_MESSAGE, A_CALL_SMS_0, A_CALL_SMS_1, A_CALL_SMS_2, A_CALL_BACK, A_VOL_DOWN, A_VOL_UP };
static lv_obj_t *root, *topbar, *body, *tabs[UI_TABS], *tab_text[UI_TABS], *badge, *call_dot;
static lv_obj_t *home_speed, *home_arc, *home_turn, *home_eta, *home_alert, *home_link;
static lv_obj_t *settings_status[4];
static lv_obj_t *brand_ride, *call_overlay, *call_title, *call_name, *accept_btn, *reject_btn, *message_overlay, *message_text;
static enum ui_tab selected=UI_HOME, requested=UI_HOME;
static bool favorites_expanded, call_reply_open;
static lv_obj_t *top_speed,*top_fuel,*call_message_btn,*call_reply_panel,*call_reply_labels[3];
static bool rebuild, more, diagnostics, dark, demo, popups=true, playing;
static unsigned policy, call_state, track, unread, alert_count, message_priority;
static int64_t message_until, demo_due;
static bool message_pending;
static unsigned queued_demo;
static const char *const names[]={"Home","Maps","Calls","Music","Alerts","Settings"};
static const char *const symbols[]={LV_SYMBOL_HOME,LV_SYMBOL_GPS,LV_SYMBOL_CALL,LV_SYMBOL_AUDIO,LV_SYMBOL_BELL,LV_SYMBOL_SETTINGS};
static const char *const policies[]={"Calls + Alerts","Calls only","Alerts only","Do Not Disturb"};
static const char *const tracks[]={"City Ride","Highway Dreams","Coastal Ride"};
struct demo_alert { bool unread, priority; char source[16], text[48]; };
static struct demo_alert alerts[10];
static const char *const favorites[]={"Alex","Priya","Rohit","Sneha","Arjun","Neha","Sam","Tara","Dev","Mira"};
static uint32_t theme_color(uint32_t c) {
    if(!dark) return c;
    switch(c) {
        case C_BG: return 0x101923;
        case C_PANEL: return 0x202D3C;
        case C_SOFT: return 0x29394B;
        case C_MAP: return 0x243340;
        case C_TEXT: return 0xF1F5F9;
        case C_MUTED: return 0xB7C5D5;
        case C_BORDER: return 0x405267;
        default: return c;
    }
}
static lv_obj_t *tile(lv_obj_t *p,int x,int y,int w,int h,uint32_t c) { return panel(p,x,y,w,h,theme_color(c),6); }
static lv_obj_t *txt(lv_obj_t *p,int x,int y,int w,int h,const char *s,uint32_t c,const lv_font_t *f) {
    lv_obj_t *o=text_label(p,x,y,w,h,s,(c==C_TEXT || c==C_MUTED)?theme_color(c):c,f); lv_label_set_long_mode(o,LV_LABEL_LONG_CLIP); return o;
}
static lv_obj_t *centered(lv_obj_t *p,int x,int y,int w,int h,const char *s,uint32_t c,const lv_font_t *f) {
    lv_obj_t *o=txt(p,x,y,w,h,s,c,f); lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0); return o;
}
static bool calls_allowed(void) { return popups && (policy==0 || policy==1); }
static bool messages_allowed(void) { return popups && (policy==0 || policy==2); }
static bool ringing_popup(void) { return call_state==1 && calls_allowed(); }
#include "dashboard_info.inc"
static lv_obj_t *pair_overlay,*pair_code,*modal_shade;
static char pairing_pin[7];
static int64_t pairing_until;
static void pairing_receive(const char *pin){
    if(!pin||strlen(pin)!=6||strspn(pin,"0123456789")!=6){pairing_pin[0]=0;pairing_until=0;return;}
    memcpy(pairing_pin,pin,7);pairing_until=k_uptime_get()+60000;
}
static void popup_border(lv_obj_t *o,uint32_t color) {
    lv_obj_set_style_border_color(o,lv_color_hex(color),0);lv_obj_set_style_border_width(o,2,0);
}
static void overlay_tick(int64_t now) {
    /* The latest call state is authoritative. Only ringing interrupts a tab. */
    bool live=demo || info_online;
    bool ring=live && ringing_popup();
    bool pairing=pairing_pin[0] && now<pairing_until && uart_ind.state!=LINK_UNKNOWN && !demo;
    if(message_pending && message_until==0)message_pending=false;
    if(message_pending && now>=message_until+2000) {message_pending=false;message_until=0;}
    bool message=live && !ring && !pairing && messages_allowed() && (message_pending||now<message_until);
    if(message && message_pending){message_pending=false;message_until=now+1000;}
    if(!ring||(!demo&&!sms_control))call_reply_open=false;
    lv_obj_set_hidden(call_overlay,!ring||call_reply_open);
    lv_obj_set_hidden(modal_shade,true);
    lv_obj_set_hidden(call_reply_panel,!ring||!call_reply_open);
    lv_obj_set_hidden(call_message_btn,!ring||call_reply_open||pending_command);lv_obj_set_clickable(call_message_btn,ring&&!pending_command&&(demo||sms_control));lv_obj_set_style_bg_color(call_message_btn,lv_color_hex(demo||sms_control?C_ACTIVE:C_GREY),0);
    for(unsigned i=0;i<3;i++){update_label(call_reply_labels[i],reply_presets[i][0]?reply_presets[i]:demo?"Demo reply":"Unavailable");lv_obj_set_clickable(call_reply_labels[i],ring&&call_reply_open&&(demo||(sms_control&&reply_presets[i][0]&&!pending_command)));}
    lv_obj_set_hidden(accept_btn,!ring||(!demo&&!call_control)||pending_command);
    lv_obj_set_hidden(reject_btn,!ring||(!demo&&!call_control)||pending_command);
    if(!demo && ring)update_label(call_title,!call_control?"Incoming call - enable phone access":pending_command?"Waiting for phone...":sms_control?"Incoming call":"Incoming call | SMS unavailable");
    lv_obj_set_hidden(message_overlay,!message);
    lv_obj_set_hidden(call_dot,!(live && call_state==2));
    if(pairing && !pair_overlay){
        pair_overlay=panel(root,56,177,420,91,0xFFF8E8,7);popup_border(pair_overlay,C_ORANGE);
        centered(pair_overlay,8,5,404,19,"Bluetooth pairing",0x102E50,&lv_font_montserrat_16);
        pair_code=centered(pair_overlay,8,25,404,36,pairing_pin,0x102E50,&lv_font_montserrat_20);
        centered(pair_overlay,8,65,404,18,"Enter this PIN on your phone",0x102E50,&lv_font_montserrat_12);
    }
    if(!pairing && pair_overlay){lv_obj_delete(pair_overlay);pair_overlay=NULL;pair_code=NULL;}
    if(pairing && pair_overlay){update_label(pair_code,pairing_pin);lv_obj_set_hidden(pair_overlay,ring);}
    /* Reorder only on a visibility/priority or page change; no 10 Hz redraw churn. */
    static lv_obj_t *front;
    lv_obj_t *wanted=ring?(call_reply_open?call_reply_panel:call_overlay):pairing?pair_overlay:message?message_overlay:NULL;
    if(wanted && (wanted!=front || overlay_order_dirty)){

        lv_obj_move_foreground(wanted);
    }
    front=wanted;overlay_order_dirty=false;
}
static void demo_alert_add(bool priority) {
    if(alert_count==ARRAY_SIZE(alerts)) { if(alerts[alert_count-1].unread) --unread; --alert_count; }
    memmove(alerts+1,alerts,alert_count*sizeof(alerts[0])); ++alert_count; ++unread;
    alerts[0].unread=true; alerts[0].priority=priority;
    snprintf(alerts[0].source,sizeof(alerts[0].source),"%s",priority?"WhatsApp":"SMS");
    snprintf(alerts[0].text,sizeof(alerts[0].text),"%s",priority?"DEMO: Priority message":"DEMO: New message");
    int64_t now=k_uptime_get();
    if(!ringing_popup() && messages_allowed() && (now>=message_until || (unsigned)priority>=message_priority)) {
        message_priority=priority; message_until=now+1000; message_pending=true;
        lv_label_set_text(message_text,priority?"DEMO  |  Priority WhatsApp message":"DEMO  |  New SMS message");
    }
}
static void handle_action(uintptr_t a) {
    if(a<UI_TABS) { requested=(enum ui_tab)a; favorites_expanded=false; more=false; diagnostics=false; rebuild=true; return; }
#ifdef CONFIG_RIDECAST_SIMULATION
    if(a==A_PREV || a==A_NEXT) sim_play_seconds=0;
#endif
    switch(a) {
    case A_FAVORITES: favorites_expanded=!favorites_expanded; break;
    case A_CALL_MESSAGE: if(call_state==1&&(demo||sms_control))call_reply_open=true; return;
    case A_CALL_BACK: call_reply_open=false; return;
    case A_CALL_SMS_0: case A_CALL_SMS_1: case A_CALL_SMS_2: if(call_state==1&&call_reply_open){unsigned i=a-A_CALL_SMS_0;if(demo){call_state=0;call_reply_open=false;}else if(sms_control&&reply_presets[i][0]){info_command(RC_INFO_CALL_SMS_BASE+i);call_reply_open=false;}}return;
    case A_VOL_DOWN: case A_VOL_UP: if(!demo&&volume_known)info_command(a==A_VOL_UP?RC_INFO_VOL_UP:RC_INFO_VOL_DOWN);break;
    case A_MORE: more=true; diagnostics=false; break;
    case A_BACK: more=false; diagnostics=false; break;
    case A_THEME: dark=!dark; if(!demo&&info_online)host_uart_info_command(dark?RC_INFO_DARK:RC_INFO_LIGHT); break;
    case A_MODE: host_nav_set_debug(!host_nav_debug()); if(!host_nav_debug()) { if(demo){demo=false;call_state=0;unread=alert_count=0;message_until=0;message_pending=false;playing=false;} diagnostics=false; } if(!demo&&info_online)host_uart_info_command(host_nav_debug()?RC_INFO_DEBUG:RC_INFO_USER); break;
    case A_POLICY: case A_POLICY_PREV: policy=(policy+(a==A_POLICY?1:3))%4; if(!demo&&info_online)host_uart_info_command(RC_INFO_POLICY_BASE+policy); message_until=0;message_pending=false; if(demo && !calls_allowed()) call_state=0; break;
    case A_POPUP: popups=!popups; if(!demo&&info_online)host_uart_info_command(popups?RC_INFO_POPUPS_ON:RC_INFO_POPUPS_OFF); message_until=0;message_pending=false; if(demo && !calls_allowed()) call_state=0; break;
    case A_DIAG: if(host_nav_debug()) { diagnostics=true; more=false; } break;
    case A_DEMO: if(host_nav_debug() && !info_online) { demo=!demo; if(!demo) {call_state=0; unread=alert_count=0; message_until=0;message_pending=false; playing=false;} } break;
    case A_CALL: if(demo && calls_allowed()) { call_state=1; message_until=0;message_pending=false; lv_label_set_text(call_title,"DEMO - Incoming call"); lv_label_set_text(call_name,"Alex | Demo contact"); lv_obj_set_hidden(accept_btn,false); lv_obj_set_hidden(reject_btn,false); } break;
    case A_MESSAGE: if(demo) demo_alert_add(false); break;
    case A_PRIORITY: if(demo) demo_alert_add(true); break;
    case A_ACCEPT: if(demo && call_state==1) {call_state=2; lv_label_set_text(call_title,"DEMO - Active call"); lv_obj_set_hidden(accept_btn,true); lv_obj_set_hidden(reject_btn,true); } else if(!demo&&call_control&&call_state==1)info_command(RC_INFO_ACCEPT); break;
    case A_REJECT: case A_END: if(demo)call_state=0;else if(call_control&&call_state==(a==A_REJECT?1U:2U))info_command(a==A_REJECT?RC_INFO_REJECT:RC_INFO_END); break;
    case A_DELAY_CALL: case A_DELAY_MESSAGE: case A_DELAY_PRIORITY:
        if(demo) { queued_demo=a==A_DELAY_CALL?A_CALL:a==A_DELAY_MESSAGE?A_MESSAGE:A_PRIORITY; demo_due=k_uptime_get()+3000; } break;
    case A_PAIR_RESET: if(!demo&&!info_online)host_uart_info_command(RC_INFO_PAIR_RESET);break;
    case A_SEEK_BACK: if(!demo)info_command(RC_INFO_BACK);break;
    case A_SEEK_FORWARD: if(!demo)info_command(RC_INFO_FORWARD);break;
    case A_REPLY_0: case A_REPLY_1: case A_REPLY_2: if(!demo&&reply_token)info_command(RC_INFO_REPLY_BASE+(uint8_t)(a-A_REPLY_0));break;
    case A_CLEAR: reply_token=0; unread=alert_count=0; message_until=0;message_pending=false; if(!demo)info_command(RC_INFO_CLEAR); break;
    case A_PLAY: if(demo) playing=!playing; else info_command(RC_INFO_PLAY); break;
    case A_PREV: if(demo) track=(track+2)%3;else info_command(RC_INFO_PREV); break;
    case A_NEXT: if(demo) track=(track+1)%3;else info_command(RC_INFO_NEXT); break;
    case A_READ: for(unsigned i=0;i<alert_count;i++) alerts[i].unread=false; unread=0; break;
    default: if(a>=200 && a<210 && !demo && dial_control && favorites_ready && a-200<real_count)info_command(RC_INFO_DIAL_BASE+(uint8_t)(a-200)); else if(a>=100 && a<100+alert_count) { unsigned i=a-100; if(alerts[i].unread) {alerts[i].unread=false; --unread;} } break;
    }
    if(!demo) queued_demo=0;
    rebuild=true;
}
static void event_action(lv_event_t *e) { handle_action((uintptr_t)lv_event_get_user_data(e)); }
static lv_obj_t *button(lv_obj_t *p,int x,int y,int w,int h,const char *s,uint32_t bg,uint32_t fg,uintptr_t a,bool enabled) {
    lv_obj_t *b=centered(p,x,y,w,h,s,fg,&lv_font_montserrat_12);
    lv_obj_set_style_bg_color(b,lv_color_hex(theme_color(bg)),0);
    lv_obj_set_style_bg_opa(b,LV_OPA_COVER,0); lv_obj_set_style_radius(b,6,0);
    lv_obj_set_style_pad_all(b,0,0); lv_obj_set_style_pad_top(b,(h-16)/2,0);
    lv_obj_set_clickable(b,false); lv_obj_set_scrollable(b,false);
    if(enabled) { lv_obj_set_clickable(b,true); lv_obj_add_event_cb(b,event_action,LV_EVENT_CLICKED,(void *)a); }
    return b;
}
static const char *link_text(enum link_state state) {
    switch(state) { case LINK_UP:return "Connected"; case LINK_WAIT:return "Waiting"; case LINK_OFF:return "Offline"; case LINK_DISABLED:return "Not enabled"; default:return "Unknown"; }
}
static void bind_action(lv_obj_t *b,uintptr_t a) { lv_obj_set_clickable(b,true); lv_obj_add_event_cb(b,event_action,LV_EVENT_CLICKED,(void *)a); }
static void build_home(void) {
    lv_obj_t *g=tile(body,0,0,420,146,C_NAVY);
    home_arc=lv_arc_create(g); lv_obj_set_size(home_arc,154,142); lv_obj_set_pos(home_arc,133,1); lv_arc_set_range(home_arc,0,120); lv_arc_set_bg_angles(home_arc,135,45); lv_arc_set_rotation(home_arc,0); lv_arc_set_value(home_arc,0); lv_obj_remove_style(home_arc,NULL,LV_PART_KNOB); lv_obj_set_clickable(home_arc,false);
    lv_obj_set_style_arc_color(home_arc,lv_color_hex(0x385675),LV_PART_MAIN); lv_obj_set_style_arc_color(home_arc,lv_color_hex(0xF47720),LV_PART_INDICATOR); lv_obj_set_style_arc_width(home_arc,7,LV_PART_MAIN); lv_obj_set_style_arc_width(home_arc,7,LV_PART_INDICATOR);
    SIM_BIND(sim_left) centered(g,9,7,84,20,LV_SYMBOL_LEFT,0x9EAFBF,&lv_font_montserrat_20); SIM_BIND(sim_right) centered(g,327,7,84,20,LV_SYMBOL_RIGHT,0x9EAFBF,&lv_font_montserrat_20);
    centered(g,8,46,96,18,"GEAR",0xA9BDD1,&lv_font_montserrat_12); SIM_BIND(sim_gear) centered(g,8,67,96,25,demo?"D":"--",0xFFFFFF,&lv_font_montserrat_20);
    centered(g,315,46,96,18,"FUEL",0xA9BDD1,&lv_font_montserrat_12); SIM_BIND(sim_fuel) centered(g,315,67,96,25,demo?"78%":"--%",0xFFFFFF,&lv_font_montserrat_20);
    tile(g,329,101,68,6,0x385675); if(demo) { SIM_BIND(sim_fuel_bar) tile(g,329,101,53,6,C_ORANGE); }
    SIM_BIND(sim_rpm) centered(g,6,99,100,18,"RPM --",0xA9BDD1,&lv_font_montserrat_12);
    centered(g,105,103,32,16,"0",0xA9BDD1,&lv_font_montserrat_12); centered(g,283,103,32,16,"120",0xA9BDD1,&lv_font_montserrat_12); centered(g,175,18,70,17,"GPS",0xA9BDD1,&lv_font_montserrat_12);
    home_speed=centered(g,145,36,130,60,"--",0xFFFFFF,&lv_font_montserrat_48); centered(g,150,95,120,18,"km/h",0xFFFFFF,&lv_font_montserrat_14);
    SIM_BIND(sim_odo) centered(g,116,124,188,18,demo?"DEMO | ODO 12480 km":"ODO -- km",0xB7C5D5,&lv_font_montserrat_12);
    lv_obj_t *nav=tile(body,0,150,190,90,C_NAVY); bind_action(nav,UI_MAPS);
    home_turn=txt(nav,8,8,174,38,"No active route",0xFFFFFF,&lv_font_montserrat_14); lv_label_set_long_mode(home_turn,LV_LABEL_LONG_WRAP);
    home_eta=txt(nav,8,57,174,18,"-- km | -- min",0xFFFFFF,&lv_font_montserrat_12);
    lv_obj_t *link=tile(body,194,150,110,40,C_PANEL); bind_action(link,UI_SETTINGS); home_link=centered(link,2,12,106,16,"Waiting",C_TEXT,&lv_font_montserrat_12);
    lv_obj_t *al=tile(body,308,150,112,40,C_PANEL); bind_action(al,UI_ALERTS); home_alert=centered(al,2,12,108,16,"0 alerts",C_TEXT,&lv_font_montserrat_12);
    lv_obj_t *music=tile(body,194,194,226,46,C_PANEL); bind_action(music,UI_MUSIC); home_music=txt(music,8,5,210,17,demo?tracks[track]:real_title,C_TEXT,&lv_font_montserrat_14); txt(music,8,25,210,16,demo?"DEMO playback":"Phone media",C_MUTED,&lv_font_montserrat_12);
}
static void build_calls(void) {
    tile(body,0,0,420,40,C_NAVY); txt(body,10,4,400,18,demo?"DEMO | Calls":"Calls",0xFFFFFF,&lv_font_montserrat_16); txt(body,10,23,400,16,demo?"Demo contact list":info_online?(favorites_ready?"Phone favorites synced":"Waiting for favorites sync"):"Phone disconnected",0xB7C5D5,&lv_font_montserrat_12);
    if(call_state==2 && (demo||info_online)) {
        lv_obj_t *active=tile(body,0,44,420,43,C_NAVY);txt(active,8,4,280,18,"Active call",0xFFFFFF,&lv_font_montserrat_14);txt(active,8,23,280,16,demo?"Demo contact":real_caller,0xFFFFFF,&lv_font_montserrat_12);
        button(active,300,3,115,36,"End call",C_RED,0xFFFFFF,A_END,demo||(call_control&&!pending_command));
    }
    int list_y=call_state==2?91:44;
    char count[48];snprintf(count,sizeof(count),"Favorites (%u) %s",demo?10:real_count,favorites_expanded?"-":"+");button(body,0,list_y,420,36,count,C_PANEL,C_TEXT,A_FAVORITES,true);list_y+=40;
    if(!favorites_expanded){centered(body,0,216,420,18,demo?"Demo list only":info_result,C_MUTED,&lv_font_montserrat_12);return;}
    if(!demo && !real_count) { centered(body,0,112,420,20,"No favorites synced",C_TEXT,&lv_font_montserrat_16); return; }
    lv_obj_t *list=tile(body,0,list_y,420,212-list_y,C_BG); lv_obj_set_scrollable(list,true);
    for(unsigned i=0;i<(demo?10:real_count);i++) { int x=(i%2)*210,y=(i/2)*56; lv_obj_t *c=tile(list,x,y,206,52,C_PANEL); char num[25]; snprintf(num,sizeof(num),"+91 XXXXX XXX%02u",i+1); txt(c,7,5,148,17,demo?favorites[i]:real_favorites[i].name,C_TEXT,&lv_font_montserrat_14); txt(c,7,25,148,17,demo?num:real_favorites[i].number,C_MUTED,&lv_font_montserrat_12); button(c,157,8,43,36,LV_SYMBOL_CALL,C_ORANGE,0xFFFFFF,200+i,!demo&&info_online&&favorites_ready&&dial_control&&!pending_command&&call_state==0); }
    centered(body,0,216,420,18,demo?"Demo list only":info_result,C_MUTED,&lv_font_montserrat_12);
}
static void build_music(void) {
    lv_obj_t *c=tile(body,0,0,420,164,C_NAVY); tile(c,10,10,110,110,C_ACTIVE); if(!demo&&art_valid){lv_obj_t *art=lv_image_create(c);lv_image_set_src(art,&art_desc[art_active]);lv_obj_set_pos(art,45,45);lv_image_set_scale(art,704);lv_obj_set_clickable(art,false);}else centered(c,10,47,110,40,LV_SYMBOL_AUDIO,0xFFFFFF,&lv_font_montserrat_20);
    txt(c,132,12,280,28,demo?tracks[track]:real_title,0xFFFFFF,&lv_font_montserrat_20); txt(c,132,43,280,18,demo?"DEMO | Navyantra Beats":real_artist,0xB7C5D5,&lv_font_montserrat_12);
    tile(c,132,72,272,6,0x385675); if(demo) { SIM_BIND(sim_media_bar) tile(c,132,72,92,6,C_ORANGE); }
    if(!demo)media_bar=tile(c,132,72,1,6,C_ORANGE);
    SIM_BIND(sim_media_time) media_time=txt(c,132,84,270,17,demo?"1:24 / 3:56":"--:-- / --:--",0xFFFFFF,&lv_font_montserrat_12);
    button(c,132,113,83,40,LV_SYMBOL_PREV,C_ACTIVE,0xFFFFFF,A_PREV,demo||(info_online&&!pending_command&&(real_actions&16U))); button(c,221,113,89,40,playing?LV_SYMBOL_PAUSE:LV_SYMBOL_PLAY,C_ORANGE,0xFFFFFF,A_PLAY,demo||(info_online&&!pending_command&&(real_actions&(playing?514U:516U)))); button(c,316,113,88,40,LV_SYMBOL_NEXT,C_ACTIVE,0xFFFFFF,A_NEXT,demo||(info_online&&!pending_command&&(real_actions&32U)));
    tile(body,0,168,208,72,C_PANEL); txt(body,8,176,192,18,"Bluetooth audio",C_TEXT,&lv_font_montserrat_14); headset_label=txt(body,8,193,192,14,"Phone routes audio",C_MUTED,&lv_font_montserrat_12); char vol[24];if(volume_known)snprintf(vol,sizeof(vol),"Vol %u%%",media_volume);else strcpy(vol,"Vol --");volume_label=centered(body,46,216,114,18,vol,C_TEXT,&lv_font_montserrat_12);button(body,4,210,40,30,"-",C_SOFT,C_TEXT,A_VOL_DOWN,!demo&&info_online&&volume_known&&!pending_command);button(body,164,210,40,30,"+",C_SOFT,C_TEXT,A_VOL_UP,!demo&&info_online&&volume_known&&!pending_command);
    tile(body,212,168,208,72,C_PANEL); txt(body,220,173,192,18,demo?"Media controls":info_result,C_TEXT,&lv_font_montserrat_12); button(body,220,194,94,38,(real_actions&256U)?"-10s":"Rewind",C_SOFT,C_TEXT,A_SEEK_BACK,!demo&&info_online&&!pending_command&&(real_actions&(256U|8U))); button(body,318,194,94,38,(real_actions&256U)?"+10s":"Forward",C_SOFT,C_TEXT,A_SEEK_FORWARD,!demo&&info_online&&!pending_command&&(real_actions&(256U|64U)));
}
static void build_alerts(void) {
    char t[48]; snprintf(t,sizeof(t),"Alerts (%u unread)%s",unread,demo?" | DEMO":""); txt(body,5,4,410,24,t,C_TEXT,&lv_font_montserrat_16);
    lv_obj_t *list=tile(body,0,30,420,reply_token&&!demo?94:166,C_BG); lv_obj_set_scrollable(list,true); unsigned row=0;
    for(unsigned i=0;i<alert_count;i++) { lv_obj_t *r=tile(list,0,row++*45,418,42,C_PANEL); bind_action(r,100+i); if(alerts[i].unread) lv_obj_set_style_border_color(r,lv_color_hex(C_ORANGE),0),lv_obj_set_style_border_width(r,1,0); txt(r,10,3,400,16,alerts[i].source,C_TEXT,&lv_font_montserrat_14); txt(r,10,21,400,16,alerts[i].text,C_MUTED,&lv_font_montserrat_12); }
    if(!alert_count) centered(list,0,65,418,20,"No notifications",C_MUTED,&lv_font_montserrat_14);
    if(reply_token&&!demo){txt(body,4,127,412,16,reply_label,C_TEXT,&lv_font_montserrat_12);for(unsigned i=0;i<3;i++){lv_obj_t *r=button(body,i*140,147,136,45,reply_presets[i],C_PANEL,C_TEXT,A_REPLY_0+i,info_online&&!pending_command&&reply_presets[i][0]);lv_label_set_long_mode(r,LV_LABEL_LONG_WRAP);lv_obj_set_style_pad_top(r,3,0);}}
    button(body,0,202,208,38,"Mark all read",C_SOFT,C_TEXT,A_READ,alert_count>0); button(body,212,202,208,38,"Clear All",C_ACTIVE,0xFFFFFF,A_CLEAR,alert_count>0);
}
static void build_settings(void) {
    if(diagnostics) { txt(body,4,2,410,20,"Debug diagnostics",C_TEXT,&lv_font_montserrat_16); log_body=txt(body,4,27,412,174,"",C_TEXT,&lv_font_montserrat_12); lv_label_set_long_mode(log_body,LV_LABEL_LONG_WRAP); button(body,0,202,420,38,"Back",C_SOFT,C_TEXT,A_BACK,true); log_refresh(); return; }
    if(!more) {
        txt(body,4,2,410,20,"Settings",C_TEXT,&lv_font_montserrat_16);
        button(body,0,25,208,38,dark?"Theme: Dark":"Theme: Light",C_PANEL,C_TEXT,A_THEME,true); button(body,212,25,208,38,host_nav_debug()?"Mode: Debug":"Mode: User",C_PANEL,C_TEXT,A_MODE,true);
        button(body,0,67,32,38,"<",C_PANEL,policy==0?C_GREY:C_TEXT,A_POLICY_PREV,true);centered(body,34,78,140,20,policies[policy],C_TEXT,&lv_font_montserrat_12);button(body,176,67,32,38,">",C_PANEL,policy==3?C_GREY:C_TEXT,A_POLICY,true); button(body,212,67,208,38,popups?"Popups: On":"Popups: Off",C_PANEL,C_TEXT,A_POPUP,true);
        if(host_nav_debug()) { button(body,0,109,138,38,demo?"Demo: On":"Demo: Off",C_ACTIVE,0xFFFFFF,A_DEMO,true); button(body,142,109,138,38,"Diagnostics",C_SOFT,C_TEXT,A_DIAG,true); button(body,284,109,136,38,"End demo call",C_SOFT,C_TEXT,A_END,demo); if(demo) {button(body,0,151,138,38,"Call in 3s",C_ORANGE,0xFFFFFF,A_DELAY_CALL,true);button(body,142,151,138,38,"SMS in 3s",C_SOFT,C_TEXT,A_DELAY_MESSAGE,true);button(body,284,151,136,38,"Alert in 3s",C_SOFT,C_TEXT,A_DELAY_PRIORITY,true);} }
        button(body,0,202,420,38,"Device status",C_SOFT,C_TEXT,A_MORE,true); return;
    }
    txt(body,4,2,410,22,"Settings | STM32H7",C_TEXT,&lv_font_montserrat_16);
    const char *const labels[]={"Wi-Fi | Ridcast","Bluetooth","GPS","UART | 921600"};
    const struct button_context *const contexts[]={&ctx_wifi,&ctx_ble,&ctx_gps,&ctx_uart};
    for(unsigned i=0;i<4;i++) { int x=(i%2)*212,y=26+(i/2)*54; lv_obj_t *c=tile(body,x,y,208,50,C_PANEL); txt(c,7,4,194,18,labels[i],C_TEXT,&lv_font_montserrat_14); settings_status[i]=txt(c,7,26,194,18,"--",C_MUTED,&lv_font_montserrat_12); if(host_nav_debug()) { lv_obj_set_clickable(c,true); lv_obj_add_event_cb(c,status_clicked,LV_EVENT_CLICKED,(void*)contexts[i]); } }
    button(body,0,134,208,37,info_online?"Paired phone":"Reset BLE bond",C_SOFT,C_TEXT,A_PAIR_RESET,!info_online&&!demo); button(body,212,134,208,37,"Back to settings",C_ACTIVE,0xFFFFFF,A_BACK,true);
    tile(body,0,175,420,65,C_PANEL); txt(body,8,180,400,18,"System info | v2.0.0-dev.4",C_TEXT,&lv_font_montserrat_14); txt(body,8,202,400,30,"STM32H7B3I-DK | 480 x 272 | Zephyr + LVGL",C_MUTED,&lv_font_montserrat_12);
}
static void apply_shell_theme(void) {
    lv_obj_set_style_text_color(top_speed,lv_color_hex(theme_color(C_TEXT)),0);lv_obj_set_style_text_color(top_fuel,lv_color_hex(theme_color(C_TEXT)),0);lv_obj_set_style_text_color(brand_ride,lv_color_hex(dark?0xE3E8EF:C_ACTIVE),0); lv_obj_set_style_bg_color(root,lv_color_hex(theme_color(C_BG)),0); lv_obj_set_style_bg_color(topbar,lv_color_hex(theme_color(C_PANEL)),0); lv_obj_set_style_bg_color(rail,lv_color_hex(theme_color(C_SOFT)),0);
    lv_obj_set_style_bg_color(popup,lv_color_hex(theme_color(C_PANEL)),0); lv_obj_set_style_text_color(popup_title,lv_color_hex(theme_color(C_TEXT)),0); lv_obj_set_style_text_color(popup_text,lv_color_hex(theme_color(C_TEXT)),0); host_nav_set_theme(dark);
    lv_obj_set_style_bg_color(map_page,lv_color_hex(theme_color(C_MAP)),0); lv_obj_set_style_bg_color(map_footer,lv_color_hex(theme_color(C_PANEL)),0);
    lv_obj_set_style_text_color(speed_label,lv_color_hex(theme_color(C_TEXT)),0); lv_obj_set_style_text_color(coords_label,lv_color_hex(theme_color(C_TEXT)),0); lv_obj_set_style_text_color(heading_label,lv_color_hex(theme_color(C_MUTED)),0); lv_obj_set_style_text_color(map_hint,lv_color_hex(theme_color(C_MUTED)),0);
    for(unsigned i=0;i<UI_TABS;i++) { lv_obj_set_style_bg_color(tabs[i],lv_color_hex(i==selected?C_ACTIVE:theme_color(C_SOFT)),0); lv_obj_set_style_text_color(tab_text[i],lv_color_hex(i==selected?0xFFFFFF:theme_color(C_TEXT)),0); }
}
static void select_page(void) {
    #ifdef CONFIG_RIDECAST_SIMULATION
    sim_gear=sim_fuel=sim_rpm=sim_odo=sim_left=sim_right=sim_fuel_bar=sim_media_bar=sim_media_time=NULL;
#endif
    media_time=media_bar=home_music=headset_label=volume_label=NULL;
    selected=requested; rebuild=false; overlay_order_dirty=true; popup_visible=false; lv_obj_set_hidden(popup,true); if(body) { lv_obj_delete(body); body=NULL; } log_body=NULL; home_speed=home_arc=home_turn=home_eta=home_alert=home_link=NULL; memset(settings_status,0,sizeof(settings_status));
    lv_obj_set_hidden(top_speed,selected==UI_HOME);lv_obj_set_hidden(top_fuel,selected==UI_HOME);lv_obj_set_hidden(map_page,selected!=UI_MAPS); lv_obj_set_hidden(map_footer,selected!=UI_MAPS); apply_shell_theme();
    if(selected==UI_MAPS) return;
    body=tile(root,56,28,420,240,C_BG);
    switch(selected) {case UI_HOME:build_home();break;case UI_CALLS:build_calls();break;case UI_MUSIC:build_music();break;case UI_ALERTS:build_alerts();break;case UI_SETTINGS:build_settings();break;default:break;}
    lv_obj_move_foreground(popup);
}
static void ui_tick(bool gps_ok,int64_t now) {
    info_tick(now);
    if(queued_demo && demo && now>=demo_due) { unsigned a=queued_demo; queued_demo=0; handle_action(a); }
    if(rebuild) select_page();
    char b[40]; snprintf(b,sizeof(b),"%u",unread); update_label(badge,b); lv_obj_set_hidden(badge,!unread);
    if(gps_ok)snprintf(b,sizeof(b),"%u km/h",(unsigned)(((uint64_t)speed_cm_s*36+500)/1000));else strcpy(b,"-- km/h");update_label(top_speed,b);
    if(home_speed) { if(gps_ok) { unsigned sp=(unsigned)(((uint64_t)speed_cm_s*36+500)/1000); snprintf(b,sizeof(b),"%u",sp); lv_arc_set_value(home_arc,MIN(sp,120U)); } else {strcpy(b,"--");lv_arc_set_value(home_arc,0);} update_label(home_speed,b); update_label(home_turn,host_nav_summary()); update_label(home_eta,host_nav_eta()); snprintf(b,sizeof(b),"%u alerts",unread); update_label(home_alert,b); update_label(home_link,uart_ind.state==LINK_UP?"Link online":"Link waiting"); }
    enum link_state states[]={wifi_ind.state,ble_ind.state,gps_ind.state,uart_ind.state};
    for(unsigned i=0;i<4;i++) if(settings_status[i]) { update_label(settings_status[i],link_text(states[i])); lv_obj_set_style_text_color(settings_status[i],lv_color_hex(state_color(states[i])),0); }
    if(log_body) log_refresh();
#ifdef CONFIG_RIDECAST_SIMULATION
    if(now-sim_media_last>=1000) {
        if(demo && playing) sim_play_seconds=(sim_play_seconds+(unsigned)((now-sim_media_last)/1000))%236;
        sim_media_last=now;
    }
    if(demo && sim_media_time) {
        snprintf(b,sizeof(b),"%u:%02u / 3:56",sim_play_seconds/60,sim_play_seconds%60); update_label(sim_media_time,b);
        if(sim_media_bar) lv_obj_set_size(sim_media_bar,1+271*sim_play_seconds/236,6);
    }
    snprintf(b,sizeof(b),"SIM %u%%",sim_values.battery); update_label(sim_battery,b);
    snprintf(b,sizeof(b),"%02u:%02u",(sim_values.minute/60)%12?(sim_values.minute/60)%12:12,sim_values.minute%60); update_label(sim_clock,b);
    snprintf(b,sizeof(b),"Fuel %u%%",sim_values.fuel);update_label(top_fuel,b);
    if(home_speed) {
        snprintf(b,sizeof(b),"%u",sim_values.gear); update_label(sim_gear,sim_values.gear?b:"N");
        snprintf(b,sizeof(b),"%u%%",sim_values.fuel); update_label(sim_fuel,b);
        if(sim_fuel_bar) lv_obj_set_size(sim_fuel_bar,68*sim_values.fuel/100,6);
        snprintf(b,sizeof(b),"RPM %u",sim_values.rpm); update_label(sim_rpm,b);
        snprintf(b,sizeof(b),"SIM | ODO %u.%u km",sim_values.odo_tenths/10,sim_values.odo_tenths%10); update_label(sim_odo,b);
        bool blink=(now/500)%2==0;
        lv_obj_set_style_text_color(sim_left,lv_color_hex(blink&&sim_values.turn==1?C_GREEN:C_GREY),0);
        lv_obj_set_style_text_color(sim_right,lv_color_hex(blink&&sim_values.turn==2?C_GREEN:C_GREY),0);
    }
#endif
    overlay_tick(now);
}
void dashboard_init(void) {
    root=lv_screen_active(); lv_obj_set_style_bg_opa(root,LV_OPA_COVER,0); lv_obj_set_style_text_font(root,&lv_font_montserrat_12,0); lv_obj_set_style_pad_all(root,0,0); lv_obj_set_scrollable(root,false);
    map_page=panel(root,56,24,424,218,C_MAP,0); host_map_init(map_page);
    map_hint=text_label(map_page,10,78,404,46,"Waiting for map\nChoose route in RideCast app",C_MUTED,&lv_font_montserrat_16); lv_obj_set_style_text_align(map_hint,LV_TEXT_ALIGN_CENTER,0);
    vehicle_arrow=lv_line_create(map_page); lv_obj_set_size(vehicle_arrow,26,26); lv_obj_set_style_line_width(vehicle_arrow,3,0); lv_obj_set_style_line_color(vehicle_arrow,lv_color_hex(0x1765D6),0); lv_obj_set_style_line_rounded(vehicle_arrow,true,0); lv_obj_set_clickable(vehicle_arrow,false); lv_obj_set_hidden(vehicle_arrow,true);
    topbar=panel(root,0,0,W,24,C_PANEL,0); brand_ride=txt(topbar,7,3,39,20,"Ride",C_ACTIVE,&lv_font_montserrat_16); txt(topbar,44,3,50,20,"Cast",C_ORANGE,&lv_font_montserrat_16);
    top_speed=txt(topbar,99,4,70,18,"-- km/h",C_ACTIVE,&lv_font_montserrat_12);top_fuel=txt(topbar,173,4,61,18,"Fuel --%",C_ACTIVE,&lv_font_montserrat_12);
    indicator_init(&gps_ind,topbar,236,gps_icon,ARRAY_SIZE(gps_icon),LINK_WAIT,&ctx_gps); indicator_init(&wifi_ind,topbar,268,wifi_icon,ARRAY_SIZE(wifi_icon),LINK_WAIT,&ctx_wifi); indicator_init(&ble_ind,topbar,300,ble_icon,ARRAY_SIZE(ble_icon),LINK_DISABLED,&ctx_ble); indicator_init(&uart_ind,topbar,332,uart_icon,ARRAY_SIZE(uart_icon),LINK_WAIT,&ctx_uart);
    SIM_BIND(sim_battery) phone_battery=txt(topbar,367,4,58,18,LV_SYMBOL_BATTERY_EMPTY " --%",C_GREY,&lv_font_montserrat_12); SIM_BIND(sim_clock) phone_clock=txt(topbar,436,4,42,18,"--:--",C_GREY,&lv_font_montserrat_12);
    host_nav_init(map_page,topbar);
    rail=panel(root,4,28,48,240,C_SOFT,5);
    for(unsigned i=0;i<UI_TABS;i++) { tabs[i]=panel(rail,1,i*40,46,39,C_SOFT,5); bind_action(tabs[i],i); char t[40]; snprintf(t,sizeof(t),"%s\n%s",symbols[i],names[i]); tab_text[i]=centered(tabs[i],0,4,46,32,t,C_TEXT,&lv_font_montserrat_12); }
    call_dot=panel(tabs[UI_CALLS],35,2,9,9,C_GREEN,5);lv_obj_set_hidden(call_dot,true);
    badge=centered(tabs[UI_ALERTS],30,0,16,14,"0",0xFFFFFF,&lv_font_montserrat_12); lv_obj_set_style_bg_color(badge,lv_color_hex(C_ORANGE),0); lv_obj_set_style_bg_opa(badge,LV_OPA_COVER,0);
    map_footer=panel(root,56,242,424,30,C_PANEL,0); panel(map_footer,100,3,1,24,C_BORDER,0); panel(map_footer,145,3,1,24,C_BORDER,0); panel(map_footer,340,3,1,24,C_BORDER,0);
    speed_label=centered(map_footer,0,5,100,22,"-- km/h",C_TEXT,&lv_font_montserrat_16); heading_label=centered(map_footer,101,6,44,18,"--",C_MUTED,&lv_font_montserrat_12);
    bearing_arrow=lv_line_create(map_footer); lv_obj_set_pos(bearing_arrow,110,2); lv_obj_set_size(bearing_arrow,26,26); lv_obj_set_style_line_width(bearing_arrow,3,0); lv_obj_set_style_line_color(bearing_arrow,lv_color_hex(0x1765D6),0); lv_obj_set_style_line_rounded(bearing_arrow,true,0); lv_obj_set_clickable(bearing_arrow,false);
    coords_label=text_label(map_footer,150,1,190,29,"LAT --\nLON --",C_TEXT,&lv_font_montserrat_12); accuracy_label=centered(map_footer,343,6,80,18,"~ -- m",C_MUTED,&lv_font_montserrat_12);
    popup=panel(root,84,40,312,188,C_PANEL,7); popup_title=text_label(popup,12,7,250,20,"STATUS",C_TEXT,&lv_font_montserrat_14); lv_obj_t *close=panel(popup,278,4,28,26,C_SOFT,4); lv_obj_set_clickable(close,true); lv_obj_add_event_cb(close,popup_close,LV_EVENT_CLICKED,NULL); centered(close,0,4,28,18,"X",C_TEXT,&lv_font_montserrat_14); popup_text=text_label(popup,12,32,288,150,"",C_TEXT,&lv_font_montserrat_12); lv_label_set_long_mode(popup_text,LV_LABEL_LONG_WRAP); lv_obj_set_hidden(popup,true);
    modal_shade=panel(root,56,24,424,248,0x101923,0);lv_obj_set_style_bg_opa(modal_shade,128,0);lv_obj_set_clickable(modal_shade,true);lv_obj_set_hidden(modal_shade,true);
    call_overlay=panel(root,56,177,420,91,0xFFF8E8,7);popup_border(call_overlay,C_ORANGE);
    call_title=txt(call_overlay,10,4,400,17,"Incoming call",0x102E50,&lv_font_montserrat_14);
    call_name=txt(call_overlay,10,22,400,23,"Unknown caller",0x102E50,&lv_font_montserrat_16);
    accept_btn=button(call_overlay,8,48,130,37,"Accept",C_GREEN,0xFFFFFF,A_ACCEPT,true);
    reject_btn=button(call_overlay,145,48,130,37,"Reject",C_RED,0xFFFFFF,A_REJECT,true);call_message_btn=button(call_overlay,282,48,130,37,"Message",C_ACTIVE,0xFFFFFF,A_CALL_MESSAGE,true);lv_obj_set_hidden(call_overlay,true);
    call_reply_panel=panel(root,56,174,420,94,0xFFF8E8,7);popup_border(call_reply_panel,C_ORANGE);txt(call_reply_panel,8,3,300,20,"Reject with message",0x102E50,&lv_font_montserrat_14);button(call_reply_panel,333,2,80,23,"Back",C_ACTIVE,0xFFFFFF,A_CALL_BACK,true);for(unsigned i=0;i<3;i++){call_reply_labels[i]=button(call_reply_panel,5+i*138,28,134,60,"Unavailable",C_ACTIVE,0xFFFFFF,A_CALL_SMS_0+i,true);lv_label_set_long_mode(call_reply_labels[i],LV_LABEL_LONG_WRAP);lv_obj_set_style_pad_top(call_reply_labels[i],6,0);}lv_obj_set_hidden(call_reply_panel,true);
    message_overlay=panel(root,56,216,420,52,0xFFF1D6,5);popup_border(message_overlay,C_ORANGE);
    message_text=txt(message_overlay,8,7,396,33,"",0x102E50,&lv_font_montserrat_14);lv_label_set_long_mode(message_text,LV_LABEL_LONG_WRAP);lv_obj_set_hidden(message_overlay,true);
    (void)favorites_load(real_favorites,&real_count);
    select_page(); dashboard_tick();
}

#ifdef CONFIG_RIDECAST_SIMULATION
void dashboard_sim_init(void) { demo=true; sim_media_last=k_uptime_get(); rebuild=true; }
void dashboard_sim_event(enum sim_event event)
{
    if(!demo) return;
    switch(event) {
    case SIM_PLAY: if(!playing) handle_action(A_PLAY); break;
    case SIM_SMS: handle_action(A_MESSAGE); break;
    case SIM_PRIORITY: handle_action(A_PRIORITY); break;
    case SIM_CALL: handle_action(A_CALL); break;
    case SIM_END: handle_action(A_END); break;
    case SIM_NEXT: handle_action(A_NEXT); break;
    }
}
#endif
