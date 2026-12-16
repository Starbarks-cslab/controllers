#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "command.h"
#include "ir-sensor/ir_sensor.h"
#include "load-cell/load_cell.h"
#include "servo/servo.h"

#define TEST_UUID(id) BLE_UUID128_DECLARE(0x81, 0xd4, 0x38, 0xe7, 0x64, 0x1b, 0x91, 0xad, \
                                         0x13, 0x49, 0x16, 0xc7, id, 0x00, 0x37, 0xb3)

static const char *TAG = "module_ble_test";
static const char name[] = "ModuleBLETest";
static uint8_t address_type;
static atomic_uint session;
static atomic_bool busy;

typedef struct {
    command_t command;
    unsigned session;
} request_t;

static QueueHandle_t motion_queue, tare_queue;

typedef struct {
    uint16_t handle;
    atomic_uint subscriber;
    char value[21];
} channel_t;

static channel_t weight = {.subscriber = BLE_HS_CONN_HANDLE_NONE, .value = "TARE REQUIRED"};
static channel_t beam = {.subscriber = BLE_HS_CONN_HANDLE_NONE};
static channel_t status = {.subscriber = BLE_HS_CONN_HANDLE_NONE, .value = "READY"};
static channel_t raw_counts = {.subscriber = BLE_HS_CONN_HANDLE_NONE, .value = "STARTING"};
static channel_t *const channels[] = {&weight, &beam, &status, &raw_counts};
static portMUX_TYPE value_lock = portMUX_INITIALIZER_UNLOCKED;

static const char *beam_state(bool blocked)
{
    return blocked ? "BLOCKED" : "CLEAR";
}

static void publish(channel_t *channel, const char *text)
{
    size_t length = strlen(text);
    if (length >= sizeof(channel->value)) {
        ESP_LOGE(TAG, "Value too long: %s", text);
        return;
    }
    portENTER_CRITICAL(&value_lock);
    memcpy(channel->value, text, length + 1);
    portEXIT_CRITICAL(&value_lock);

    unsigned conn = atomic_load(&channel->subscriber);
    if (conn == BLE_HS_CONN_HANDLE_NONE) return;
    struct os_mbuf *data = ble_hs_mbuf_from_flat(text, length);
    if (!data) {
        ESP_LOGE(TAG, "Cannot allocate notification");
        return;
    }
    int rc = ble_gatts_notify_custom(conn, channel->handle, data);
    if (rc) ESP_LOGW(TAG, "Notification failed: %d", rc);
}

static int read_value(uint16_t conn, uint16_t handle, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    channel_t *channel = arg;
    char copy[sizeof(channel->value)];
    portENTER_CRITICAL(&value_lock);
    memcpy(copy, channel->value, sizeof(copy));
    portEXIT_CRITICAL(&value_lock);
    const char *text = channel == &beam ? beam_state(ir_sensor_is_blocked()) : copy;
    return os_mbuf_append(ctxt->om, text, strlen(text)) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
}

