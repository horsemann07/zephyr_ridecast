/* RideCast: bounded UART assembly and full JPEG decode into native RGB565.
 * No RAW JPEG transforms and no per-refresh JPEG decompression in LVGL.
 * SPDX-License-Identifier: MIT */
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/devicetree.h>
#include <zephyr/linker/devicetree_regions.h>
#include <zephyr/logging/log.h>
#include <src/libs/tjpgd/tjpgd.h>
#include "rc_map_protocol.h"
#include "host_map.h"
#include "host_uart.h"

LOG_MODULE_REGISTER(host_map, LOG_LEVEL_INF);

/* Board's existing SDRAM2 NOLOAD region: only pixel storage moves outside SRAM.
 * The LCD framebuffer and LVGL heap retain their existing configuration. */
BUILD_ASSERT(DT_NODE_EXISTS(DT_NODELABEL(sdram2)), "H7 SDRAM2 required");
static uint16_t pixels[2][HOST_MAP_H][HOST_MAP_W]
    __attribute__((section(LINKER_DT_NODE_REGION_NAME(DT_NODELABEL(sdram2)) ".ridecast_map"), aligned(32)));
static uint8_t jpeg[RC_MAP_MAX_BYTES] __aligned(4);
static uint8_t work[8192] __aligned(8);
static lv_image_dsc_t images[2];
static lv_obj_t *image;
static struct rc_map_geo incoming_geo, active_geo;
static const char *status = "Waiting for map";
static unsigned displayed;
static bool visible, receiving, pending;
static uint16_t id, final_seq;
static uint32_t expected, used, crc, accepted;
static int64_t last_chunk, last_commit;

struct decode_context {
    const uint8_t *data;
    size_t size, pos;
    uint16_t (*out)[HOST_MAP_W];
    uint32_t written;
};

static size_t read_jpeg(JDEC *jd, uint8_t *dst, size_t n)
{
    struct decode_context *c = jd->device;
    if(n > c->size - c->pos) n = c->size - c->pos;
    if(dst) memcpy(dst, c->data + c->pos, n);
    c->pos += n;
    return n;
}

/* Select destination pixels whose corresponding source pixels fall in this MCU.
 * All source bounds are inclusive. Ceiling division prevents gaps/overlaps at
 * MCU edges. The entire frame (including attribution) is retained. */
static int write_pixels(JDEC *jd, void *bitmap, JRECT *r)
{
    struct decode_context *c = jd->device;
    if(r->left > r->right || r->top > r->bottom ||
       r->right >= RC_MAP_WIDTH || r->bottom >= RC_MAP_HEIGHT) return 0;
    const unsigned sw = r->right - r->left + 1U;
    const unsigned x0 = (r->left * HOST_MAP_W + RC_MAP_WIDTH - 1U) / RC_MAP_WIDTH;
    const unsigned x1 = ((r->right + 1U) * HOST_MAP_W + RC_MAP_WIDTH - 1U) / RC_MAP_WIDTH;
    const unsigned y0 = (r->top * HOST_MAP_H + RC_MAP_HEIGHT - 1U) / RC_MAP_HEIGHT;
    const unsigned y1 = ((r->bottom + 1U) * HOST_MAP_H + RC_MAP_HEIGHT - 1U) / RC_MAP_HEIGHT;
    for(unsigned y = y0; y < y1; ++y) {
        unsigned sy = y * RC_MAP_HEIGHT / HOST_MAP_H - r->top;
        for(unsigned x = x0; x < x1; ++x) {
            unsigned sx = x * RC_MAP_WIDTH / HOST_MAP_W - r->left;
            unsigned i = sy * sw + sx;
#if JD_FORMAT == 0
            /* LVGL's bundled TJpgDec emits B,G,R bytes (not R,G,B). */
            const uint8_t *p = (const uint8_t *)bitmap + i * 3U;
            c->out[y][x] = (uint16_t)(((p[2] & 0xf8U) << 8) | ((p[1] & 0xfcU) << 3) | (p[0] >> 3));
#elif JD_FORMAT == 1
            const uint16_t v = ((const uint16_t *)bitmap)[i];
            /* The bundled decoder packs its BGR bytes in this order. */
            c->out[y][x] = (uint16_t)(((v & 0x001fU) << 11) | (v & 0x07e0U) | (v >> 11));
#elif JD_FORMAT == 2
            unsigned v = ((const uint8_t *)bitmap)[i];
            c->out[y][x] = (uint16_t)(((v & 0xf8U) << 8) | ((v & 0xfcU) << 3) | (v >> 3));
#else
#error Unsupported TJpgDec output format
#endif
        }
    }
    c->written += (x1 - x0) * (y1 - y0);
    return 1;
}

