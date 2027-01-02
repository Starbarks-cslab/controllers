#include "reverse_test_tunnel.h"

#include <errno.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "task_config.h"

static const char *TAG = "reverse_test_tunnel";
static int local_listener = -1;
static int relay_listener = -1;
static SemaphoreHandle_t tunnel_closed;
static TaskHandle_t tunnel_worker;

static int listen_on(uint32_t address, uint16_t port)
{
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) {
        ESP_LOGE(TAG, "Cannot create listener: errno %d", errno);
        return -1;
    }

    int reuse = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        ESP_LOGE(TAG, "Cannot enable listener reuse: errno %d", errno);
        close(fd);
        return -1;
    }

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = htonl(address),
    };
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(fd, 1) < 0) {
        ESP_LOGE(TAG, "Cannot listen on port %u: errno %d", port, errno);
        close(fd);
        return -1;
    }
    return fd;
}

static bool send_all(int fd, const char *data, size_t size)
{
    while (size > 0) {
        int sent = send(fd, data, size, 0);
        if (sent <= 0) {
            ESP_LOGE(TAG, "Tunnel send failed: errno %d", errno);
            return false;
        }
        data += sent;
        size -= (size_t)sent;
    }
    return true;
}

static bool set_request_timeout(int fd)
{
    struct timeval timeout = {.tv_sec = 10};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0 ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) < 0) {
        ESP_LOGE(TAG, "Cannot set request timeout: errno %d", errno);
        return false;
    }
    return true;
}

static int accept_relay(void)
{
    const int64_t deadline = esp_timer_get_time() + 8000000;
    for (;;) {
        int64_t remaining = deadline - esp_timer_get_time();
        if (remaining <= 0) {
            ESP_LOGE(TAG, "No relay connection within 8 seconds");
            return -1;
        }
        fd_set readers;
        FD_ZERO(&readers);
        FD_SET(relay_listener, &readers);
        struct timeval timeout = {
            .tv_sec = remaining / 1000000,
            .tv_usec = remaining % 1000000,
        };
        int ready = select(relay_listener + 1, &readers, NULL, NULL, &timeout);
        if (ready < 0) {
            ESP_LOGE(TAG, "Relay select failed: errno %d", errno);
            return -1;
        }
        if (ready == 0) continue;
        int relay = accept(relay_listener, NULL, NULL);
        if (relay < 0) {
            ESP_LOGE(TAG, "Relay accept failed: errno %d", errno);
            return -1;
        }
        char byte;
        int received = recv(relay, &byte, sizeof(byte), MSG_PEEK | MSG_DONTWAIT);
        if (received > 0 || (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))) {
            return relay;
        }
        if (received < 0) {
            ESP_LOGW(TAG, "Discarding failed queued relay: errno %d", errno);
        } else {
            ESP_LOGW(TAG, "Discarding closed queued relay");
        }
        close(relay);
    }
}

