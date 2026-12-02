/*
 * RideCast STM32H7 dashboard - agreed 480x272 map-first UI.
 *
 * Implements: dark map viewport, touch status indicators/popups,
 * bottom telemetry, vehicle heading marker and recent route overlay.
 *
 * The geographic map-tile renderer is NOT implemented here. Phase 1 map
 * rendering remains on Windows; this viewport is the H7 integration surface
 * for the later embedded map renderer.
 *
 * Existing public API is preserved: dashboard_init/receive/tick.
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdbool.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <lvgl.h>

#include "dashboard.h"
#include "rc_demo_location.h"

#define W                  480
#define H                  272
#define TOP_H              22
#define BOTTOM_H           40
#define STATUS_ICON_SIZE   16
#define STATUS_BUTTON_W    32
#define STATUS_MAX_STROKES 5U
#define UART_TIMEOUT_MS    6000
#define GPS_STALE_MS       5000U
#define ROUTE_MAX          32U
#define LOG_MAX            6U
#define LOG_LEN            48U

#define C_BG               0x0B1220
#define C_MAP              0x101A28
#define C_PANEL            0x142235
#define C_BORDER           0x29394D
#define C_TEXT             0xE8EFF8
#define C_MUTED            0x94A3B8
#define C_GREEN            0x39DDA6
#define C_AMBER            0xFFC568
#define C_RED              0xF06B6B
#define C_GREY             0x64748B

/* These Wi-Fi event IDs must exist in rc_protocol.h. */
enum link_state
{
    LINK_OFF,
    LINK_WAIT,
    LINK_UP,
    LINK_DISABLED,
    LINK_UNKNOWN
};
enum popup_kind
{
    POP_GPS,
    POP_WIFI,
    POP_BLE,
    POP_UART
};
enum map_action
{
    MAP_ZOOM_IN,
    MAP_ZOOM_OUT,
    MAP_RECENTER
};

struct indicator
{
    lv_obj_t* button;
    lv_obj_t* strokes[STATUS_MAX_STROKES];
    size_t stroke_count;
    enum link_state state;
    uint32_t drawn_color;
};

struct button_context
{
    enum popup_kind kind;
};

static const struct button_context ctx_gps  = { POP_GPS };
static const struct button_context ctx_wifi = { POP_WIFI };
static const struct button_context ctx_ble  = { POP_BLE };
static const struct button_context ctx_uart = { POP_UART };

static struct indicator gps_ind, wifi_ind, ble_ind, uart_ind;

static lv_obj_t *speed_label, *heading_label, *accuracy_label, *coords_label;
static lv_obj_t *map_hint, *route_line, *vehicle_arrow;
static lv_obj_t *popup, *popup_title, *popup_text;

static lv_point_precise_t arrow_points[5];
static lv_point_precise_t route_points[ROUTE_MAX];

static char logs[LOG_MAX][LOG_LEN];
static unsigned log_count, route_count;
static uint32_t rx_count;

static int64_t last_rx = -UART_TIMEOUT_MS;
static int64_t last_fix;

static bool have_fix;
static bool ap_started;
static bool phone_associated;
static bool dhcp_assigned;
static bool tcp_connected;
static bool popup_visible;
static bool follow_vehicle = true;

static uint32_t speed_cm_s, heading_cdeg, accuracy_cm, source_age_ms;
static int32_t latitude_e7, longitude_e7, drawn_heading;
static unsigned zoom_level = 1U;

static int32_t route_lat[ROUTE_MAX];
static int32_t route_lon[ROUTE_MAX];

static char ssid[33]                 = "Ridcast";
static char client_ip[16]            = "--";
static char wifi_stage[48]           = "Waiting for ESP32";
static enum popup_kind current_popup = POP_GPS;

/* ------------------------------------------------------------------------- */
static lv_obj_t* panel(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color, int radius)
{
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_scrollable(o, false);
    return o;
}

static lv_obj_t*
text_label(lv_obj_t* parent, int x, int y, int w, int h, const char* text, uint32_t color, const lv_font_t* font)
{
    lv_obj_t* o = lv_label_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_label_set_text(o, text);
    lv_obj_set_style_text_color(o, lv_color_hex(color), 0);
    if(font != NULL)
        lv_obj_set_style_text_font(o, font, 0);
    return o;
}

static void set_wifi_stage(const char* s)
{
    snprintf(wifi_stage, sizeof(wifi_stage), "%s", s ? s : "Unknown");
}

