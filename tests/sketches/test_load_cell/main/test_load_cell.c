#include "load_cell.h"
#include "esp_log.h"
#include "freertos/task.h"

void app_main(void)
{
    ESP_ERROR_CHECK(hx711_init());
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(300));
        if (hx711_ready()) {
            ESP_LOGI("load_cell", "raw: %ld", (long)hx711_read());
        } else {
            ESP_LOGW("load_cell", "HX711 not ready");
        }
    }
}