static int write_command(uint16_t conn, uint16_t handle, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    char text[8];
    uint16_t length = OS_MBUF_PKTLEN(ctxt->om);
    if (!length || length > sizeof(text) ||
        ble_hs_mbuf_to_flat(ctxt->om, text, sizeof(text), &length))
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    request_t request = {parse_command(text, length), atomic_load(&session)};
    if (request.command.kind == INVALID) return 0x80;
    if (atomic_exchange(&busy, true)) return 0x81;
    bool tare = request.command.kind == TARE;
    if (!tare && ir_sensor_is_blocked()) {
        publish(&status, "BLOCKED");
        atomic_store(&busy, false);
        return 0x82;
    }
    publish(&status, "BUSY");
    if (xQueueSend(tare ? tare_queue : motion_queue, &request, 0) != pdTRUE) {
        publish(&status, "QUEUE ERROR");
        atomic_store(&busy, false);
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return 0;
}

static const struct ble_gatt_chr_def characteristics[] = {
    {.uuid = TEST_UUID(1), .access_cb = write_command, .flags = BLE_GATT_CHR_F_WRITE},
    {.uuid = TEST_UUID(2), .access_cb = read_value, .arg = &weight,
     .val_handle = &weight.handle, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY},
    {.uuid = TEST_UUID(3), .access_cb = read_value, .arg = &beam,
     .val_handle = &beam.handle, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY},
    {.uuid = TEST_UUID(4), .access_cb = read_value, .arg = &status,
     .val_handle = &status.handle, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY},
    {.uuid = TEST_UUID(5), .access_cb = read_value, .arg = &raw_counts,
     .val_handle = &raw_counts.handle, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY},
    {0},
};

static const struct ble_gatt_svc_def services[] = {
    {.type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = TEST_UUID(0), .characteristics = characteristics},
    {0},
};

static void finish(const char *result)
{
    publish(&status, result);
    atomic_store(&busy, false);
}

static void motion_task(void *arg)
{
    request_t request;
    for (;;) {
        xQueueReceive(motion_queue, &request, portMAX_DELAY);
        if (request.session != atomic_load(&session)) {
            finish("CANCELLED");
        } else if (ir_sensor_is_blocked()) {
            finish("BLOCKED");
        } else {
            bool cycle = request.command.kind == DISPENSE;
            esp_err_t err = cycle ? dispense(SERVO_RELEASE_DEG, SERVO_LOAD_DEG)
                                  : servo_move_to(request.command.angle);
            finish(err != ESP_OK ? "SERVO ERROR" : cycle ? "CYCLE DONE" : "ANGLE DONE");
        }
    }
}

static void weight_task(void *arg)
{
    bool ready = false;
    bool tared = false;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last, pdMS_TO_TICKS(300));
        if (!ready) {
            ready = load_cell_init() == ESP_OK;
            publish(&weight, ready ? "TARE REQUIRED" : "HX711 ERROR");
            if (!ready) publish(&raw_counts, "HX711 ERROR");
        }
        request_t request;
        if (xQueueReceive(tare_queue, &request, 0) == pdTRUE) {
            if (request.session != atomic_load(&session)) {
                finish("CANCELLED");
                continue;
            }
            publish(&weight, "TARING");
            publish(&raw_counts, "TARING");
            tared = ready && load_cell_tare(5) == ESP_OK;
            last = xTaskGetTickCount();
            if (!tared) {
                publish(&weight, "HX711 ERROR");
                publish(&raw_counts, "HX711 ERROR");
            }
            finish(tared ? "TARE DONE" : "TARE ERROR");
            continue;
        }
        if (!ready) continue;
        int32_t raw;
        esp_err_t err = load_cell_read_raw(&raw, LOAD_CELL_SAMPLE_TIMEOUT);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "HX711 read failed: %s", esp_err_to_name(err));
            publish(&weight, "HX711 ERROR");
            publish(&raw_counts, "HX711 ERROR");
            ready = tared = false;
            continue;
        }
        char text[21];
        snprintf(text, sizeof(text), "%ld", (long)raw);
        publish(&raw_counts, text);
        if (tared) {
            snprintf(text, sizeof(text), "%.2f g", load_cell_raw_to_grams(raw));
            publish(&weight, text);
        }
        ESP_LOGI(TAG, "raw=%ld weight=%s", (long)raw, tared ? text : "TARE REQUIRED");
    }
}

static void disconnect(void)
{
    atomic_fetch_add(&session, 1);
    for (size_t i = 0; i < sizeof(channels) / sizeof(channels[0]); ++i)
        atomic_store(&channels[i]->subscriber, BLE_HS_CONN_HANDLE_NONE);
}

static void advertise(void);

static int gap_event(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status) advertise();
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        disconnect();
        advertise();
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        advertise();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        for (size_t i = 0; i < sizeof(channels) / sizeof(channels[0]); ++i) {
            channel_t *channel = channels[i];
            if (event->subscribe.attr_handle == channel->handle)
                atomic_store(&channel->subscriber, event->subscribe.cur_notify ?
                             event->subscribe.conn_handle : BLE_HS_CONN_HANDLE_NONE);
        }
        break;
    }
    return 0;
}

static void advertise(void)
{
    const struct ble_hs_adv_fields fields = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .name = (const uint8_t *)name, .name_len = sizeof(name) - 1, .name_is_complete = 1,
    };
    const struct ble_gap_adv_params params = {
        .conn_mode = BLE_GAP_CONN_MODE_UND, .disc_mode = BLE_GAP_DISC_MODE_GEN,
    };
    int rc = ble_gap_adv_set_fields(&fields);
    if (!rc) rc = ble_gap_adv_start(address_type, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    if (rc) ESP_LOGE(TAG, "Advertising failed: %d", rc);
}

static void on_sync(void)
{
    int rc = ble_hs_id_infer_auto(0, &address_type);
    if (rc) ESP_LOGE(TAG, "BLE address failed: %d", rc);
    else advertise();
}

static void on_reset(int reason)
{
    disconnect();
    ESP_LOGE(TAG, "BLE reset: %d", reason);
}

static void host_task(void *arg)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void app_main(void)
{
    ESP_ERROR_CHECK(ir_sensor_init());
    ESP_ERROR_CHECK(servo_init());
    motion_queue = xQueueCreate(1, sizeof(request_t));
    tare_queue = xQueueCreate(1, sizeof(request_t));
    ESP_ERROR_CHECK(motion_queue && tare_queue ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(nimble_port_init());
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ESP_ERROR_CHECK(ble_svc_gap_device_name_set(name));
    ESP_ERROR_CHECK(ble_gatts_count_cfg(services));
    ESP_ERROR_CHECK(ble_gatts_add_svcs(services));
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ESP_ERROR_CHECK(xTaskCreate(motion_task, "motion", 4096, NULL, 5, NULL) == pdPASS ?
                    ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(weight_task, "weight", 4096, NULL, 4, NULL) == pdPASS ?
                    ESP_OK : ESP_ERR_NO_MEM);
    nimble_port_freertos_init(host_task);

    ir_sensor_event_t event;
    for (;;) {
        if (ir_sensor_wait_event(&event, portMAX_DELAY))
            publish(&beam, beam_state(event.blocked));
    }
}
