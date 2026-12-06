#ifndef MOCK_LVGL_H
#define MOCK_LVGL_H
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct obj { struct obj *child,*next,*parent; char *text; bool hidden; int value; } lv_obj_t;
typedef struct {void *data;} lv_event_t;
typedef struct {int x,y;} lv_point_precise_t;
typedef int lv_font_t;
static const lv_font_t lv_font_montserrat_12=12,lv_font_montserrat_14=14,lv_font_montserrat_16=16,lv_font_montserrat_20=20,lv_font_montserrat_48=48;
static lv_obj_t screen;
static inline lv_obj_t *lv_screen_active(void){return &screen;}
static inline lv_obj_t *lv_obj_create(lv_obj_t *p){lv_obj_t *o=calloc(1,sizeof(*o));o->parent=p;if(p){o->next=p->child;p->child=o;}return o;}
static inline void lv_obj_delete(lv_obj_t *o){while(o->child)lv_obj_delete(o->child);if(o->parent){lv_obj_t **pp=&o->parent->child;while(*pp!=o)pp=&(*pp)->next;*pp=o->next;}free(o->text);free(o);}
typedef struct {struct {unsigned magic,cf,w,h,stride;} header;unsigned data_size;const uint8_t *data;} lv_image_dsc_t;
#define LV_IMAGE_HEADER_MAGIC 0x19
#define LV_COLOR_FORMAT_RGB565 1
#define lv_image_create lv_obj_create
#define lv_image_set_src(...) ((void)0)
#define lv_image_set_scale(...) ((void)0)
#define lv_image_cache_drop(...) ((void)0)
#define lv_image_header_cache_drop(...) ((void)0)
#define lv_label_create lv_obj_create
#define lv_line_create lv_obj_create
#define lv_arc_create lv_obj_create
#define lv_btn_create lv_obj_create
static inline void lv_label_set_text(lv_obj_t *o,const char *s){free(o->text);o->text=strdup(s);}
static inline const char *lv_label_get_text(lv_obj_t *o){return o->text?o->text:"";}
static inline void lv_obj_set_hidden(lv_obj_t *o,bool h){o->hidden=h;}
static inline void lv_arc_set_value(lv_obj_t *o,int v){o->value=v;}
static inline void *lv_event_get_user_data(lv_event_t *e){return e->data;}
#define LV_EVENT_CLICKED 1
#define lv_event_get_code(e) LV_EVENT_CLICKED
#define lv_color_hex(c) (c)
#define lv_trigo_sin(a) (0)
#define LV_OPA_COVER 255
#define LV_OPA_TRANSP 0
#define LV_TEXT_ALIGN_CENTER 0
#define LV_LABEL_LONG_WRAP 0
#define LV_LABEL_LONG_CLIP 1
#define LV_PART_MAIN 0
#define LV_PART_KNOB 1
#define LV_PART_INDICATOR 2
#define LV_SYMBOL_AUDIO "*"
#define LV_SYMBOL_BATTERY_EMPTY "*"
#define LV_SYMBOL_BELL "*"
#define LV_SYMBOL_CALL "*"
#define LV_SYMBOL_CLOSE "*"
#define LV_SYMBOL_GPS "*"
#define LV_SYMBOL_HOME "*"
#define LV_SYMBOL_LEFT "*"
#define LV_SYMBOL_NEXT "*"
#define LV_SYMBOL_PAUSE "*"
#define LV_SYMBOL_PLAY "*"
#define LV_SYMBOL_PREV "*"
#define LV_SYMBOL_RIGHT "*"
#define LV_SYMBOL_SETTINGS "*"
#define lv_arc_set_bg_angles(...) ((void)0)
#define lv_arc_set_range(...) ((void)0)
#define lv_arc_set_rotation(...) ((void)0)
#define lv_label_set_long_mode(...) ((void)0)
#define lv_line_set_points(...) ((void)0)
#define lv_obj_add_event_cb(...) ((void)0)
#define lv_obj_center(...) ((void)0)
#define lv_obj_invalidate(...) ((void)0)
static inline void lv_obj_move_foreground(lv_obj_t *o){if(!o||!o->parent)return;lv_obj_t **p=&o->parent->child;while(*p&&*p!=o)p=&(*p)->next;if(*p!=o)return;*p=o->next;o->next=o->parent->child;o->parent->child=o;}
#define lv_obj_remove_style(...) ((void)0)
#define lv_obj_remove_style_all(...) ((void)0)
#define lv_obj_set_clickable(...) ((void)0)
#define lv_obj_set_pos(...) ((void)0)
#define lv_obj_set_scrollable(...) ((void)0)
#define lv_obj_set_size(...) ((void)0)
#define lv_obj_set_style_arc_color(...) ((void)0)
#define lv_obj_set_style_arc_width(...) ((void)0)
#define lv_obj_set_style_bg_color(...) ((void)0)
#define lv_obj_set_style_bg_opa(...) ((void)0)
#define lv_obj_set_style_border_color(...) ((void)0)
#define lv_obj_set_style_border_width(...) ((void)0)
#define lv_obj_set_style_line_color(...) ((void)0)
#define lv_obj_set_style_line_opa(...) ((void)0)
#define lv_obj_set_style_line_rounded(...) ((void)0)
#define lv_obj_set_style_line_width(...) ((void)0)
#define lv_obj_set_style_pad_all(...) ((void)0)
#define lv_obj_set_style_radius(...) ((void)0)
#define lv_obj_set_style_text_align(...) ((void)0)
#define lv_obj_set_style_text_color(...) ((void)0)
#define lv_obj_set_style_text_font(...) ((void)0)
#define lv_obj_set_width(...) ((void)0)
#define lv_obj_set_style_pad_top(...) ((void)0)
#endif