static void relay_request(void)
{
    const int64_t started = esp_timer_get_time();
    size_t request_bytes = 0;
    size_t response_bytes = 0;
    wifi_ap_record_t ap;
    esp_err_t wifi_err = esp_wifi_sta_get_ap_info(&ap);
    if (wifi_err == ESP_OK) {
        ESP_LOGI(TAG, "Request start: RSSI=%d free=%zu largest=%zu bytes",
                 ap.rssi, heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                 heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    } else {
        ESP_LOGW(TAG, "Cannot read Wi-Fi signal: %s", esp_err_to_name(wifi_err));
    }
    int local = -1;
    int relay = -1;
    fd_set readers;
    FD_ZERO(&readers);
    FD_SET(local_listener, &readers);
    struct timeval timeout = {.tv_sec = 10};
    int ready = select(local_listener + 1, &readers, NULL, NULL, &timeout);
    if (ready <= 0) {
        ESP_LOGE(TAG, "Local request did not arrive (select=%d, errno=%d)", ready, errno);
        goto cleanup;
    }
    local = accept(local_listener, NULL, NULL);
    if (local < 0) {
        ESP_LOGE(TAG, "Local accept failed: errno %d", errno);
        goto cleanup;
    }
    if (!set_request_timeout(local)) goto cleanup;

    relay = accept_relay();
    if (relay < 0) goto cleanup;
    if (!set_request_timeout(relay)) goto cleanup;
    ESP_LOGW(TAG, "Relaying one request over an unencrypted connection");

    for (;;) {
        FD_ZERO(&readers);
        FD_SET(local, &readers);
        FD_SET(relay, &readers);
        int max_fd = local > relay ? local : relay;
        timeout = (struct timeval){.tv_sec = 10};
        ready = select(max_fd + 1, &readers, NULL, NULL, &timeout);
        if (ready == 0) {
            ESP_LOGE(TAG, "Request tunnel timed out waiting for traffic");
            break;
        } else if (ready < 0) {
            ESP_LOGE(TAG, "Tunnel select failed: errno %d", errno);
            break;
        }
        int source = FD_ISSET(local, &readers) ? local : relay;
        int destination = source == local ? relay : local;
        char buffer[1024];
        int received = recv(source, buffer, sizeof(buffer), 0);
        if (received <= 0) {
            if (received < 0) ESP_LOGE(TAG, "Tunnel receive failed: errno %d", errno);
            break;
        }
        size_t *total = source == local ? &request_bytes : &response_bytes;
        if (*total == 0) {
            ESP_LOGI(TAG, "First %s bytes: %d at %lld ms, free=%zu largest=%zu",
                     source == local ? "request" : "response", received,
                     (long long)((esp_timer_get_time() - started) / 1000),
                     heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                     heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        }
        *total += (size_t)received;
        const int64_t sending = esp_timer_get_time();
        if (!send_all(destination, buffer, (size_t)received)) break;
        int64_t send_ms = (esp_timer_get_time() - sending) / 1000;
        if (send_ms >= 100) {
            ESP_LOGW(TAG, "Slow %s send: %lld ms",
                     source == local ? "request" : "response", (long long)send_ms);
        }
    }

cleanup:
    if (local >= 0) close(local);
    if (relay >= 0) close(relay);
    ESP_LOGI(TAG, "Request tunnel closed: %lld ms, request=%zu response=%zu bytes",
             (long long)((esp_timer_get_time() - started) / 1000), request_bytes, response_bytes);
    xSemaphoreGive(tunnel_closed);
}

static void tunnel_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        relay_request();
    }
}

esp_err_t reverse_test_tunnel_init(void)
{
    if (tunnel_worker != NULL) return ESP_ERR_INVALID_STATE;
    tunnel_closed = xSemaphoreCreateBinary();
    if (tunnel_closed == NULL) {
        ESP_LOGE(TAG, "Cannot allocate tunnel completion semaphore");
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreatePinnedToCore(tunnel_task, "reverse_tunnel", 4096, NULL, 5,
                               &tunnel_worker, NETWORK_CORE) != pdPASS) {
        ESP_LOGE(TAG, "Cannot allocate tunnel worker: free=%zu largest=%zu bytes",
                 heap_caps_get_free_size(MALLOC_CAP_8BIT),
                 heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        vSemaphoreDelete(tunnel_closed);
        tunnel_closed = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t reverse_test_tunnel_listen(void)
{
    if (tunnel_worker == NULL) {
        ESP_LOGE(TAG, "Tunnel worker is not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    if (local_listener < 0) {
        local_listener = listen_on(INADDR_LOOPBACK, 18081);
        if (local_listener < 0) return ESP_FAIL;
    }
    if (relay_listener < 0) {
        relay_listener = listen_on(INADDR_ANY, 18082);
        if (relay_listener < 0) {
            close(local_listener);
            local_listener = -1;
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}

esp_err_t reverse_test_tunnel_start(void)
{
    esp_err_t err = reverse_test_tunnel_listen();
    if (err != ESP_OK) return err;
    xTaskNotifyGive(tunnel_worker);
    ESP_LOGW(TAG, "Waiting for a development relay on TCP port 18082");
    return ESP_OK;
}

void reverse_test_tunnel_wait_closed(void)
{
    xSemaphoreTake(tunnel_closed, portMAX_DELAY);
}
