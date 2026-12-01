/* 480x272 RideCast receiver dashboard. No simulated telemetry. */
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

#include <zephyr/kernel.h>
#include <lvgl.h>

#include "dashboard.h"
#include "rc_demo_location.h"

/*
 * The following Wi-Fi event IDs must also exist in rc_protocol.h:
 *   eRcMsgWifiApStarted          = 0x15
 *   eRcMsgWifiApStartFailed      = 0x16
 *   eRcMsgWifiClientAssociated   = 0x17
 *   eRcMsgWifiClientDisconnected = 0x18
 *   eRcMsgWifiDhcpAssigned       = 0x19
 *   eRcMsgWifiApStopped          = 0x1A
 */

enum link_state
{
    LINK_OFF,
    LINK_WAIT,
    LINK_UP,
    LINK_DISABLED,
    LINK_UNKNOWN
};

struct indicator
{
    lv_obj_t* label;
    lv_obj_t* bars[3];
    enum link_state state;
};

static struct indicator wifi, ble;

static lv_obj_t* log_label;
static lv_obj_t* speed_label;
static lv_obj_t* heading_label;
static lv_obj_t* fix_label;
static lv_obj_t* footer;

static lv_obj_t* wifi_name_label;
static lv_obj_t* wifi_stage_label;
static lv_obj_t* wifi_client_ip_label;

static lv_obj_t* arrow;
static lv_point_precise_t arrow_points[5];

static char logs[6][33];
static unsigned log_count;
static uint32_t rx_count;

static int64_t last_rx = -6000;
static int64_t last_fix;

static bool have_fix;
static bool logs_dirty;
static bool wifi_ap_started;
static bool wifi_station_associated;

static uint32_t speed;
static uint32_t heading;
static uint32_t accuracy;
static uint32_t source_age;

static int32_t drawn_heading;

static char wifi_ssid[33]      = "Ridcast";
static char wifi_client_ip[16] = "--";
static char wifi_stage[48]     = "Waiting for ESP32";

/* --------------------------------------------------------------------------
 * Basic LVGL helpers
 * -------------------------------------------------------------------------- */

static lv_obj_t* panel(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color)
{
    lv_obj_t* obj = lv_obj_create(parent);

    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, 8, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);

    return obj;
}

static lv_obj_t* label(lv_obj_t* parent, int x, int y, int w, const char* text)
{
    lv_obj_t* obj = lv_label_create(parent);

    lv_obj_set_pos(obj, x, y);
    lv_obj_set_width(obj, w);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xE8EFF8), 0);

    return obj;
}

static void set_wifi_stage(const char* stage)
{
    snprintf(wifi_stage, sizeof(wifi_stage), "%s", stage != NULL ? stage : "Unknown");
}

/* --------------------------------------------------------------------------
 * Link indicators
 * -------------------------------------------------------------------------- */

static void indicator_init(struct indicator* item, lv_obj_t* parent, int x, const char* name)
{
    lv_obj_t* box = panel(parent, x, 6, 150, 30, 0x172435);

    item->label = label(box, 7, 7, 112, name);

    for(unsigned i = 0; i < 3; ++i)
    {
        item->bars[i] = panel(box, 121 + i * 8, 21 - i * 5, 5, 5 + i * 5, 0x425064);
    }

    item->state = LINK_WAIT;
}

/* --------------------------------------------------------------------------
 * Dashboard initialization
 * -------------------------------------------------------------------------- */

