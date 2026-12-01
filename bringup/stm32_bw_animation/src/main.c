/*
 * STM32H7B3I-DK monochrome animation demo.
 * Zephyr native Display API + STM32 LTDC; no LVGL or GIF decoder.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "image_bw_frames.h"

#define LCD_PIXEL_BYTES  2U /* RGB565, selected in prj.conf */

#define IMAGE_RGB_BYTES \
    (IMAGE_BW_WIDTH * IMAGE_BW_HEIGHT * LCD_PIXEL_BYTES)

/* One expanded frame in SRAM; the packed animation itself stays in flash. */
static uint16_t image_rgb[IMAGE_BW_FRAME_PIXELS];

static void expand_monochrome_frame(uint32_t frame_index)
{
    const uint8_t *src = image_bw_frames[frame_index];
    uint16_t *dst = image_rgb;

    for (uint32_t pixel = 0U; pixel < IMAGE_BW_FRAME_PIXELS; ++pixel) {
        const uint8_t mask = (uint8_t)(0x80U >> (pixel & 7U));
        const bool is_white = (src[pixel >> 3U] & mask) != 0U;
        const uint16_t value = is_white ? 0xFFFFU : 0x0000U;

        *dst++ = value; /* RGB565 white or black */
    }
}

int main(void)
{
    const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
    struct display_capabilities caps;
    struct display_buffer_descriptor screen_desc;
    struct display_buffer_descriptor image_desc;
    uint8_t *framebuffer;
    uint16_t image_x;
    uint16_t image_y;
    uint32_t screen_bytes;
    int ret;

    if (!device_is_ready(display)) {
        printk("Display device is not ready\n");
        return 0;
    }

    display_get_capabilities(display, &caps);

    if (caps.current_pixel_format != PIXEL_FORMAT_RGB_565) {
        printk("Expected RGB565 LTDC format; current format is 0x%x\n",
               caps.current_pixel_format);
        return 0;
    }

    if ((caps.x_resolution < IMAGE_BW_WIDTH) ||
        (caps.y_resolution < IMAGE_BW_HEIGHT)) {
        printk("LCD is too small for the image\n");
        return 0;
    }

    /*
     * The STM32 LTDC driver supplies its own SDRAM framebuffer.
     * Fill the active buffer white, then flush it through display_write().
     */
    framebuffer = display_get_framebuffer(display);
    if (framebuffer == NULL) {
        printk("LTDC framebuffer is unavailable\n");
        return 0;
    }

    screen_bytes = (uint32_t)caps.x_resolution *
                   (uint32_t)caps.y_resolution * LCD_PIXEL_BYTES;
    memset(framebuffer, 0xFF, screen_bytes);

    screen_desc.buf_size = screen_bytes;
    screen_desc.width = caps.x_resolution;
    screen_desc.height = caps.y_resolution;
    screen_desc.pitch = caps.x_resolution;
    screen_desc.frame_incomplete = false;

    ret = display_write(display, 0U, 0U, &screen_desc, framebuffer);
    if (ret < 0) {
        printk("Initial framebuffer write failed: %d\n", ret);
        return 0;
    }

    image_x = (uint16_t)((caps.x_resolution - IMAGE_BW_WIDTH) / 2U);
    image_y = (uint16_t)((caps.y_resolution - IMAGE_BW_HEIGHT) / 2U);

    image_desc.buf_size = IMAGE_RGB_BYTES;
    image_desc.width = IMAGE_BW_WIDTH;
    image_desc.height = IMAGE_BW_HEIGHT;
    image_desc.pitch = IMAGE_BW_WIDTH;
    image_desc.frame_incomplete = false;

    ret = display_blanking_off(display);
    if (ret < 0) {
        printk("Could not enable LCD backlight: %d\n", ret);
        return 0;
    }

    printk("Playing %u monochrome frames on %ux%u LCD\n",
           IMAGE_BW_FRAME_COUNT, caps.x_resolution, caps.y_resolution);

    while (true) {
        for (uint32_t frame = 0U; frame < IMAGE_BW_FRAME_COUNT; ++frame) {
            const int64_t frame_start = k_uptime_get();
            int64_t elapsed;

            expand_monochrome_frame(frame);

            /* One rectangular write per frame; LTDC double-buffering avoids tearing. */
            ret = display_write(display, image_x, image_y, &image_desc, image_rgb);
            if (ret < 0) {
                printk("Frame %u write failed: %d\n", frame, ret);
                return 0;
            }

            elapsed = k_uptime_get() - frame_start;
            if (elapsed < IMAGE_BW_FRAME_DELAY_MS) {
                k_msleep((int32_t)(IMAGE_BW_FRAME_DELAY_MS - elapsed));
            }
        }
    }

    return 0;
}
