#include <stdatomic.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "host/ble_att.h"
#include "host/ble_hs.h"

#include "ble_commands.h"
#include "module_ble.h"
#include "servo.h"

static const char *TAG = "test_ble_dispense";
static QueueHandle_t commands;
static atomic_bool busy;

// The shared GATT service calls this in the NimBLE host task.
int ble_commands_write(struct os_mbuf *data)
{
    static const char command[] = "dispense";
    char text[sizeof(command) - 1];
    uint16_t length = OS_MBUF_PKTLEN(data);
    if (length != sizeof(text) ||
        ble_hs_mbuf_to_flat(data, text, sizeof(text), &length) ||
        memcmp(text, command, sizeof(text))) {
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
    if (atomic_exchange(&busy, true)) return BLE_ATT_ERR_INSUFFICIENT_RES;
    uint32_t subscription = module_ble_subscription();
    if (xQueueSend(commands, &subscription, 0) != pdTRUE) {
        atomic_store(&busy, false);
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return 0;
}

static void send_state(uint32_t subscription, const char *state)
{
    ESP_LOGI(TAG, "%s", state);
    if (!module_ble_indicate(subscription, state, strlen(state))) {
        ESP_LOGW(TAG, "Could not send state to the original subscriber");
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(servo_init());
    commands = xQueueCreate(1, sizeof(uint32_t));
    ESP_ERROR_CHECK(commands ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(module_ble_init());
    ESP_LOGW(TAG, "Bench test: 'dispense' moves the servo without sensor verification");

    for (;;) {
        uint32_t subscription;
        if (xQueueReceive(commands, &subscription, portMAX_DELAY) != pdTRUE) continue;
        send_state(subscription, "dispensing");
        esp_err_t err = dispense(SERVO_RELEASE_DEG, SERVO_LOAD_DEG);
        if (err != ESP_OK) ESP_LOGE(TAG, "Servo error: %s", esp_err_to_name(err));
        atomic_store(&busy, false);
        send_state(subscription, err == ESP_OK ? "idle" : "motionFailed");
    }
}