static uint32_t state_color(enum link_state s)
{
    switch(s)
    {
        case LINK_UP:
            return C_GREEN;
        case LINK_WAIT:
            return C_AMBER;
        case LINK_OFF:
            return C_RED;
        default:
            return C_GREY;
    }
}

/* ------------------------------------------------------------------------- */
/* Touch status popups */
static void popup_close(lv_event_t* e)
{
    (void)e;
    popup_visible = false;
    lv_obj_set_hidden(popup, true);
}

static void popup_refresh(void)
{
    char body[512];
    char recent[300] = "";
    size_t used      = 0U;

    for(unsigned i = 0; i < log_count; ++i)
    {
        int n = snprintf(recent + used, sizeof(recent) - used, "%s%s",
                         i ? "\n" : "", logs[i]);
        if(n < 0 || (size_t)n >= sizeof(recent) - used)
            break;
        used += (size_t)n;
    }

    switch(current_popup)
    {
        case POP_GPS:
        {
            int64_t age = have_fix ? k_uptime_get() - last_fix + source_age_ms : 0;
            char lat[24] = "--", lon[24] = "--";
            if(have_fix)
            {
                int64_t a = latitude_e7, b = longitude_e7;
                const char *sa = "", *sb = "";
                if(a < 0)
                {
                    sa = "-";
                    a  = -a;
                }
                if(b < 0)
                {
                    sb = "-";
                    b  = -b;
                }
                snprintf(lat, sizeof(lat), "%s%" PRId64 ".%07" PRId64, sa,
                         a / 10000000, a % 10000000);
                snprintf(lon, sizeof(lon), "%s%" PRId64 ".%07" PRId64, sb,
                         b / 10000000, b % 10000000);
            }
            snprintf(body, sizeof(body),
                     "GPS: %s\nLAT: %s\nLON: %s\n"
                     "Speed: %" PRIu32 " cm/s\nHeading: %" PRIu32 ".%02" PRIu32
                     " deg\nAccuracy: %" PRIu32 " cm\nAge: %" PRId64 " ms",
                     !have_fix          ? "WAITING" :
                     age < GPS_STALE_MS ? "LIVE" :
                                          "STALE",
                     lat, lon, speed_cm_s, heading_cdeg / 100U,
                     heading_cdeg % 100U, accuracy_cm, age);
            break;
        }
        case POP_WIFI:
            snprintf(body, sizeof(body),
                     "SSID: %s\nStage: %s\nPhone associated: %s\n"
                     "DHCP assigned: %s\nClient IP: %s\nTCP: %s\n"
                     "Recent events (newest first):\n%s",
                     ssid, wifi_stage, phone_associated ? "YES" : "NO",
                     dhcp_assigned ? "YES" : "NO", client_ip,
                     tcp_connected ? "CONNECTED" : "DISCONNECTED",
                     recent[0] ? recent : "No events received");
            break;
        case POP_BLE:
            snprintf(body, sizeof(body), "BLE: %s\nRecent events (newest first):\n%s",
                     ble_ind.state == LINK_UP       ? "CONNECTED" :
                     ble_ind.state == LINK_WAIT     ? "WAITING" :
                     ble_ind.state == LINK_DISABLED ? "DISABLED" :
                     ble_ind.state == LINK_OFF      ? "OFF" :
                                                      "UNKNOWN",
                     recent[0] ? recent : "No events received");
            break;
        case POP_UART:
        default:
            snprintf(body, sizeof(body),
                     "ESP32 to STM32H7 UART\nLink: %s\nBaud: 921600\n"
                     "Received frames: %" PRIu32 "\nLast frame age: %" PRId64
                     " ms\nRecent events (newest first):\n%s",
                     uart_ind.state == LINK_UP      ? "ONLINE" :
                     uart_ind.state == LINK_WAIT    ? "WAITING" :
                     uart_ind.state == LINK_UNKNOWN ? "UNKNOWN" :
                                                      "OFF",
                     rx_count, k_uptime_get() - last_rx,
                     recent[0] ? recent : "No events received");
            break;
    }
    lv_label_set_text(popup_text, body);
}

static void show_popup(enum popup_kind kind)
{
    current_popup = kind;
    popup_visible = true;
    switch(kind)
    {
        case POP_GPS:
            lv_label_set_text(popup_title, "GPS STATUS");
            break;
        case POP_WIFI:
            lv_label_set_text(popup_title, "WI-FI STATUS");
            break;
        case POP_BLE:
            lv_label_set_text(popup_title, "BLUETOOTH STATUS");
            break;
        default:
            lv_label_set_text(popup_title, "UART STATUS");
            break;
    }
    popup_refresh();
    lv_obj_set_hidden(popup, false);
}