static bool decode_frame(unsigned target)
{
    JDEC jd = {0};
    struct decode_context c = { .data = jpeg, .size = used, .out = pixels[target] };
    JRESULT rc = jd_prepare(&jd, read_jpeg, work, sizeof(work), &c);
    if(rc != JDR_OK || jd.width != RC_MAP_WIDTH || jd.height != RC_MAP_HEIGHT) {
        LOG_ERR("JPEG prepare failed: %d (%ux%u)", rc, jd.width, jd.height);
        return false;
    }
    rc = jd_decomp(&jd, write_pixels, 0);
    if(rc != JDR_OK || c.written != HOST_MAP_W * HOST_MAP_H) {
        LOG_ERR("JPEG decode failed: %d pixels=%u", rc, (unsigned)c.written);
        return false;
    }
    return true;
}

void host_map_init(lv_obj_t *parent)
{
    image = lv_image_create(parent);
    lv_obj_remove_style_all(image);
    lv_obj_set_pos(image, HOST_MAP_X, HOST_MAP_Y);
    lv_obj_set_size(image, HOST_MAP_W, HOST_MAP_H);
    lv_obj_set_clickable(image, false);
    lv_obj_set_scrollable(image, false);
    lv_obj_set_hidden(image, true);
    /* Do not touch SDRAM pixels at boot. Fill an inactive buffer only after a
     * complete CRC-validated JPEG arrives. */
    LOG_INF("Map viewport %ux%u, RGB565 double buffer %u bytes in SDRAM2",
            HOST_MAP_W, HOST_MAP_H, (unsigned)sizeof(pixels));
}

void host_map_abort(void)
{
    if(receiving || pending) status = "Map interrupted";
    receiving = false;
    pending = false;
    used = 0;
}

bool host_map_visible(void) { return visible; }
unsigned host_map_count(void) { return accepted; }
const char *host_map_status(void) { return status; }

static void reject(const char *why)
{
    receiving = false;
    pending = false;
    status = why;
    LOG_WRN("Map id=%u: %s", (unsigned)id, why);
}

