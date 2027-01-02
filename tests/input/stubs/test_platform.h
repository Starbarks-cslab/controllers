#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef int esp_err_t;
typedef void *QueueHandle_t;
typedef int BaseType_t;
typedef unsigned TickType_t;
typedef int portMUX_TYPE;

typedef enum { INPUT_CARD, INPUT_ENCODER, INPUT_OK, INPUT_CANCEL } input_kind_t;
typedef struct { input_kind_t kind; int32_t value; char card_identifier[64]; } input_event_t;
typedef struct {
    uint64_t pin_bit_mask;
    int mode;
    int pull_up_en;
    int intr_type;
} gpio_config_t;

#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_ARG 1
#define ESP_ERR_INVALID_STATE 2
#define ESP_ERR_NO_MEM 3
#define GPIO_MODE_INPUT 1
#define GPIO_PULLUP_ENABLE 1
#define GPIO_INTR_ANYEDGE 1
#define ENCODER_A_GPIO 13
#define ENCODER_B_GPIO 14
#define BUTTON_OK_GPIO 15
#define BUTTON_CANCEL_GPIO 16
#define INPUT_GPIO_MASK 0x1e000ULL
#define GPIO_INPUT_STACK 4096
#define GPIO_INPUT_PRIORITY 5
#define GPIO_INPUT_CORE 1
#define CONFIG_MACHINE_ENCODER_IDLE_MS 200
#define CONFIG_MACHINE_BUTTON_DEBOUNCE_MS 30
#define CONFIG_MACHINE_GPIO_INPUT_DIAGNOSTICS 0
#define pdFALSE 0
#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY UINT32_MAX
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) ((void)(lock))
#define portEXIT_CRITICAL(lock) ((void)(lock))
#define pdMS_TO_TICKS(ms) (ms)
#define portYIELD_FROM_ISR() ((void)0)
#define ESP_RETURN_ON_FALSE(value, err, tag, ...) do { if (!(value)) return (err); } while (0)
#define ESP_RETURN_ON_ERROR(value, tag, ...) do { esp_err_t err_ = (value); if (err_) return err_; } while (0)
#define ESP_ERROR_CHECK(value) ((void)(value))
#define ESP_LOGI(...) test_log(__VA_ARGS__)
#define ESP_LOGW(...) test_log(__VA_ARGS__)
#define ESP_LOGE(...) test_log(__VA_ARGS__)
#define WIFI_DISCONNECTED_REASON "Wi-Fi disconnected"

void test_log(const char *tag, const char *format, ...);
size_t strlcpy(char *destination, const char *source, size_t size);
bool wifi_is_connected(void);
int gpio_get_level(int pin);
int64_t esp_timer_get_time(void);
BaseType_t xQueueSendFromISR(QueueHandle_t queue, const void *item, BaseType_t *woken);
BaseType_t xQueueSend(QueueHandle_t queue, const void *item, TickType_t wait);
BaseType_t xQueueReceive(QueueHandle_t queue, void *item, TickType_t wait);
void xQueueReset(QueueHandle_t queue);
QueueHandle_t xQueueCreate(unsigned count, size_t size);
void vQueueDelete(QueueHandle_t queue);
esp_err_t gpio_config(const gpio_config_t *config);
esp_err_t gpio_install_isr_service(int flags);
esp_err_t gpio_isr_handler_add(int pin, void (*handler)(void *), void *arg);
esp_err_t gpio_isr_handler_remove(int pin);
BaseType_t xTaskCreatePinnedToCore(void (*task)(void *), const char *name, unsigned stack,
                                   void *arg, unsigned priority, void *handle, int core);