static void status_clicked(lv_event_t* e)
{
    if(lv_event_get_code(e) != LV_EVENT_CLICKED)
        return;
    const struct button_context* c = lv_event_get_user_data(e);
    if(c)
        show_popup(c->kind);
}


/* 16 x 16 monochrome line icons. Static points must outlive LVGL lines. */
struct icon_stroke
{
    const lv_point_precise_t* points;
    size_t count;
};

#define ICON_STROKE(p) { (p), ARRAY_SIZE(p) }

/* GPS: universal location pin. */
static const lv_point_precise_t pin_outline[] = {
    { 8, 14 }, { 3, 8 },  { 2, 6 },  { 2, 4 },  { 4, 2 },  { 6, 1 },
    { 10, 1 }, { 12, 2 }, { 14, 4 }, { 14, 6 }, { 13, 8 }, { 8, 14 }
};
static const lv_point_precise_t pin_center[] = { { 8, 3 }, { 10, 4 }, { 10, 6 },
                                                 { 8, 7 }, { 6, 6 },  { 6, 4 },
                                                 { 8, 3 } };
static const struct icon_stroke gps_icon[]   = { ICON_STROKE(pin_outline),
                                                 ICON_STROKE(pin_center) };

/* Wi-Fi: three arcs and a signal dot. */
static const lv_point_precise_t wifi_outer[] = { { 1, 5 }, { 4, 3 }, { 8, 2 }, { 12, 3 }, { 14, 5 } };
static const lv_point_precise_t wifi_middle[] = { { 3, 8 }, { 5, 6 }, { 8, 5 }, { 11, 6 }, { 13, 8 } };
static const lv_point_precise_t wifi_inner[] = { { 5, 10 }, { 8, 8 }, { 11, 10 } };
static const lv_point_precise_t wifi_dot[]  = { { 7, 13 }, { 8, 13 } };
static const struct icon_stroke wifi_icon[] = { ICON_STROKE(wifi_outer),
                                                ICON_STROKE(wifi_middle),
                                                ICON_STROKE(wifi_inner),
                                                ICON_STROKE(wifi_dot) };

/* BLE: Bluetooth rune. */
static const lv_point_precise_t ble_outline[] = { { 4, 4 },  { 12, 11 },
                                                  { 8, 14 }, { 8, 1 },
                                                  { 12, 4 }, { 4, 11 } };
static const struct icon_stroke ble_icon[]    = { ICON_STROKE(ble_outline) };

/* UART: USB-style serial-link symbol. */
static const lv_point_precise_t uart_trunk[] = { { 5, 4 }, { 8, 1 }, { 11, 4 }, { 8, 1 }, { 8, 13 } };
static const lv_point_precise_t uart_left[] = { { 8, 11 }, { 3, 7 }, { 3, 5 } };
static const lv_point_precise_t uart_right[] = { { 8, 9 }, { 13, 6 }, { 13, 4 } };
static const lv_point_precise_t uart_square[] = { { 12, 2 },
                                                  { 14, 2 },
                                                  { 14, 4 },
                                                  { 12, 4 },
                                                  { 12, 2 } };
static const lv_point_precise_t uart_base[] = { { 7, 13 }, { 9, 13 }, { 9, 14 }, { 7, 14 }, { 7, 13 } };
static const struct icon_stroke uart_icon[] = {
    ICON_STROKE(uart_trunk), ICON_STROKE(uart_left), ICON_STROKE(uart_right),
    ICON_STROKE(uart_square), ICON_STROKE(uart_base)
};

BUILD_ASSERT(ARRAY_SIZE(gps_icon) <= STATUS_MAX_STROKES);
BUILD_ASSERT(ARRAY_SIZE(wifi_icon) <= STATUS_MAX_STROKES);
BUILD_ASSERT(ARRAY_SIZE(ble_icon) <= STATUS_MAX_STROKES);
BUILD_ASSERT(ARRAY_SIZE(uart_icon) <= STATUS_MAX_STROKES);

