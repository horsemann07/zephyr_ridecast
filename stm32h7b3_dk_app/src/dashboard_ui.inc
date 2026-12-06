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
                 A_DELAY_CALL, A_DELAY_MESSAGE, A_DELAY_PRIORITY };
static lv_obj_t *root, *topbar, *body, *tabs[UI_TABS], *tab_text[UI_TABS], *badge;
static lv_obj_t *home_speed, *home_arc, *home_turn, *home_eta, *home_alert, *home_link;
static lv_obj_t *settings_status[4];
static lv_obj_t *brand_ride, *call_overlay, *call_title, *call_name, *accept_btn, *reject_btn, *message_overlay, *message_text;
static enum ui_tab selected=UI_HOME, requested=UI_HOME;
static bool rebuild, more, diagnostics, dark, demo, popups=true, playing;
static unsigned policy, call_state, track, unread, alert_count, message_priority;
static int64_t message_until, demo_due;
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
static void overlay_tick(int64_t now) {
    lv_obj_set_hidden(call_overlay, !(demo && call_state && calls_allowed()));
    lv_obj_set_hidden(message_overlay, !(demo && !(call_state && calls_allowed()) && messages_allowed() && now<message_until));
    if(demo && call_state && calls_allowed()) lv_obj_move_foreground(call_overlay);
    else if(demo && message_until>now && messages_allowed()) lv_obj_move_foreground(message_overlay);
}
static void demo_alert_add(bool priority) {
    if(alert_count==ARRAY_SIZE(alerts)) { if(alerts[alert_count-1].unread) --unread; --alert_count; }
    memmove(alerts+1,alerts,alert_count*sizeof(alerts[0])); ++alert_count; ++unread;
    alerts[0].unread=true; alerts[0].priority=priority;
    snprintf(alerts[0].source,sizeof(alerts[0].source),"%s",priority?"WhatsApp":"SMS");
    snprintf(alerts[0].text,sizeof(alerts[0].text),"%s",priority?"DEMO: Priority message":"DEMO: New message");
    int64_t now=k_uptime_get();
    if(!(call_state && calls_allowed()) && messages_allowed() && (now>=message_until || (unsigned)priority>=message_priority)) {
        message_priority=priority; message_until=now+1000;
        lv_label_set_text(message_text,priority?"DEMO  |  Priority WhatsApp message":"DEMO  |  New SMS message");
    }
}
static void handle_action(uintptr_t a) {
    if(a<UI_TABS) { requested=(enum ui_tab)a; more=false; diagnostics=false; rebuild=true; return; }
#ifdef CONFIG_RIDECAST_SIMULATION
    if(a==A_PREV || a==A_NEXT) sim_play_seconds=0;
#endif
    switch(a) {
    case A_MORE: more=true; diagnostics=false; break;
    case A_BACK: more=false; diagnostics=false; break;
    case A_THEME: dark=!dark; break;
    case A_MODE: host_nav_set_debug(!host_nav_debug()); if(!host_nav_debug()) { demo=false; call_state=0; unread=alert_count=0; message_until=0; playing=false; diagnostics=false; } break;
    case A_POLICY: policy=(policy+1)%4; message_until=0; if(!calls_allowed()) call_state=0; break;
    case A_POPUP: popups=!popups; message_until=0; if(!calls_allowed()) call_state=0; break;
    case A_DIAG: if(host_nav_debug()) { diagnostics=true; more=false; } break;
    case A_DEMO: if(host_nav_debug()) { demo=!demo; if(!demo) {call_state=0; unread=alert_count=0; message_until=0; playing=false;} } break;
    case A_CALL: if(demo && calls_allowed()) { call_state=1; message_until=0; lv_label_set_text(call_title,"DEMO - Incoming call"); lv_label_set_text(call_name,"Alex | Demo contact"); lv_obj_set_hidden(accept_btn,false); lv_obj_set_hidden(reject_btn,false); } break;
    case A_MESSAGE: if(demo) demo_alert_add(false); break;
    case A_PRIORITY: if(demo) demo_alert_add(true); break;
    case A_ACCEPT: if(demo && call_state==1) {call_state=2; lv_label_set_text(call_title,"DEMO - Active call"); lv_obj_set_hidden(accept_btn,true); lv_obj_set_hidden(reject_btn,true); } break;
    case A_REJECT: case A_END: call_state=0; break;
    case A_DELAY_CALL: case A_DELAY_MESSAGE: case A_DELAY_PRIORITY:
        if(demo) { queued_demo=a==A_DELAY_CALL?A_CALL:a==A_DELAY_MESSAGE?A_MESSAGE:A_PRIORITY; demo_due=k_uptime_get()+3000; } break;
    case A_CLEAR: unread=alert_count=0; message_until=0; break;
    case A_PLAY: if(demo) playing=!playing; break;
    case A_PREV: if(demo) track=(track+2)%3; break;
    case A_NEXT: if(demo) track=(track+1)%3; break;
    case A_READ: for(unsigned i=0;i<alert_count;i++) alerts[i].unread=false; unread=0; break;
    default: if(a>=100 && a<100+alert_count) { unsigned i=a-100; if(alerts[i].unread) {alerts[i].unread=false; --unread;} } break;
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
    lv_obj_t *music=tile(body,194,194,226,46,C_PANEL); bind_action(music,UI_MUSIC); txt(music,8,5,210,17,demo?tracks[track]:"No media",C_TEXT,&lv_font_montserrat_14); txt(music,8,25,210,16,demo?"DEMO playback":"Phone media not connected",C_MUTED,&lv_font_montserrat_12);
}
static void build_calls(void) {
    tile(body,0,0,420,40,C_NAVY); txt(body,10,4,400,18,demo?"DEMO | Favorite contacts (10)":"Favorite contacts",0xFFFFFF,&lv_font_montserrat_16); txt(body,10,23,400,16,"Phone sync / headset unavailable",0xB7C5D5,&lv_font_montserrat_12);
    if(!demo) { centered(body,0,88,420,20,"No favorites synced",C_TEXT,&lv_font_montserrat_16); button(body,155,128,110,36,"Call",C_SOFT,C_MUTED,A_NORMAL,false); return; }
    lv_obj_t *list=tile(body,0,44,420,168,C_BG); lv_obj_set_scrollable(list,true);
    for(unsigned i=0;i<10;i++) { int x=(i%2)*210,y=(i/2)*56; lv_obj_t *c=tile(list,x,y,206,52,C_PANEL); char num[25]; snprintf(num,sizeof(num),"+91 XXXXX XXX%02u",i+1); txt(c,7,5,148,17,favorites[i],C_TEXT,&lv_font_montserrat_14); txt(c,7,25,148,17,num,C_MUTED,&lv_font_montserrat_12); button(c,157,8,43,36,LV_SYMBOL_CALL,C_ORANGE,0xFFFFFF,A_NORMAL,false); }
    centered(body,0,216,420,18,"Demo list only - no phone calls or flash writes",C_MUTED,&lv_font_montserrat_12);
}
static void build_music(void) {
    lv_obj_t *c=tile(body,0,0,420,164,C_NAVY); tile(c,10,10,110,110,C_ACTIVE); centered(c,10,47,110,40,LV_SYMBOL_AUDIO,0xFFFFFF,&lv_font_montserrat_20);
    txt(c,132,12,280,28,demo?tracks[track]:"No media session",0xFFFFFF,&lv_font_montserrat_20); txt(c,132,43,280,18,demo?"DEMO | Navyantra Beats":"Phone media unavailable",0xB7C5D5,&lv_font_montserrat_12);
    tile(c,132,72,272,6,0x385675); if(demo) { SIM_BIND(sim_media_bar) tile(c,132,72,92,6,C_ORANGE); }
    SIM_BIND(sim_media_time) txt(c,132,84,270,17,demo?"1:24 / 3:56":"--:-- / --:--",0xFFFFFF,&lv_font_montserrat_12);
    button(c,132,113,83,40,LV_SYMBOL_PREV,C_ACTIVE,0xFFFFFF,A_PREV,demo); button(c,221,113,89,40,playing?LV_SYMBOL_PAUSE:LV_SYMBOL_PLAY,C_ORANGE,0xFFFFFF,A_PLAY,demo); button(c,316,113,88,40,LV_SYMBOL_NEXT,C_ACTIVE,0xFFFFFF,A_NEXT,demo);
    tile(body,0,168,208,72,C_PANEL); txt(body,8,176,192,18,"Helmet audio",C_TEXT,&lv_font_montserrat_14); txt(body,8,198,192,18,"Unknown - phone routes audio",C_MUTED,&lv_font_montserrat_12);
    tile(body,212,168,208,72,C_PANEL); txt(body,220,176,192,18,"Volume / source",C_TEXT,&lv_font_montserrat_14); txt(body,220,198,192,18,"-- / unavailable",C_MUTED,&lv_font_montserrat_12);
}
static void build_alerts(void) {
    char t[48]; snprintf(t,sizeof(t),"Alerts (%u unread)%s",unread,demo?" | DEMO":""); txt(body,5,4,410,24,t,C_TEXT,&lv_font_montserrat_16);
    lv_obj_t *list=tile(body,0,30,420,166,C_BG); lv_obj_set_scrollable(list,true); unsigned row=0;
    for(unsigned pass=0;pass<3;pass++) for(unsigned i=0;i<alert_count;i++) if((pass==0 && alerts[i].unread && alerts[i].priority) || (pass==1 && alerts[i].unread && !alerts[i].priority) || (pass==2 && !alerts[i].unread)) { lv_obj_t *r=tile(list,0,row++*45,418,42,C_PANEL); bind_action(r,100+i); if(alerts[i].unread) lv_obj_set_style_border_color(r,lv_color_hex(C_ORANGE),0),lv_obj_set_style_border_width(r,1,0); txt(r,10,3,400,16,alerts[i].source,C_TEXT,&lv_font_montserrat_14); txt(r,10,21,400,16,alerts[i].text,C_MUTED,&lv_font_montserrat_12); }
    if(!alert_count) centered(list,0,65,418,20,"No notifications",C_MUTED,&lv_font_montserrat_14);
    button(body,0,202,208,38,"Mark all read",C_SOFT,C_TEXT,A_READ,alert_count>0); button(body,212,202,208,38,"Clear All",C_ACTIVE,0xFFFFFF,A_CLEAR,alert_count>0);
}
static void build_settings(void) {
    if(diagnostics) { txt(body,4,2,410,20,"Debug diagnostics",C_TEXT,&lv_font_montserrat_16); log_body=txt(body,4,27,412,174,"",C_TEXT,&lv_font_montserrat_12); lv_label_set_long_mode(log_body,LV_LABEL_LONG_WRAP); button(body,0,202,420,38,"Back",C_SOFT,C_TEXT,A_BACK,true); log_refresh(); return; }
    if(more) {
        txt(body,4,2,410,20,"More settings",C_TEXT,&lv_font_montserrat_16);
        button(body,0,25,208,38,dark?"Theme: Dark":"Theme: Light",C_PANEL,C_TEXT,A_THEME,true); button(body,212,25,208,38,host_nav_debug()?"Mode: Debug":"Mode: User",C_PANEL,C_TEXT,A_MODE,true);
        button(body,0,67,208,38,policies[policy],C_PANEL,C_TEXT,A_POLICY,true); button(body,212,67,208,38,popups?"Popups: On":"Popups: Off",C_PANEL,C_TEXT,A_POPUP,true);
        if(host_nav_debug()) { button(body,0,109,138,38,demo?"Demo: On":"Demo: Off",C_ACTIVE,0xFFFFFF,A_DEMO,true); button(body,142,109,138,38,"Diagnostics",C_SOFT,C_TEXT,A_DIAG,true); button(body,284,109,136,38,"End demo call",C_SOFT,C_TEXT,A_END,demo); if(demo) {button(body,0,151,138,38,"Call in 3s",C_ORANGE,0xFFFFFF,A_DELAY_CALL,true);button(body,142,151,138,38,"SMS in 3s",C_SOFT,C_TEXT,A_DELAY_MESSAGE,true);button(body,284,151,136,38,"Alert in 3s",C_SOFT,C_TEXT,A_DELAY_PRIORITY,true);} }
        button(body,0,202,420,38,"Back",C_SOFT,C_TEXT,A_BACK,true); return;
    }
    txt(body,4,2,410,22,"Settings | STM32H7",C_TEXT,&lv_font_montserrat_16);
    const char *const labels[]={"Wi-Fi | Ridcast","Bluetooth","GPS","UART | 921600"};
    const struct button_context *const contexts[]={&ctx_wifi,&ctx_ble,&ctx_gps,&ctx_uart};
    for(unsigned i=0;i<4;i++) { int x=(i%2)*212,y=26+(i/2)*54; lv_obj_t *c=tile(body,x,y,208,50,C_PANEL); txt(c,7,4,194,18,labels[i],C_TEXT,&lv_font_montserrat_14); settings_status[i]=txt(c,7,26,194,18,"--",C_MUTED,&lv_font_montserrat_12); if(host_nav_debug()) { lv_obj_set_clickable(c,true); lv_obj_add_event_cb(c,status_clicked,LV_EVENT_CLICKED,(void*)contexts[i]); } }
    button(body,0,134,208,37,"Pair phone (later)",C_SOFT,C_MUTED,A_NORMAL,false); button(body,212,134,208,37,"More settings",C_ACTIVE,0xFFFFFF,A_MORE,true);
    tile(body,0,175,420,65,C_PANEL); txt(body,8,180,400,18,"System info | v1.4.0-dev",C_TEXT,&lv_font_montserrat_14); txt(body,8,202,400,30,"STM32H7B3I-DK | 480 x 272 | Zephyr + LVGL",C_MUTED,&lv_font_montserrat_12);
}
static void apply_shell_theme(void) {
    lv_obj_set_style_text_color(brand_ride,lv_color_hex(dark?0xE3E8EF:C_ACTIVE),0); lv_obj_set_style_bg_color(root,lv_color_hex(theme_color(C_BG)),0); lv_obj_set_style_bg_color(topbar,lv_color_hex(theme_color(C_PANEL)),0); lv_obj_set_style_bg_color(rail,lv_color_hex(theme_color(C_SOFT)),0);
    lv_obj_set_style_bg_color(popup,lv_color_hex(theme_color(C_PANEL)),0); lv_obj_set_style_text_color(popup_title,lv_color_hex(theme_color(C_TEXT)),0); lv_obj_set_style_text_color(popup_text,lv_color_hex(theme_color(C_TEXT)),0); host_nav_set_theme(dark);
    lv_obj_set_style_bg_color(map_page,lv_color_hex(theme_color(C_MAP)),0); lv_obj_set_style_bg_color(map_footer,lv_color_hex(theme_color(C_PANEL)),0);
    lv_obj_set_style_text_color(speed_label,lv_color_hex(theme_color(C_TEXT)),0); lv_obj_set_style_text_color(coords_label,lv_color_hex(theme_color(C_TEXT)),0); lv_obj_set_style_text_color(heading_label,lv_color_hex(theme_color(C_MUTED)),0); lv_obj_set_style_text_color(map_hint,lv_color_hex(theme_color(C_MUTED)),0);
    for(unsigned i=0;i<UI_TABS;i++) { lv_obj_set_style_bg_color(tabs[i],lv_color_hex(i==selected?C_ACTIVE:theme_color(C_SOFT)),0); lv_obj_set_style_text_color(tab_text[i],lv_color_hex(i==selected?0xFFFFFF:theme_color(C_TEXT)),0); }
}
static void select_page(void) {
    #ifdef CONFIG_RIDECAST_SIMULATION
    sim_gear=sim_fuel=sim_rpm=sim_odo=sim_left=sim_right=sim_fuel_bar=sim_media_bar=sim_media_time=NULL;
#endif
    selected=requested; rebuild=false; popup_visible=false; lv_obj_set_hidden(popup,true); if(body) { lv_obj_delete(body); body=NULL; } log_body=NULL; home_speed=home_arc=home_turn=home_eta=home_alert=home_link=NULL; memset(settings_status,0,sizeof(settings_status));
    lv_obj_set_hidden(map_page,selected!=UI_MAPS); lv_obj_set_hidden(map_footer,selected!=UI_MAPS); apply_shell_theme();
    if(selected==UI_MAPS) return;
    body=tile(root,56,28,420,240,C_BG);
    switch(selected) {case UI_HOME:build_home();break;case UI_CALLS:build_calls();break;case UI_MUSIC:build_music();break;case UI_ALERTS:build_alerts();break;case UI_SETTINGS:build_settings();break;default:break;}
    lv_obj_move_foreground(call_overlay); lv_obj_move_foreground(message_overlay); lv_obj_move_foreground(popup);
}
static void ui_tick(bool gps_ok,int64_t now) {
    if(queued_demo && demo && now>=demo_due) { unsigned a=queued_demo; queued_demo=0; handle_action(a); }
    if(rebuild) select_page();
    char b[40]; snprintf(b,sizeof(b),"%u",unread); update_label(badge,b); lv_obj_set_hidden(badge,!unread);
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
    snprintf(b,sizeof(b),"%02u:%02u",sim_values.minute/60,sim_values.minute%60); update_label(sim_clock,b);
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
    indicator_init(&gps_ind,topbar,236,gps_icon,ARRAY_SIZE(gps_icon),LINK_WAIT,&ctx_gps); indicator_init(&wifi_ind,topbar,268,wifi_icon,ARRAY_SIZE(wifi_icon),LINK_WAIT,&ctx_wifi); indicator_init(&ble_ind,topbar,300,ble_icon,ARRAY_SIZE(ble_icon),LINK_DISABLED,&ctx_ble); indicator_init(&uart_ind,topbar,332,uart_icon,ARRAY_SIZE(uart_icon),LINK_WAIT,&ctx_uart);
    SIM_BIND(sim_battery) txt(topbar,367,4,58,18,LV_SYMBOL_BATTERY_EMPTY " --%",C_GREY,&lv_font_montserrat_12); SIM_BIND(sim_clock) txt(topbar,436,4,42,18,"--:--",C_GREY,&lv_font_montserrat_12);
    host_nav_init(map_page,topbar);
    rail=panel(root,4,28,48,240,C_SOFT,5);
    for(unsigned i=0;i<UI_TABS;i++) { tabs[i]=panel(rail,1,i*40,46,39,C_SOFT,5); bind_action(tabs[i],i); char t[40]; snprintf(t,sizeof(t),"%s\n%s",symbols[i],names[i]); tab_text[i]=centered(tabs[i],0,4,46,32,t,C_TEXT,&lv_font_montserrat_12); }
    badge=centered(tabs[UI_ALERTS],30,0,16,14,"0",0xFFFFFF,&lv_font_montserrat_12); lv_obj_set_style_bg_color(badge,lv_color_hex(C_ORANGE),0); lv_obj_set_style_bg_opa(badge,LV_OPA_COVER,0);
    map_footer=panel(root,56,242,424,30,C_PANEL,0); panel(map_footer,100,3,1,24,C_BORDER,0); panel(map_footer,145,3,1,24,C_BORDER,0); panel(map_footer,340,3,1,24,C_BORDER,0);
    speed_label=centered(map_footer,0,5,100,22,"-- km/h",C_TEXT,&lv_font_montserrat_16); heading_label=centered(map_footer,101,6,44,18,"--",C_MUTED,&lv_font_montserrat_12);
    bearing_arrow=lv_line_create(map_footer); lv_obj_set_pos(bearing_arrow,110,2); lv_obj_set_size(bearing_arrow,26,26); lv_obj_set_style_line_width(bearing_arrow,3,0); lv_obj_set_style_line_color(bearing_arrow,lv_color_hex(0x1765D6),0); lv_obj_set_style_line_rounded(bearing_arrow,true,0); lv_obj_set_clickable(bearing_arrow,false);
    coords_label=text_label(map_footer,150,1,190,29,"LAT --\nLON --",C_TEXT,&lv_font_montserrat_12); accuracy_label=centered(map_footer,343,6,80,18,"~ -- m",C_MUTED,&lv_font_montserrat_12);
    popup=panel(root,84,40,312,188,C_PANEL,7); popup_title=text_label(popup,12,7,250,20,"STATUS",C_TEXT,&lv_font_montserrat_14); lv_obj_t *close=panel(popup,278,4,28,26,C_SOFT,4); lv_obj_set_clickable(close,true); lv_obj_add_event_cb(close,popup_close,LV_EVENT_CLICKED,NULL); centered(close,0,4,28,18,"X",C_TEXT,&lv_font_montserrat_14); popup_text=text_label(popup,12,32,288,150,"",C_TEXT,&lv_font_montserrat_12); lv_label_set_long_mode(popup_text,LV_LABEL_LONG_WRAP); lv_obj_set_hidden(popup,true);
    call_overlay=panel(root,60,78,412,83,C_NAVY,7); call_title=txt(call_overlay,8,5,250,18,"DEMO - Incoming call",0xFFFFFF,&lv_font_montserrat_14); call_name=txt(call_overlay,8,30,250,22,"Alex | Demo contact",0xFFFFFF,&lv_font_montserrat_16); accept_btn=button(call_overlay,254,7,74,40,LV_SYMBOL_CALL,C_GREEN,0xFFFFFF,A_ACCEPT,true); reject_btn=button(call_overlay,332,7,74,40,LV_SYMBOL_CLOSE,C_RED,0xFFFFFF,A_REJECT,true); button(call_overlay,254,49,152,30,"End / dismiss",C_ACTIVE,0xFFFFFF,A_END,true); lv_obj_set_hidden(call_overlay,true);
    message_overlay=panel(root,60,25,412,33,C_NAVY,5); message_text=txt(message_overlay,7,8,398,20,"",0xFFFFFF,&lv_font_montserrat_14); lv_obj_set_hidden(message_overlay,true);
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