void dashboard_init(void)
{
    lv_obj_t* screen = lv_screen_active();

    lv_obj_set_style_bg_color(screen, lv_color_hex(0x0B1220), 0);
    lv_obj_set_style_text_font(screen, &lv_font_montserrat_12, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    label(screen, 12, 14, 140, "RIDECAST / LIVE");

    indicator_init(&wifi, screen, 164, "Wi-Fi: waiting");
    indicator_init(&ble, screen, 322, "BLE: waiting");

    /* Left panel: Wi-Fi details and event history. */
    lv_obj_t* left = panel(screen, 8, 44, 228, 202, 0x132033);

    wifi_name_label = label(left, 10, 10, 208, "Wi-Fi: Ridcast");
    lv_label_set_long_mode(wifi_name_label, LV_LABEL_LONG_DOT);

    wifi_stage_label = label(left, 10, 30, 208, "Stage: Waiting for ESP32");

    wifi_client_ip_label = label(left, 10, 48, 208, "Client IP: --");

    label(left, 10, 70, 208, "RECEIVED MESSAGES");

    log_label = label(left, 10, 91, 208, "Waiting for ESP32...");

    lv_obj_set_height(log_label, 101);
    lv_label_set_long_mode(log_label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_line_space(log_label, 3, 0);

    /* Right panel: location/ride information. */
    lv_obj_t* right = panel(screen, 244, 44, 228, 202, 0x132033);

    label(right, 10, 10, 208, "RIDE INFORMATION");

    speed_label = label(right, 10, 35, 118, "--");
    lv_obj_set_style_text_font(speed_label, &lv_font_montserrat_48, 0);

    label(right, 12, 89, 90, "km/h");

    arrow = lv_line_create(right);
    lv_obj_set_pos(arrow, 135, 39);
    lv_obj_set_size(arrow, 76, 76);
    lv_obj_set_style_line_width(arrow, 5, 0);
    lv_obj_set_style_line_rounded(arrow, true, 0);

    heading_label = label(right, 118, 122, 106, "Heading --");
    lv_obj_set_style_text_align(heading_label, LV_TEXT_ALIGN_CENTER, 0);

    fix_label = label(right, 10, 160, 208, "WAITING FOR LOCATION");

    footer = label(screen, 10, 253, 460, "Wi-Fi: Ridcast  |  UART: waiting  |  RX 0");

    dashboard_tick();
}

/* --------------------------------------------------------------------------
 * Event log
 * -------------------------------------------------------------------------- */

static void log_frame(const rc_frame_t* frame, const char* content)
{
    if(log_count == 6U)
    {
        memmove(logs, logs + 1, sizeof(logs) - sizeof(logs[0]));
        --log_count;
    }

    snprintf(logs[log_count++], sizeof(logs[0]), "%04lu %02X %.21s",
             (unsigned long)((k_uptime_get() / 1000) % 10000), frame->messageId,
             (content[0] != '\0') ? content : "event");

    logs_dirty = true;
}

static void refresh_log(void)
{
    char combined[sizeof(logs) + 6U] = "";

    for(unsigned i = 0; i < log_count; ++i)
    {
        strcat(combined, logs[i]);

        if(i + 1U < log_count)
        {
            strcat(combined, "\n");
        }
    }

    lv_label_set_text(log_label, combined);
    logs_dirty = false;
}

/* --------------------------------------------------------------------------
 * UART frame reception
 * -------------------------------------------------------------------------- */

void dashboard_receive(const rc_frame_t* frame)
{
    char text[125];

    size_t size = MIN((size_t)frame->payloadLen, sizeof(text) - 1U);

    for(size_t i = 0; i < size; ++i)
    {
        uint8_t ch = frame->payload[i];
        text[i]    = (ch >= 32U && ch <= 126U) ? (char)ch : '.';
    }

    text[size] = '\0';

    last_rx = k_uptime_get();
    ++rx_count;

    /* PONG is a heartbeat, not a user-visible connection event. */
    if(frame->messageId != eRcMsgPong)
    {
        log_frame(frame, text);
    }
    else if(strcmp(wifi_stage, "UART link lost") == 0)
    {
        set_wifi_stage("UART restored");
    }

    /* ----------------------------------------------------------------------
     * Status messages
     * ---------------------------------------------------------------------- */

    if(frame->type == eRcTypeStatus)
    {
        /* Read SSID from the existing ESP32 configuration response. */
        if(frame->messageId == eRcMsgWifiGetConfig &&
           frame->transport == RC_TRANSPORT_WIFI && strncmp(text, "SSID=", 5) == 0)
        {
            const char* end = strstr(text + 5, " IP=");

            if(end != NULL && end > text + 5 && (size_t)(end - (text + 5)) < sizeof(wifi_ssid))
            {
                size_t len = (size_t)(end - (text + 5));

                memcpy(wifi_ssid, text + 5, len);
                wifi_ssid[len] = '\0';
            }
        }

        struct indicator* item = (frame->transport == RC_TRANSPORT_WIFI) ? &wifi :
                                 (frame->transport == RC_TRANSPORT_BLE) ? &ble :
                                                                          NULL;

        if(item != NULL)
        {
            switch(frame->messageId)
            {
                    /* --------------------------------------------------------------
                     * New ESP32-S3 Wi-Fi AP events
                     * -------------------------------------------------------------- */

                case eRcMsgWifiApStarted:
                    wifi_ap_started         = true;
                    wifi_station_associated = false;
                    wifi_client_ip[0]       = '\0';
                    snprintf(wifi_client_ip, sizeof(wifi_client_ip), "--");

                    wifi.state = LINK_WAIT;
                    set_wifi_stage("AP started; waiting for phone");
                    break;

                case eRcMsgWifiApStartFailed:
                    wifi_ap_started         = false;
                    wifi_station_associated = false;
                    snprintf(wifi_client_ip, sizeof(wifi_client_ip), "--");

                    wifi.state = LINK_OFF;
                    set_wifi_stage("AP start failed");
                    break;

                case eRcMsgWifiClientAssociated:
                    wifi_station_associated = true;
                    wifi.state              = LINK_UP;

                    set_wifi_stage("Phone joined Wi-Fi");
                    break;

                case eRcMsgWifiClientDisconnected:
                    wifi_station_associated = false;
                    snprintf(wifi_client_ip, sizeof(wifi_client_ip), "--");

                    wifi.state = wifi_ap_started ? LINK_WAIT : LINK_OFF;
                    set_wifi_stage("Phone left Wi-Fi");
                    break;

                case eRcMsgWifiDhcpAssigned:
                    wifi.state = LINK_UP;

                    if(strncmp(text, "Client IP=", 10) == 0)
                    {
                        snprintf(wifi_client_ip, sizeof(wifi_client_ip), "%s", text + 10);
                    }

                    set_wifi_stage("DHCP IP assigned");
                    break;

                case eRcMsgWifiApStopped:
                    wifi_ap_started         = false;
                    wifi_station_associated = false;
                    snprintf(wifi_client_ip, sizeof(wifi_client_ip), "--");

                    wifi.state = LINK_OFF;
                    set_wifi_stage("AP stopped");
                    break;

                    /* --------------------------------------------------------------
                     * Existing generic connection events
                     * -------------------------------------------------------------- */

                case eRcMsgConnected:
                    item->state = LINK_UP;

                    if(item == &wifi)
                    {
                        set_wifi_stage("TCP application connected");
                    }
                    break;

                case eRcMsgDisconnected:
                    /*
                     * TCP disconnect does not necessarily mean Wi-Fi has
                     * disconnected. Preserve association state independently.
                     */
                    if(item == &wifi)
                    {
                        wifi.state = wifi_station_associated ?
                                     LINK_UP :
                                     (wifi_ap_started ? LINK_WAIT : LINK_OFF);

                        set_wifi_stage("TCP disconnected");
                    }
                    else if(item->state != LINK_DISABLED && item->state != LINK_OFF)
                    {
                        item->state = LINK_WAIT;
                    }
                    break;

                case eRcMsgConnectionFailed:
                    if(item == &wifi)
                    {
                        wifi.state = wifi_station_associated ?
                                     LINK_UP :
                                     (wifi_ap_started ? LINK_WAIT : LINK_OFF);

                        set_wifi_stage("Connection failed");
                    }
                    else
                    {
                        item->state = LINK_OFF;
                    }
                    break;

                case eRcMsgReconnecting:
                    item->state = LINK_WAIT;

                    if(item == &wifi)
                    {
                        set_wifi_stage("Reconnecting");
                    }
                    break;

                    /* --------------------------------------------------------------
                     * Existing Wi-Fi/BLE status responses
                     * -------------------------------------------------------------- */

                case eRcMsgWifiStatus:
                case eRcMsgBleStatus:

                    if(strstr(text, "disabled") != NULL)
                    {
                        item->state = LINK_DISABLED;

                        if(item == &wifi)
                        {
                            set_wifi_stage("Wi-Fi disabled");
                        }
                    }
                    else if(strstr(text, "down") != NULL)
                    {
                        item->state = LINK_OFF;

                        if(item == &wifi)
                        {
                            wifi_ap_started         = false;
                            wifi_station_associated = false;
                            set_wifi_stage("AP down");
                        }
                    }
                    else if(strstr(text, "disconnected") != NULL ||
                            strstr(text, "reconnecting") != NULL ||
                            strstr(text, "searching") != NULL)
                    {
                        item->state = LINK_WAIT;
                    }
                    else if(strstr(text, "connected") != NULL)
                    {
                        item->state = LINK_UP;
                    }
                    else if(strstr(text, "AP ready") != NULL)
                    {
                        wifi_ap_started = true;

                        item->state = wifi_station_associated ? LINK_UP : LINK_WAIT;

                        if(item == &wifi && !wifi_station_associated)
                        {
                            set_wifi_stage("AP ready; waiting for phone");
                        }
                    }
                    break;

                default:
                    break;
            }
        }
    }

    /* ----------------------------------------------------------------------
     * Location data
     * ---------------------------------------------------------------------- */

    if(frame->type == eRcTypeData && frame->messageId == eRcMsgSendData &&
       frame->transport == RC_TRANSPORT_WIFI &&
       rc_demo_location_valid(frame->payload, frame->payloadLen))
    {
        int32_t lat;
        int32_t lon;

        if(sscanf(text, "LOC1,%" SCNd32 ",%" SCNd32 ",%" SCNu32 ",%" SCNu32 ",%" SCNu32 ",%" SCNu32,
                  &lat, &lon, &speed, &heading, &accuracy, &source_age) == 6)
        {
            ARG_UNUSED(lat);
            ARG_UNUSED(lon);

            last_fix   = last_rx;
            have_fix   = true;
            wifi.state = LINK_UP;
        }
    }
}

/* --------------------------------------------------------------------------
 * Indicator rendering
 * -------------------------------------------------------------------------- */

static void indicator_tick(struct indicator* item, const char* name, int64_t now)
{
    uint32_t color = (item->state == LINK_UP)   ? 0x39DDA6 :
                     (item->state == LINK_WAIT) ? 0xFFC568 :
                                                  0x64748B;

    const char* state = (item->state == LINK_UP)       ? "online" :
                        (item->state == LINK_WAIT)     ? "waiting" :
                        (item->state == LINK_DISABLED) ? "disabled" :
                        (item->state == LINK_UNKNOWN)  ? "unknown" :
                                                         "off";

    lv_label_set_text_fmt(item->label, "%s: %s", name, state);
    lv_obj_set_style_text_color(item->label, lv_color_hex(color), 0);

    unsigned phase = (unsigned)(now / 250) % 4U;

    for(unsigned i = 0; i < 3; ++i)
    {
        bool lit = (item->state == LINK_UP) || (item->state == LINK_WAIT && i < phase);

        lv_obj_set_style_bg_color(item->bars[i], lv_color_hex(lit ? color : 0x344155), 0);
    }
}

/* --------------------------------------------------------------------------
 * Periodic dashboard rendering
 * -------------------------------------------------------------------------- */

void dashboard_tick(void)
{
    int64_t now = k_uptime_get();

    bool linked = (now - last_rx) < 6000;

    /*
     * A missing UART heartbeat means the ESP32 link is unknown,
     * not necessarily that the ESP32 Wi-Fi AP is switched off.
     */
    if(!linked && rx_count != 0U)
    {
        wifi.state = LINK_UNKNOWN;
        ble.state  = LINK_UNKNOWN;
        set_wifi_stage("UART link lost");
    }

    indicator_tick(&wifi, "Wi-Fi", now);
    indicator_tick(&ble, "BLE", now);

    lv_label_set_text_fmt(wifi_name_label, "Wi-Fi: %s", wifi_ssid);

    lv_label_set_text_fmt(wifi_stage_label, "Stage: %.40s", wifi_stage);

    lv_label_set_text_fmt(wifi_client_ip_label, "Client IP: %.15s", wifi_client_ip);

    if(logs_dirty)
    {
        refresh_log();
    }

    bool fresh = have_fix && linked && wifi.state == LINK_UP &&
                 (now - last_fix + source_age < 5000);

    if(fresh)
    {
        /* cm/s * 0.036 = km/h; integer rounding avoids float printf. */
        lv_label_set_text_fmt(speed_label, "%lu",
                              (unsigned long)((speed * 36U + 500U) / 1000U));

        lv_label_set_text_fmt(heading_label, "Heading %lu deg",
                              (unsigned long)(heading / 100U));

        lv_label_set_text_fmt(fix_label, "LIVE / accuracy %lu.%02lu m",
                              (unsigned long)(accuracy / 100U),
                              (unsigned long)(accuracy % 100U));

        int32_t delta = ((int32_t)heading - drawn_heading + 54000) % 36000 - 18000;

        drawn_heading = (drawn_heading + delta / 3 + 36000) % 36000;
    }
    else
    {
        lv_label_set_text(speed_label, "--");
        lv_label_set_text(heading_label, "Heading --");

        lv_label_set_text(fix_label, have_fix ? "STALE / waiting for update" :
                                                "WAITING FOR LOCATION");
    }

    uint32_t color = fresh ? 0x39DDA6 : 0x64748B;

    lv_obj_set_style_text_color(fix_label, lv_color_hex(color), 0);
    lv_obj_set_style_line_color(arrow, lv_color_hex(color), 0);

    /* Rotate a north-pointing arrow clockwise, smoothly following heading. */
    static const int16_t points[5][2] = {
        { 0, 27 }, { 0, -27 }, { -14, -10 }, { 0, -27 }, { 14, -10 }
    };

    int32_t sine   = lv_trigo_sin(drawn_heading / 100);
    int32_t cosine = lv_trigo_sin((drawn_heading / 100 + 90) % 360);

    for(unsigned i = 0; i < 5; ++i)
    {
        arrow_points[i].x = 38 + (points[i][0] * cosine - points[i][1] * sine) / 32768;

        arrow_points[i].y = 38 + (points[i][0] * sine + points[i][1] * cosine) / 32768;
    }

    lv_line_set_points(arrow, arrow_points, 5);

    lv_label_set_text_fmt(footer, "Wi-Fi: %.32s  |  UART: %s  |  RX %lu", wifi_ssid,
                          linked ? "online" : "waiting", (unsigned long)rx_count);
}
