#include "display/display_internal.h"

#include <errno.h>
#include <stdatomic.h>
#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#if CONFIG_MACHINE_MIRROR_USB
#include "driver/usb_serial_jtag.h"
#else
#include "lwip/sockets.h"
#endif

#define SLOT_COUNT 2
#define HEADER_BYTES 16

typedef struct {
    uint32_t connection;
    size_t length;
    uint8_t bytes[HEADER_BYTES + LCD_PIXELS * 2];
} rectangle_t;

static const char *TAG = "lcd_mirror";
#if !CONFIG_MACHINE_MIRROR_USB
static struct sockaddr_in viewer;
#endif
static QueueHandle_t idle, ready;
static rectangle_t slots[SLOT_COUNT];
static atomic_uint connected;

// Only the LVGL task accesses these fields.
static uint32_t session, sequence;
static int next_row;

static void put_le16(uint8_t *out, uint16_t value)
{
    out[0] = value;
    out[1] = value >> 8;
}

void external_display_draw(const lv_area_t *area, const uint16_t *pixels)
{
    if (!session) return;
    rectangle_t *slot;
    if (xQueueReceive(idle, &slot, 0) != pdTRUE) {
        next_row = 0;
        return;
    }
    slot->connection = session;
    uint8_t *header = slot->bytes;
    memcpy(header, "LCD1", 4);
    put_le16(header + 4, area->x1);
    put_le16(header + 6, area->y1);
    put_le16(header + 8, lv_area_get_width(area));
    put_le16(header + 10, lv_area_get_height(area));
    put_le16(header + 12, sequence);
    put_le16(header + 14, sequence >> 16);
    sequence++;
    size_t size = lv_area_get_size(area) * 2;
    // The S3's native RGB565 words are already little-endian.
    memcpy(header + HEADER_BYTES, pixels, size);
    slot->length = HEADER_BYTES + size;
    xQueueSend(ready, &slot, 0);
}

void external_display_refresh(lv_display_t *display)
{
    uint32_t current = atomic_load(&connected);
    if (current != session) {
        session = current;
        next_row = 0;
        sequence = 0;
    }
    if (!session || next_row >= LCD_HEIGHT || uxQueueMessagesWaiting(idle) != SLOT_COUNT) return;

    // A single full-screen invalidation would overflow the queue indefinitely.
    // Request just one stripe per idle interval; normal invalidations take priority.
    lv_area_t stripe = { 0, next_row, LCD_WIDTH - 1, next_row + LCD_ROWS - 1 };
    next_row += LCD_ROWS;
    lv_obj_invalidate_area(lv_display_get_screen_active(display), &stripe);
    lv_refr_now(display);
}

#if CONFIG_MACHINE_MIRROR_USB
static bool usb_send(const void *bytes, size_t length)
{
    return usb_serial_jtag_write_bytes(bytes, length, pdMS_TO_TICKS(500)) == (int)length;
}

static void sender(void *arg)
{
    uint32_t generation = 0;
    bool active = false;
    for (;;) {
        uint8_t command;
        if (usb_serial_jtag_read_bytes(&command, 1, active ? 0 : portMAX_DELAY) == 1 &&
            command == '?') {
            // A new viewer always starts with a full redraw, even on a static screen.
            active = usb_send("LCDSTART", 8);
            if (++generation == 0) generation++;
            atomic_store(&connected, active ? generation : 0);
            if (active) ESP_LOGI(TAG, "USB viewer connected");
        }
        if (!active) continue;
        rectangle_t *slot;
        if (xQueueReceive(ready, &slot, pdMS_TO_TICKS(1000)) == pdTRUE) {
            active = slot->connection != generation || usb_send(slot->bytes, slot->length);
            xQueueSend(idle, &slot, 0);
        } else {
            static const uint8_t heartbeat[HEADER_BYTES] = "LCD0";
            active = usb_send(heartbeat, sizeof(heartbeat));
        }
        if (!active) {
            atomic_store(&connected, 0);
            ESP_LOGW(TAG, "USB viewer write timed out");
        }
    }
}
#else
static bool send_rectangle(int fd, const rectangle_t *slot)
{
    size_t sent = 0;
    while (sent < slot->length) {
        int n = send(fd, slot->bytes + sent, slot->length - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

static bool connect_viewer(int fd)
{
    struct timeval timeout = { .tv_sec = 2 };
    int enabled = 1, idle_seconds = 10, interval = 3, retries = 3;
    return setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == 0 &&
           setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &enabled, sizeof(enabled)) == 0 &&
           setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle_seconds, sizeof(idle_seconds)) == 0 &&
           setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval)) == 0 &&
           setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &retries, sizeof(retries)) == 0 &&
           connect(fd, (const struct sockaddr *)&viewer, sizeof(viewer)) == 0;
}

static void sender(void *arg)
{
    uint32_t generation = 0;
    for (;;) {
        int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (fd >= 0 && connect_viewer(fd)) {
            if (++generation == 0) generation++;
            atomic_store(&connected, generation);
            ESP_LOGI(TAG, "Viewer connected");
            for (;;) {
                rectangle_t *slot;
                if (xQueueReceive(ready, &slot, pdMS_TO_TICKS(500)) == pdTRUE) {
                    bool ok = slot->connection != generation || send_rectangle(fd, slot);
                    xQueueSend(idle, &slot, 0);
                    if (!ok) break;
                } else {
                    uint8_t byte;
                    if (recv(fd, &byte, 1, MSG_DONTWAIT) >= 0 || errno != EWOULDBLOCK) break;
                }
            }
            atomic_store(&connected, 0);
            ESP_LOGW(TAG, "Viewer disconnected; retrying");
        }
        if (fd >= 0) close(fd);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

#endif

esp_err_t external_display_init(void)
{
#if CONFIG_MACHINE_MIRROR_USB
    usb_serial_jtag_driver_config_t config = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    config.tx_buffer_size = 4096;
    esp_err_t err = usb_serial_jtag_driver_install(&config);
    if (err != ESP_OK) return err;
#else
    viewer.sin_family = AF_INET;
    viewer.sin_port = htons(CONFIG_MACHINE_MIRROR_PORT);
    if (inet_pton(AF_INET, CONFIG_MACHINE_MIRROR_IPV4, &viewer.sin_addr) != 1) return ESP_ERR_INVALID_ARG;
    uint32_t addr = ntohl(viewer.sin_addr.s_addr);
    if ((addr >> 24) != 10 && (addr >> 20) != 0xac1 && (addr >> 16) != 0xc0a8) {
        ESP_LOGE(TAG, "Use an RFC 1918 development network");
        return ESP_ERR_INVALID_ARG;
    }

#endif
    idle = xQueueCreate(SLOT_COUNT, sizeof(rectangle_t *));
    ready = xQueueCreate(SLOT_COUNT, sizeof(rectangle_t *));
    if (idle && ready) {
        for (int i = 0; i < SLOT_COUNT; ++i) {
            rectangle_t *slot = &slots[i];
            xQueueSend(idle, &slot, 0);
        }
        if (xTaskCreate(sender, "lcd_sender", 4096, NULL, 1, NULL) == pdPASS) return ESP_OK;
    }
    if (idle) vQueueDelete(idle);
    if (ready) vQueueDelete(ready);
#if CONFIG_MACHINE_MIRROR_USB
    ESP_ERROR_CHECK(usb_serial_jtag_driver_uninstall());
#endif
    return ESP_ERR_NO_MEM;
}
