/* Independent TCP -> UART map worker. One bounded frame per TCP connection.
 * No image-sized ESP RAM allocation; H7 gives credit at every window.
 * SPDX-License-Identifier: MIT */
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/atomic.h>
#include "rc_map_protocol.h"
#include "rc_esp_config.h"

#include "rc_esp_uart.h"
#include "rc_esp_wifi.h"
#include "rc_esp_map.h"

BUILD_ASSERT(RC_MAP_CHUNK_HEADER + RC_MAP_CHUNK_BYTES <= RC_ESP_UART_TX_PAYLOAD_MAX, "Map chunk exceeds UART payload");
BUILD_ASSERT(RC_MAP_GEO_BEGIN_BYTES <= RC_ESP_UART_TX_PAYLOAD_MAX, "Map header exceeds UART payload");
BUILD_ASSERT(CONFIG_RC_ESP_TCP_PORT != RC_MAP_PORT, "GPS and map TCP ports must differ");

K_SEM_DEFINE(map_ack_sem, 0, 1);
static atomic_t last_ack;
static uint16_t transfer_id;

void rc_esp_map_ack(uint16_t seq)
{
    atomic_set(&last_ack, seq);
    k_sem_give(&map_ack_sem);
}

static bool wait_read(int fd, uint8_t* dst, size_t n, int64_t deadline)
{
    while(n && rc_esp_wifi_ap_is_ready())
    {
        if(k_uptime_get() >= deadline)
            return false;
        struct zsock_pollfd p = { .fd = fd, .events = ZSOCK_POLLIN };
        int r                 = zsock_poll(&p, 1, 100);
        if(r < 0)
        {
            if(errno == EINTR)
                continue;
            return false;
        }
        if(!r)
            continue;
        if(!(p.revents & ZSOCK_POLLIN))
            return false;
        int got = zsock_recv(fd, dst, n, ZSOCK_MSG_DONTWAIT);
        if(got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
            continue;
        if(got <= 0)
            return false;
        dst += got;
        n -= (size_t)got;
    }
    return n == 0;
}
static bool forward(uint8_t msg, const uint8_t* p, uint16_t n, bool ack, int64_t deadline)
{
    uint16_t seq;
    if(k_uptime_get() >= deadline || !rc_esp_wifi_ap_is_ready())
        return false;
    if(ack)
    {
        k_sem_reset(&map_ack_sem);
        atomic_set(&last_ack, -1);
    }
    if(!rc_esp_uart_send_binary(eRcTypeData, msg, RC_TRANSPORT_COMMON, p, n, &seq))
        return false;
    if(!ack)
    {
        k_msleep(1);
        return true;
    }
    int64_t until = k_uptime_get() + 2500;
    if(until > deadline)
        until = deadline;
    while(k_uptime_get() < until && rc_esp_wifi_ap_is_ready())
    {
        if(k_sem_take(&map_ack_sem, K_MSEC(50)) == 0 && atomic_get(&last_ack) == seq)
            return true;
    }
    return false;
}
static void send_reply(int fd, const char* reply)
{
    size_t left   = strlen(reply);
    int64_t until = k_uptime_get() + 500;
    while(left && k_uptime_get() < until)
    {
        int n = zsock_send(fd, reply, left, ZSOCK_MSG_DONTWAIT);
        if(n > 0)
        {
            reply += n;
            left -= (size_t)n;
            continue;
        }
        if(n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
        {
            k_msleep(10);
            continue;
        }
        break;
    }
}
static bool receive_map(int fd)
{
    int64_t deadline = k_uptime_get() + RC_MAP_TIMEOUT_MS;
    if(!rc_esp_uart_is_ready()) return false;
    uint8_t begin[RC_MAP_GEO_BEGIN_BYTES];
    struct rc_map_geo geo;
    if(!wait_read(fd, begin + 2, RC_MAP_HEADER_BYTES, deadline)) return false;
    size_t header_n = rc_map_header_size(begin + 2);
    if(!header_n) return false;
    if(header_n > RC_MAP_HEADER_BYTES &&
       !wait_read(fd, begin + 2 + RC_MAP_HEADER_BYTES, header_n - RC_MAP_HEADER_BYTES, deadline)) return false;
    if(!rc_map_parse_header(begin + 2, header_n, &geo)) return false;
    uint16_t id = ++transfer_id;
    rc_write_u16(begin, id);
    uint32_t total = rc_map_read32(begin + 10), offset = 0;
    const uint32_t expected_crc = rc_map_read32(begin + 14);
    uint32_t crc = RC_MAP_CRC32_INIT;
    if(!forward(eRcMsgMapBegin, begin, (uint16_t)(2 + header_n), true, deadline))
        return false;
    uint8_t chunk[RC_MAP_CHUNK_HEADER + RC_MAP_CHUNK_BYTES];
    unsigned count = 0;
    while(offset < total)
    {
        size_t len = total - offset;
        if(len > RC_MAP_CHUNK_BYTES)
            len = RC_MAP_CHUNK_BYTES;
        if(!wait_read(fd, chunk + RC_MAP_CHUNK_HEADER, len, deadline))
            return false;
        crc = rc_map_crc32_update(crc, chunk + RC_MAP_CHUNK_HEADER, len);
        rc_write_u16(chunk, id);
        rc_map_write32(chunk + 2, offset);
        chunk[6] = (++count % RC_MAP_WINDOW_CHUNKS == 0 || offset + len == total) ? 1 : 0;
        if(!forward(eRcMsgMapChunk, chunk, (uint16_t)(RC_MAP_CHUNK_HEADER + len),
                    chunk[6] != 0, deadline))
            return false;
        offset += (uint32_t)len;
    }
    /* H7 still verifies CRC and decodes the JPEG before final ACK. Do not
     * commit a corrupt transfer; a new BEGIN resets the incomplete frame. */
    if((crc ^ RC_MAP_CRC32_INIT) != expected_crc) {
        printk("[MAP] CRC mismatch id=%u\n", (unsigned)id);
        return false;
    }
    uint8_t end[RC_MAP_END_BYTES];
    rc_write_u16(end, id);
    if(!forward(eRcMsgMapEnd, end, sizeof(end), true, deadline))
        return false;
    printk("[MAP] H7 accepted id=%u bytes=%u\n", (unsigned)id, (unsigned)total);
    return true;
}
static int listen_map(void)
{
    int fd = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if(fd < 0)
    {
        printk("[MAP] Socket creation failed: errno=%d\n", errno);
        return -1;
    }

    int reuse = 1;

    if(zsock_setsockopt(fd, ZSOCK_SOL_SOCKET, ZSOCK_SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
    {
        printk("[MAP] SO_REUSEADDR failed: errno=%d\n", errno);
    }

    struct sockaddr_in a = {
        .sin_family      = AF_INET,
        .sin_port        = htons(RC_MAP_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    if(zsock_bind(fd, (struct sockaddr*)&a, sizeof(a)) < 0)
    {
        printk("[MAP] Bind failed: errno=%d\n", errno);
        zsock_close(fd);
        return -1;
    }

    if(zsock_listen(fd, 1) < 0)
    {
        printk("[MAP] Listen failed: errno=%d\n", errno);
        zsock_close(fd);
        return -1;
    }

    return fd;
}
static void map_worker(void* a, void* b, void* c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    int server = -1;
    for(;;)
    {
        if(!rc_esp_wifi_ap_is_ready())
        {
            if(server >= 0)
            {
                zsock_close(server);
                server = -1;
            }
            k_msleep(200);
            continue;
        }
        if(server < 0)
        {
            server = listen_map();
            if(server < 0)
            {
                printk("[MAP] Listen failed; retry\n");
                k_msleep(2000);
                continue;
            }
            printk("[MAP] TCP listener on %u\n", RC_MAP_PORT);
        }
        struct zsock_pollfd p = { .fd = server, .events = ZSOCK_POLLIN };
        int r                 = zsock_poll(&p, 1, 100);
        if(r < 0 || (p.revents & (ZSOCK_POLLERR | ZSOCK_POLLHUP | ZSOCK_POLLNVAL)))
        {
            zsock_close(server);
            server = -1;
            continue;
        }
        if(r <= 0 || !(p.revents & ZSOCK_POLLIN))
            continue;
        int fd = zsock_accept(server, NULL, NULL);

        if (fd < 0) {
            printk("[MAP] Accept failed: errno=%d\n", errno);
            continue;
        }

        printk("[MAP] TCP client connected\n");

        bool ok = receive_map(fd);
        const char* reply = ok ? "OK\n" : "ERR map rejected or H7 unavailable\n";
        send_reply(fd, reply);
        zsock_close(fd);
        if(!ok)
            printk("[MAP] Transfer failed or H7 unavailable\n");
    }
}
/* Both the stack and thread control block are statically allocated. */
K_THREAD_STACK_DEFINE(map_stack, CONFIG_RC_ESP_MAP_STACK_SIZE);
static struct k_thread map_thread;
void rc_esp_map_start(void)
{
    k_thread_create(&map_thread, map_stack, K_THREAD_STACK_SIZEOF(map_stack),
                    map_worker, NULL, NULL, NULL, 5, 0, K_NO_WAIT);
#if defined(CONFIG_THREAD_NAME)
    (void)k_thread_name_set(&map_thread, "ridecast_map");
#endif
}
