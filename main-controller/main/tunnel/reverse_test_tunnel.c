#include "reverse_test_tunnel.h"

#include <errno.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "task_config.h"

static const char *TAG = "reverse_test_tunnel";
static int local_listener = -1;
static int relay_listener = -1;
static SemaphoreHandle_t tunnel_closed;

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

static void tunnel_task(void *arg)
{
    (void)arg;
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

    FD_ZERO(&readers);
    FD_SET(relay_listener, &readers);
    timeout = (struct timeval){.tv_sec = 8};
    ready = select(relay_listener + 1, &readers, NULL, NULL, &timeout);
    if (ready <= 0) {
        ESP_LOGE(TAG, "Relay did not connect (select=%d, errno=%d)", ready, errno);
        goto cleanup;
    }
    relay = accept(relay_listener, NULL, NULL);
    if (relay < 0) {
        ESP_LOGE(TAG, "Relay accept failed: errno %d", errno);
        goto cleanup;
    }
    ESP_LOGW(TAG, "Relaying one request over an unencrypted connection");

    for (;;) {
        FD_ZERO(&readers);
        FD_SET(local, &readers);
        FD_SET(relay, &readers);
        int max_fd = local > relay ? local : relay;
        ready = select(max_fd + 1, &readers, NULL, NULL, NULL);
        if (ready < 0) {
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
        if (!send_all(destination, buffer, (size_t)received)) break;
    }

cleanup:
    if (local >= 0) close(local);
    if (relay >= 0) close(relay);
    close(local_listener);
    close(relay_listener);
    ESP_LOGI(TAG, "Request tunnel closed");
    xSemaphoreGive(tunnel_closed);
    vTaskDelete(NULL);
}

esp_err_t reverse_test_tunnel_start(void)
{
    if (tunnel_closed == NULL) {
        tunnel_closed = xSemaphoreCreateBinary();
        if (tunnel_closed == NULL) return ESP_ERR_NO_MEM;
    }
    local_listener = listen_on(INADDR_LOOPBACK, 18081);
    if (local_listener < 0) return ESP_FAIL;
    relay_listener = listen_on(INADDR_ANY, 18082);
    if (relay_listener < 0) {
        close(local_listener);
        return ESP_FAIL;
    }
    if (xTaskCreatePinnedToCore(tunnel_task, "reverse_tunnel", 4096, NULL, 5, NULL, NETWORK_CORE) != pdPASS) {
        close(local_listener);
        close(relay_listener);
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGW(TAG, "Waiting for a development relay on TCP port 18082");
    return ESP_OK;
}

void reverse_test_tunnel_wait_closed(void)
{
    xSemaphoreTake(tunnel_closed, portMAX_DELAY);
}