static void indicator_init(struct indicator* i,
                           lv_obj_t* parent,
                           int x,
                           const struct icon_stroke* icon,
                           size_t count,
                           enum link_state initial,
                           const struct button_context* context)
{
    /* Transparent touch target, larger than the visible icon. */
    i->button = lv_btn_create(parent);
    lv_obj_remove_style_all(i->button);
    lv_obj_set_pos(i->button, x, 0);
    lv_obj_set_size(i->button, STATUS_BUTTON_W, TOP_H - 2);
    lv_obj_set_style_bg_opa(i->button, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(i->button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(i->button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(i->button, status_clicked, LV_EVENT_CLICKED, (void*)context);

    i->state        = initial;
    i->drawn_color  = state_color(initial);
    i->stroke_count = count;

    /* Each icon consists of a few line segments; no assets/fonts needed. */
    for(size_t n = 0; n < count; ++n)
    {
        lv_obj_t* line = lv_line_create(i->button);
        lv_obj_remove_style_all(line);
        lv_line_set_points(line, icon[n].points, icon[n].count);
        lv_obj_set_size(line, STATUS_ICON_SIZE, STATUS_ICON_SIZE);
        lv_obj_center(line);
        lv_obj_set_style_line_width(line, 2, 0);
        lv_obj_set_style_line_rounded(line, true, 0);
        lv_obj_set_style_line_opa(line, LV_OPA_COVER, 0);
        lv_obj_set_style_line_color(line, lv_color_hex(i->drawn_color), 0);
        lv_obj_remove_flag(line, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(line, LV_OBJ_FLAG_SCROLLABLE);
        i->strokes[n] = line;
    }
}

static void indicator_tick(struct indicator* i)
{
    uint32_t color = state_color(i->state);
    if(color == i->drawn_color)
        return;

    for(size_t n = 0; n < i->stroke_count; ++n)
    {
        lv_obj_set_style_line_color(i->strokes[n], lv_color_hex(color), 0);
    }
    i->drawn_color = color;
}

/* ------------------------------------------------------------------------- */
/* Map controls and route overlay */
static void map_control_clicked(lv_event_t* e)
{
    if(lv_event_get_code(e) != LV_EVENT_CLICKED)
        return;
    enum map_action a = (enum map_action)(uintptr_t)lv_event_get_user_data(e);
    if(a == MAP_ZOOM_IN && zoom_level < 4U)
        ++zoom_level;
    if(a == MAP_ZOOM_OUT && zoom_level > 1U)
        --zoom_level;
    if(a == MAP_RECENTER)
        follow_vehicle = true;
}

static void map_button(lv_obj_t* parent, int y, const char* caption, enum map_action action)
{
    lv_obj_t* b = lv_btn_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, 0, y);
    lv_obj_set_size(b, 34, 32);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1B2A3A), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 7, 0);
    lv_obj_add_event_cb(b, map_control_clicked, LV_EVENT_CLICKED, (void*)(uintptr_t)action);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, caption);
    lv_obj_center(l);
    lv_obj_set_style_text_color(l, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_16, 0);
}

static void route_add(int32_t lat, int32_t lon)
{
    if(route_count && route_lat[route_count - 1U] == lat && route_lon[route_count - 1U] == lon)
        return;

    if(route_count == ROUTE_MAX)
    {
        memmove(route_lat, route_lat + 1, (ROUTE_MAX - 1U) * sizeof(route_lat[0]));
        memmove(route_lon, route_lon + 1, (ROUTE_MAX - 1U) * sizeof(route_lon[0]));
        --route_count;
    }
    route_lat[route_count] = lat;
    route_lon[route_count] = lon;
    ++route_count;
}

static int32_t clamp_coord(int64_t v)
{
    if(v < -1000)
        return -1000;
    if(v > 1000)
        return 1000;
    return (int32_t)v;
}

static void route_tick(void)
{
    if(!have_fix || route_count < 2U)
        return;

    for(unsigned i = 0; i < route_count; ++i)
    {
        int64_t dx = ((int64_t)route_lon[i] - longitude_e7) * 8 * zoom_level / 100;
        int64_t dy = ((int64_t)route_lat[i] - latitude_e7) * 8 * zoom_level / 100;
        route_points[i].x = clamp_coord(240 + dx);
        route_points[i].y = clamp_coord(132 - dy);
    }
    lv_line_set_points(route_line, route_points, route_count);
}

