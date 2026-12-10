#include "input_driver.h"

#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "task_config.h"

#if CONFIG_ESP_CONSOLE_UART
#include "driver/uart.h"
#else
#include "driver/usb_serial_jtag.h"
#endif

#define INPUT_LINE_SIZE (sizeof("card ") - 1 + USER_AUTH_CARD_IDENTIFIER_SIZE)
#define INPUT_RX_BUFFER_SIZE 1024

static const char *TAG = "mock_input";

static bool parse_command(const char *line, input_event_t *event)
{
    event->value = 0;
    if (strcmp(line, "ok") == 0) {
        event->kind = INPUT_OK;
    } else if (strcmp(line, "cancel") == 0) {
        event->kind = INPUT_CANCEL;
    } else if (strncmp(line, "card ", 5) == 0) {
        const char *card = line + 5;
        if (!user_auth_valid_card_identifier(card)) return false;
        event->kind = INPUT_CARD;
        memcpy(event->card_identifier, card, strlen(card) + 1);
    } else if (strncmp(line, "encoder ", 8) == 0) {
        const char *number = line + 8;
        char *end;
        errno = 0;
        long value = strtol(number, &end, 10);
        if (number == end || *end != '\0' || errno == ERANGE ||
            value < INT32_MIN || value > INT32_MAX || value == 0) {
            return false;
        }
        event->kind = INPUT_ENCODER;
        event->value = (int32_t)value;
    } else {
        return false;
    }
    return true;
}

static void input_task(void *arg)
{
    QueueHandle_t queue = arg;
    char line[INPUT_LINE_SIZE];
    size_t length = 0;
    bool invalid = false;
    uint8_t byte;

    ESP_LOGI(TAG, "serial mock ready: ok, cancel, encoder <steps>, card <identifier>");
    for (;;) {
#if CONFIG_ESP_CONSOLE_UART
        int count = uart_read_bytes(CONFIG_ESP_CONSOLE_UART_NUM, &byte, 1, portMAX_DELAY);
#else
        int count = usb_serial_jtag_read_bytes(&byte, 1, portMAX_DELAY);
#endif
        if (count < 0) {
            ESP_LOGE(TAG, "Serial read failed");
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        if (count > 0) {
            char c = (char)byte;
            if (c == '\r' || c == '\n') {
                if (invalid) {
                    ESP_LOGW(TAG, "Invalid or oversized serial command");
                } else if (length > 0) {
                    input_event_t event = {0};
                    line[length] = '\0';
                    if (!parse_command(line, &event)) {
                        ESP_LOGW(TAG, "Invalid serial command");
                    } else if (xQueueSend(queue, &event, 0) != pdTRUE) {
                        ESP_LOGW(TAG, "Input queue full; command rejected");
                    }
                }
                length = 0;
                invalid = false;
            } else if (c == '\0' || length == sizeof(line) - 1) {
                invalid = true;
            } else if (!invalid) {
                line[length++] = c;
            }
        }
    }
}

esp_err_t input_driver_start(QueueHandle_t queue)
{
    if (queue == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
#if CONFIG_ESP_CONSOLE_UART
    esp_err_t err = uart_driver_install(CONFIG_ESP_CONSOLE_UART_NUM, INPUT_RX_BUFFER_SIZE,
                                        0, 0, NULL, 0);
#else
    usb_serial_jtag_driver_config_t config = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    config.rx_buffer_size = INPUT_RX_BUFFER_SIZE;
    esp_err_t err = usb_serial_jtag_driver_install(&config);
#endif
    if (err != ESP_OK) {
        return err;
    }
    if (xTaskCreatePinnedToCore(input_task, "mock_input", MOCK_INPUT_STACK, queue, MOCK_INPUT_PRIORITY, NULL, MOCK_INPUT_CORE) != pdPASS) {
#if CONFIG_ESP_CONSOLE_UART
        ESP_ERROR_CHECK(uart_driver_delete(CONFIG_ESP_CONSOLE_UART_NUM));
#else
        ESP_ERROR_CHECK(usb_serial_jtag_driver_uninstall());
#endif
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
