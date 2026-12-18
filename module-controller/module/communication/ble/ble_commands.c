#include "ble_commands.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "host/ble_att.h"
#include "host/ble_hs.h"
#include "sdkconfig.h"
#include "module_control.h"
#include "operation.h"
#include "task_config.h"
#include "tasks.h"

static QueueHandle_t commands;

static int request_dispense(uint32_t request_id)
{
    const char *fault = measure_fault(measure_snapshot());
    operation_admission_t result = operation_reserve(request_id, !fault);
    if (result == OPERATION_BUSY) return BLE_ATT_ERR_INSUFFICIENT_RES;
    if (result == OPERATION_REJECTED) return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    if (xQueueSend(commands, &request_id, 0) != pdTRUE) {
        operation_cancel(request_id);
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return 0;
}

int ble_commands_write(struct os_mbuf *data)
{
    static const char prefix[] = MODULE_CONTROL_DISPENSE_PREFIX(CONFIG_MODULE_DISPENSER_ID,
                                                               CONFIG_MODULE_ID);
    const size_t prefix_length = sizeof(prefix) - 1;
    char json[sizeof(prefix) + 10];
    uint16_t length = OS_MBUF_PKTLEN(data);
    if (length < prefix_length + 2 || length > sizeof(json) ||
        ble_hs_mbuf_to_flat(data, json, sizeof(json), &length) ||
        memcmp(json, prefix, prefix_length) || json[length - 1] != '}' ||
        json[prefix_length] == '0') return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint64_t id = 0;
    for (size_t i = prefix_length; i + 1 < length; ++i) {
        if (json[i] < '0' || json[i] > '9') return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        id = id * 10 + json[i] - '0';
    }
    if (id > UINT32_MAX) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    // NimBLE serializes callbacks. Retain recent IDs across reconnects.
    static uint32_t recent[32];
    static size_t next;
    for (size_t i = 0; i < sizeof(recent) / sizeof(recent[0]); ++i)
        if (recent[i] == id) return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    int result = request_dispense((uint32_t)id);
    if (!result) recent[next++ % (sizeof(recent) / sizeof(recent[0]))] = (uint32_t)id;
    return result;
}

static void ble_command_task(void *arg)
{
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        uint32_t request_id;
        if (xQueueReceive(commands, &request_id, 0) == pdTRUE && !dispenser_submit(request_id)) {
            module_complete(request_id, "dispatch", false);
        }
        xTaskDelayUntil(&last, pdMS_TO_TICKS(BLE_COMMAND_PERIOD_MS));
    }
}

esp_err_t ble_command_task_start(void)
{
    commands = xQueueCreate(1, sizeof(uint32_t));
    if (!commands) return ESP_ERR_NO_MEM;
    if (xTaskCreate(ble_command_task, "ble_command", BLE_COMMAND_STACK, NULL,
                    BLE_COMMAND_PRIORITY, NULL) != pdPASS) {
        vQueueDelete(commands);
        commands = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