static void arrow_tick(void)
{
    static const int16_t shape[5][2] = {
        { 0, -19 }, { -12, 13 }, { 0, 7 }, { 12, 13 }, { 0, -19 }
    };
    int32_t deg = drawn_heading / 100;
    int32_t s   = lv_trigo_sin(deg);
    int32_t c   = lv_trigo_sin((deg + 90) % 360);

    for(unsigned i = 0; i < 5U; ++i)
    {
        int32_t x = shape[i][0], y = shape[i][1];
        arrow_points[i].x = 24 + (x * c - y * s) / 32768;
        arrow_points[i].y = 24 + (x * s + y * c) / 32768;
    }
    lv_line_set_points(vehicle_arrow, arrow_points, 5U);
}

/* ------------------------------------------------------------------------- */
static void format_coord(char* out, size_t n, int32_t e7)
{
    int64_t v        = e7;
    const char* sign = "";
    if(v < 0)
    {
        sign = "-";
        v    = -v;
    }
    snprintf(out, n, "%s%" PRId64 ".%07" PRId64, sign, v / 10000000, v % 10000000);
}

static const char* cardinal(uint32_t heading)
{
    static const char* const dirs[] = { "N", "NE", "E", "SE",
                                        "S", "SW", "W", "NW" };
    return dirs[((heading + 2250U) % 36000U) / 4500U];
}

/* ------------------------------------------------------------------------- */
void dashboard_init(void)
{
    lv_obj_t* screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(C_BG), 0);
    lv_obj_set_style_text_font(screen, &lv_font_montserrat_12, 0);
    lv_obj_set_scrollable(screen, false);

    /* Full-screen map viewport. Real geographic tiles are a separate module. */
    panel(screen, 0, 0, W, H, C_MAP, 0);
    map_hint = text_label(screen, 70, 92, 340, 20, "MAP VIEWPORT - TILE RENDERER PENDING",
                          0x718198, &lv_font_montserrat_12);
    lv_obj_set_style_text_align(map_hint, LV_TEXT_ALIGN_CENTER, 0);

    route_line = lv_line_create(screen);
    lv_obj_set_pos(route_line, 0, 0);
    lv_obj_set_size(route_line, W, H);
    lv_obj_set_style_line_width(route_line, 3, 0);
    lv_obj_set_style_line_color(route_line, lv_color_hex(C_GREEN), 0);
    lv_obj_set_style_line_rounded(route_line, true, 0);
    lv_obj_set_clickable(route_line, false);

    vehicle_arrow = lv_line_create(screen);
    lv_obj_set_pos(vehicle_arrow, 216, 108);
    lv_obj_set_size(vehicle_arrow, 48, 48);
    lv_obj_set_style_line_width(vehicle_arrow, 4, 0);
    lv_obj_set_style_line_color(vehicle_arrow, lv_color_hex(C_GREEN), 0);
    lv_obj_set_style_line_rounded(vehicle_arrow, true, 0);
    lv_obj_set_hidden(vehicle_arrow, true);

    lv_obj_t* controls = lv_obj_create(screen);
    lv_obj_remove_style_all(controls);
    lv_obj_set_pos(controls, 436, 91);
    lv_obj_set_size(controls, 34, 108);
    lv_obj_set_scrollable(controls, false);
    map_button(controls, 0, "+", MAP_ZOOM_IN);
    map_button(controls, 38, "-", MAP_ZOOM_OUT);
    map_button(controls, 76, "O", MAP_RECENTER);

    /* Top notification bar: GPS, Wi-Fi, BLE and UART are touch targets. */
    lv_obj_t* top = panel(screen, 6, 3, 468, TOP_H, C_PANEL, 4);
    lv_obj_set_style_border_width(top, 1, 0);
    lv_obj_set_style_border_color(top, lv_color_hex(C_BORDER), 0);
    lv_obj_t* brand =
    text_label(top, 8, 0, 82, 16, "RIDECAST", C_TEXT, &lv_font_montserrat_12);
    lv_obj_align(brand, LV_ALIGN_LEFT_MID, 8, 0);
    (void)brand;

    indicator_init(&gps_ind, top, 334, gps_icon, ARRAY_SIZE(gps_icon), LINK_WAIT, &ctx_gps);
    indicator_init(&wifi_ind, top, 366, wifi_icon, ARRAY_SIZE(wifi_icon),
                   LINK_WAIT, &ctx_wifi);
    indicator_init(&ble_ind, top, 398, ble_icon, ARRAY_SIZE(ble_icon),
                   LINK_DISABLED, &ctx_ble);
    indicator_init(&uart_ind, top, 430, uart_icon, ARRAY_SIZE(uart_icon),
                   LINK_WAIT, &ctx_uart);

    /* Compact two-row telemetry: values above, coordinates below. */
    lv_obj_t* bottom = panel(screen, 6, H - 5 - BOTTOM_H, 468, BOTTOM_H, C_PANEL, 4);
    lv_obj_set_style_border_width(bottom, 1, 0);
    lv_obj_set_style_border_color(bottom, lv_color_hex(C_BORDER), 0);

    speed_label =
    text_label(bottom, 8, 3, 148, 18, "SPD --.- km/h", C_TEXT, &lv_font_montserrat_14);
    heading_label =
    text_label(bottom, 164, 3, 154, 18, "HDG --", C_TEXT, &lv_font_montserrat_14);
    accuracy_label =
    text_label(bottom, 326, 3, 132, 18, "ACC --", C_TEXT, &lv_font_montserrat_14);
    coords_label = text_label(bottom, 8, 22, 450, 15, "LAT --  |  LON --",
                              C_TEXT, &lv_font_montserrat_12);

    /* Compact touch popup over the map; hidden until a status icon is tapped. */
    popup = panel(screen, 91, 49, 298, 151, C_PANEL, 10);
    lv_obj_set_style_border_width(popup, 1, 0);
    lv_obj_set_style_border_color(popup, lv_color_hex(C_BORDER), 0);
    popup_title =
    text_label(popup, 12, 8, 220, 20, "STATUS", C_TEXT, &lv_font_montserrat_14);

    lv_obj_t* close = lv_btn_create(popup);
    lv_obj_remove_style_all(close);
    lv_obj_set_pos(close, 260, 5);
    lv_obj_set_size(close, 27, 25);
    lv_obj_set_style_bg_color(close, lv_color_hex(0x26374B), 0);
    lv_obj_set_style_bg_opa(close, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(close, 5, 0);
    lv_obj_add_event_cb(close, popup_close, LV_EVENT_CLICKED, NULL);
    lv_obj_t* close_text = lv_label_create(close);
    lv_label_set_text(close_text, "X");
    lv_obj_center(close_text);

    popup_text = text_label(popup, 12, 34, 274, 108, "Waiting for status...",
                            C_TEXT, &lv_font_montserrat_12);
    lv_label_set_long_mode(popup_text, LV_LABEL_LONG_WRAP);
    lv_obj_set_hidden(popup, true);

    dashboard_tick();
}

