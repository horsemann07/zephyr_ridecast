#ifndef TEST_LVGL_H
#define TEST_LVGL_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef struct {int dummy;} lv_obj_t;
typedef struct {uint32_t magic,cf,w,h;} lv_image_header_t;
typedef struct {lv_image_header_t header;uint32_t data_size;const uint8_t *data;} lv_image_dsc_t;
#define LV_IMAGE_HEADER_MAGIC 0x19
#define LV_COLOR_FORMAT_RAW 1
#define LV_OPA_COVER 255
#define LV_RESULT_OK 0
#define LV_RESULT_INVALID 1
extern const lv_image_dsc_t *test_image;
extern bool test_decoder_reject;
static inline lv_obj_t *lv_image_create(lv_obj_t *p){return p;}
static inline lv_obj_t *lv_label_create(lv_obj_t *p){return p;}
#define lv_obj_set_pos(...) ((void)0)
#define lv_obj_set_size(...) ((void)0)
#define lv_obj_set_clickable(...) ((void)0)
#define lv_obj_set_hidden(...) ((void)0)
#define lv_obj_set_style_bg_color(...) ((void)0)
#define lv_obj_set_style_bg_opa(...) ((void)0)
#define lv_obj_set_style_text_color(...) ((void)0)
#define lv_label_set_text(...) ((void)0)
static inline int lv_image_decoder_get_info(const void *p,lv_image_header_t *h){*h=((const lv_image_dsc_t*)p)->header;return test_decoder_reject?LV_RESULT_INVALID:LV_RESULT_OK;}
static inline void lv_image_set_src(lv_obj_t *o,const void *p){(void)o;test_image=p;}
static inline void lv_image_cache_drop(const void *p){(void)p;}
static inline void lv_image_header_cache_drop(const void *p){(void)p;}
#endif