bool host_map_receive(const rc_frame_t *f)
{
    if(f->type != eRcTypeData || f->transport != RC_TRANSPORT_COMMON ||
       f->messageId < eRcMsgMapBegin || f->messageId > eRcMsgMapEnd) return false;
    const uint8_t *p = f->payload;
    const size_t n = f->payloadLen;
    if(f->messageId == eRcMsgMapBegin) {
        /* Do not discard a complete frame awaiting decode. The sender waits
         * for its final ACK before starting a new transfer. */
        if(pending) return true;
        if(n < 2 || !rc_map_parse_header(p + 2, n - 2, &incoming_geo)) {
            reject("Bad map header");
            return true;
        }
        id = rc_read_u16(p);
        expected = rc_map_read32(p + 10);
        crc = rc_map_read32(p + 14);
        used = 0;
        receiving = true;
        last_chunk = k_uptime_get();
        status = "Receiving map";
        LOG_INF("Map begin id=%u bytes=%u RCM%u", (unsigned)id, (unsigned)expected,
                incoming_geo.lat_span ? 2U : 1U);
        host_uart_map_ack(f->sequence);
        return true;
    }
    if(pending) return true;
    if(!receiving || n < 2 || rc_read_u16(p) != id) {
        reject("Unexpected map chunk");
        return true;
    }
    if(f->messageId == eRcMsgMapChunk) {
        if(n <= RC_MAP_CHUNK_HEADER || n > RC_MAP_CHUNK_HEADER + RC_MAP_CHUNK_BYTES ||
           p[6] > 1 || rc_map_read32(p + 2) != used || used > expected ||
           n - RC_MAP_CHUNK_HEADER > expected - used) {
            reject("Bad map offset/length");
            return true;
        }
        memcpy(jpeg + used, p + RC_MAP_CHUNK_HEADER, n - RC_MAP_CHUNK_HEADER);
        used += (uint32_t)(n - RC_MAP_CHUNK_HEADER);
        last_chunk = k_uptime_get();
        if(p[6]) host_uart_map_ack(f->sequence);
    } else {
        receiving = false;
        if(n != RC_MAP_END_BYTES || used != expected ||
           rc_map_crc32(jpeg, used) != crc || !rc_map_jpeg_valid(jpeg, used)) {
            reject("JPEG CRC/format error");
            return true;
        }
        final_seq = f->sequence;
        pending = true;
        status = "Decoding map";
    }
    return true;
}

void host_map_tick(void)
{
    int64_t now = k_uptime_get();
    if(receiving && now - last_chunk > RC_MAP_TIMEOUT_MS) reject("Map RX timeout");
    if(pending) {
        const unsigned target = displayed ^ 1U;
        const int64_t start = k_uptime_get();
        if(!decode_frame(target)) {
            reject("JPEG decode failed");
            return; /* retain previous valid image, do not ACK this frame */
        }
        lv_image_dsc_t *d = &images[target];
        /* The old inactive descriptor was evicted on the previous swap. */
        memset(d, 0, sizeof(*d));
        d->header.magic = LV_IMAGE_HEADER_MAGIC;
        d->header.cf = LV_COLOR_FORMAT_RGB565;
        d->header.w = HOST_MAP_W;
        d->header.h = HOST_MAP_H;
        d->header.stride = HOST_MAP_W * sizeof(uint16_t);
        d->data_size = sizeof(pixels[target]);
        d->data = (const uint8_t *)pixels[target];
        lv_image_set_src(image, d);
        if(lv_image_get_src(image) != d) {
            if(visible) lv_image_set_src(image, &images[displayed]);
            lv_image_cache_drop(d);
            lv_image_header_cache_drop(d);
            reject("LVGL image rejected");
            return;
        }
        lv_obj_set_hidden(image, false);
        lv_obj_invalidate(image);
        if(visible) {
            lv_image_cache_drop(&images[displayed]);
            lv_image_header_cache_drop(&images[displayed]);
        }
        displayed = target;
        active_geo = incoming_geo;
        visible = true;
        pending = false;
        last_commit = k_uptime_get();
        ++accepted;
        status = "Map ready";
        /* ACK means full decode and publication to LVGL, not physical LCD scanout. */
        LOG_INF("Map decoded RGB565 %ux%u id=%u bytes=%u decode=%lld ms frames=%u",
                HOST_MAP_W, HOST_MAP_H, (unsigned)id, (unsigned)used,
                (long long)(last_commit - start), accepted);
        host_uart_map_ack(final_seq);
    } else if(visible && !receiving && status && strcmp(status, "Map ready") == 0 &&
              now - last_commit > 25000) {
        status = "Last map retained";
    }
}

bool host_map_geographic(void) { return visible && active_geo.lat_span != 0; }
bool host_map_position(int32_t lat, int32_t lon, bool fresh, int32_t *x, int32_t *y)
{
    if(!host_map_geographic() || !fresh || !rc_map_project(&active_geo, lat, lon, x, y)) return false;
    *x = HOST_MAP_X + *x * HOST_MAP_W / RC_MAP_WIDTH;
    *y = HOST_MAP_Y + *y * HOST_MAP_H / RC_MAP_HEIGHT;
    return true;
}