/* ------------------------------------------------------------------------- */
/* Newest-first event log */
static void log_event(const rc_frame_t* frame, const char* message)
{
    if(log_count >= LOG_MAX)
    {
        memmove(logs + 1, logs, (LOG_MAX - 1U) * sizeof(logs[0]));
        log_count = LOG_MAX - 1U;
    }
    else
    {
        memmove(logs + 1, logs, log_count * sizeof(logs[0]));
    }

    snprintf(logs[0], sizeof(logs[0]), "%04lu %02X %.32s",
             (unsigned long)((k_uptime_get() / 1000) % 10000), frame->messageId,
             (message && message[0]) ? message : "event");
    ++log_count;
}

/* ------------------------------------------------------------------------- */
/* UART protocol reception - existing protocol and LOC1 validation retained */
void dashboard_receive(const rc_frame_t* frame)
{
    char message[160];
    size_t len = MIN((size_t)frame->payloadLen, sizeof(message) - 1U);

    for(size_t i = 0; i < len; ++i)
    {
        uint8_t ch = frame->payload[i];
        message[i] = (ch >= 32U && ch <= 126U) ? (char)ch : '.';
    }
    message[len] = '\0';

    last_rx = k_uptime_get();
    ++rx_count;
    uart_ind.state = LINK_UP;

    if(frame->type == eRcTypeStatus && frame->messageId != eRcMsgPong)
    {
        log_event(frame, message);
    }

    if(frame->type == eRcTypeStatus)
    {
        if(frame->messageId == eRcMsgWifiGetConfig &&
           frame->transport == RC_TRANSPORT_WIFI && strncmp(message, "SSID=", 5) == 0)
        {
            const char* end = strstr(message + 5, " IP=");
            if(end && end > message + 5 && (size_t)(end - (message + 5)) < sizeof(ssid))
            {
                size_t n = (size_t)(end - (message + 5));
                memcpy(ssid, message + 5, n);
                ssid[n] = '\0';
            }
        }

        struct indicator* item = frame->transport == RC_TRANSPORT_WIFI ? &wifi_ind :
                                 frame->transport == RC_TRANSPORT_BLE ? &ble_ind :
                                                                        NULL;

        if(item)
        {
            switch(frame->messageId)
            {
                case eRcMsgWifiApStarted:
                    ap_started       = true;
                    phone_associated = false;
                    dhcp_assigned    = false;
                    tcp_connected    = false;
                    snprintf(client_ip, sizeof(client_ip), "--");
                    wifi_ind.state = LINK_WAIT;
                    set_wifi_stage("AP started; waiting for phone");
                    break;

                case eRcMsgWifiApStartFailed:
                    ap_started       = false;
                    phone_associated = false;
                    dhcp_assigned    = false;
                    tcp_connected    = false;
                    snprintf(client_ip, sizeof(client_ip), "--");
                    wifi_ind.state = LINK_OFF;
                    set_wifi_stage("AP start failed");
                    break;

                case eRcMsgWifiClientAssociated:
                    phone_associated = true;
                    dhcp_assigned    = false;
                    wifi_ind.state   = LINK_WAIT;
                    set_wifi_stage("Phone joined; waiting for DHCP");
                    break;

                case eRcMsgWifiClientDisconnected:
                    phone_associated = false;
                    dhcp_assigned    = false;
                    tcp_connected    = false;
                    snprintf(client_ip, sizeof(client_ip), "--");
                    wifi_ind.state = ap_started ? LINK_WAIT : LINK_OFF;
                    set_wifi_stage("Phone left Wi-Fi");
                    break;

                case eRcMsgWifiDhcpAssigned:
                    dhcp_assigned  = true;
                    wifi_ind.state = LINK_UP;
                    if(strncmp(message, "Client IP=", 10) == 0)
                    {
                        snprintf(client_ip, sizeof(client_ip), "%.15s", message + 10);
                    }
                    set_wifi_stage("DHCP IP assigned");
                    break;

                case eRcMsgWifiApStopped:
                    ap_started       = false;
                    phone_associated = false;
                    dhcp_assigned    = false;
                    tcp_connected    = false;
                    snprintf(client_ip, sizeof(client_ip), "--");
                    wifi_ind.state = LINK_OFF;
                    set_wifi_stage("AP stopped");
                    break;

                case eRcMsgConnected:
                    item->state = LINK_UP;
                    if(item == &wifi_ind)
                    {
                        tcp_connected = true;
                        set_wifi_stage("TCP application connected");
                    }
                    break;

                case eRcMsgDisconnected:
                    if(item == &wifi_ind)
                    {
                        tcp_connected  = false;
                        wifi_ind.state = dhcp_assigned    ? LINK_UP :
                                         phone_associated ? LINK_WAIT :
                                         ap_started       ? LINK_WAIT :
                                                            LINK_OFF;
                        set_wifi_stage("TCP disconnected");
                    }
                    else if(item->state != LINK_DISABLED && item->state != LINK_OFF)
                    {
                        item->state = LINK_WAIT;
                    }
                    break;

                case eRcMsgConnectionFailed:
                    if(item == &wifi_ind)
                    {
                        tcp_connected  = false;
                        wifi_ind.state = dhcp_assigned    ? LINK_UP :
                                         phone_associated ? LINK_WAIT :
                                         ap_started       ? LINK_WAIT :
                                                            LINK_OFF;
                        set_wifi_stage("Connection failed");
                    }
                    else
                    {
                        item->state = LINK_OFF;
                    }
                    break;

                case eRcMsgReconnecting:
                    item->state = LINK_WAIT;
                    if(item == &wifi_ind)
                        set_wifi_stage("Reconnecting");
                    break;

                case eRcMsgWifiStatus:
                case eRcMsgBleStatus:
                    if(strstr(message, "disabled"))
                    {
                        item->state = LINK_DISABLED;
                        if(item == &wifi_ind)
                            set_wifi_stage("Wi-Fi disabled");
                    }
                    else if(strstr(message, "down"))
                    {
                        item->state = LINK_OFF;
                        if(item == &wifi_ind)
                        {
                            ap_started       = false;
                            phone_associated = false;
                            dhcp_assigned    = false;
                            tcp_connected    = false;
                            set_wifi_stage("AP down");
                        }
                    }
                    else if(strstr(message, "disconnected") ||
                            strstr(message, "reconnecting") || strstr(message, "searching"))
                    {
                        item->state = LINK_WAIT;
                    }
                    else if(strstr(message, "AP ready"))
                    {
                        ap_started  = true;
                        item->state = dhcp_assigned ? LINK_UP : LINK_WAIT;
                        if(item == &wifi_ind && !phone_associated)
                            set_wifi_stage("AP ready; waiting for phone");
                    }
                    else if(strstr(message, "connected"))
                    {
                        item->state = LINK_UP;
                    }
                    break;

                default:
                    break;
            }
        }
    }

    if(frame->type == eRcTypeData && frame->messageId == eRcMsgSendData &&
       frame->transport == RC_TRANSPORT_WIFI &&
       rc_demo_location_valid(frame->payload, frame->payloadLen))
    {
        int32_t lat, lon;
        uint32_t speed, heading, accuracy, age;

        if(sscanf(message, "LOC1,%" SCNd32 ",%" SCNd32 ",%" SCNu32 ",%" SCNu32 ",%" SCNu32 ",%" SCNu32,
                  &lat, &lon, &speed, &heading, &accuracy, &age) == 6)
        {
            latitude_e7   = lat;
            longitude_e7  = lon;
            speed_cm_s    = speed;
            heading_cdeg  = heading;
            accuracy_cm   = accuracy;
            source_age_ms = age;
            last_fix      = last_rx;
            have_fix      = true;
            route_add(lat, lon);
            wifi_ind.state = LINK_UP;
            set_wifi_stage("GPS data received");
        }
    }
}

/* ------------------------------------------------------------------------- */
/* Periodic LVGL update */
void dashboard_tick(void)
{
    int64_t now  = k_uptime_get();
    bool uart_ok = (now - last_rx) < UART_TIMEOUT_MS;
    bool gps_ok = have_fix && uart_ok && ((now - last_fix + source_age_ms) < GPS_STALE_MS);

    uart_ind.state = uart_ok ? LINK_UP : (rx_count == 0U ? LINK_WAIT : LINK_UNKNOWN);
    gps_ind.state = gps_ok ? LINK_UP : LINK_WAIT;

    /* If H7 loses UART, remote Wi-Fi/BLE state is unknown, not "AP off". */
    if(!uart_ok && rx_count != 0U)
    {
        wifi_ind.state = LINK_UNKNOWN;
        ble_ind.state  = LINK_UNKNOWN;
    }

    indicator_tick(&gps_ind);
    indicator_tick(&wifi_ind);
    indicator_tick(&ble_ind);
    indicator_tick(&uart_ind);

    if(gps_ok)
    {
        uint32_t speed_tenths = (uint32_t)(((uint64_t)speed_cm_s * 36U + 50U) / 100U);
        char lat[24], lon[24];

        lv_label_set_text_fmt(speed_label, "SPD %" PRIu32 ".%" PRIu32 " km/h",
                              speed_tenths / 10U, speed_tenths % 10U);
        lv_label_set_text_fmt(heading_label, "HDG %s %03" PRIu32 " deg",
                              cardinal(heading_cdeg), heading_cdeg / 100U);
        lv_label_set_text_fmt(accuracy_label, "ACC %" PRIu32 ".%02" PRIu32 " m",
                              accuracy_cm / 100U, accuracy_cm % 100U);

        format_coord(lat, sizeof(lat), latitude_e7);
        format_coord(lon, sizeof(lon), longitude_e7);
        lv_label_set_text_fmt(coords_label, "LAT %s   |   LON %s", lat, lon);

        int32_t delta = ((int32_t)heading_cdeg - drawn_heading + 54000) % 36000 - 18000;
        drawn_heading = (drawn_heading + delta / 3 + 36000) % 36000;

        lv_obj_set_style_text_color(speed_label, lv_color_hex(C_TEXT), 0);
        lv_obj_set_style_text_color(accuracy_label, lv_color_hex(C_GREEN), 0);
        lv_obj_set_hidden(vehicle_arrow, false);
    }
    else
    {
        lv_label_set_text(speed_label, "SPD --.- km/h");
        lv_label_set_text(heading_label, "HDG --");
        lv_label_set_text(accuracy_label, have_fix ? "ACC STALE" : "ACC WAITING");
        lv_obj_set_style_text_color(accuracy_label, lv_color_hex(C_AMBER), 0);
        if(!have_fix)
        {
            lv_label_set_text(coords_label, "LAT --   |   LON --");
            lv_obj_set_hidden(vehicle_arrow, true);
        }
    }

    if(follow_vehicle && have_fix)
        route_tick();
    arrow_tick();

    if(popup_visible)
        popup_refresh();
}
