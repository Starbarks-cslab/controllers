#include "ble/ble.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "sdkconfig.h"
#include "host/ble_att.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

static const char *TAG = "ble";
static uint8_t own_addr_type;
static portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;
static bool ready;
static ble_module_callback_t module_callback;

static const ble_uuid128_t service_uuid = BLE_UUID128_INIT(
    0x01, 0x50, 0x91, 0x9d, 0x6b, 0x6b, 0x08, 0x8f,
    0x77, 0x4e, 0xc5, 0x2d, 0x00, 0x00, 0xe1, 0xa5);
static const ble_uuid128_t command_uuid = BLE_UUID128_INIT(
    0x01, 0x50, 0x91, 0x9d, 0x6b, 0x6b, 0x08, 0x8f,
    0x77, 0x4e, 0xc5, 0x2d, 0x01, 0x00, 0xe1, 0xa5);
static const ble_uuid128_t status_uuid = BLE_UUID128_INIT(
    0x01, 0x50, 0x91, 0x9d, 0x6b, 0x6b, 0x08, 0x8f,
    0x77, 0x4e, 0xc5, 0x2d, 0x02, 0x00, 0xe1, 0xa5);

typedef struct {
    bool used;
    ble_addr_t address;
    uint16_t connection;
    uint16_t service_start;
    uint16_t service_end;
    uint16_t status_handle;
    uint16_t command_handle;
    uint16_t descriptor_end;
    uint16_t cccd_handle;
    uint32_t link_id;
} module_peer_t;

static module_peer_t peers[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];

/* NimBLE owns peers. Other tasks see only these locked, generation-tagged
 * routes: a connection handle can be reused while an indication is queued. */
typedef struct {
    uint32_t link_id;
    char dispenser_id[33];
    char module_id[33];
    TickType_t received;
    double weight;
    bool writable;
    bool idle;
} module_route_t;

static module_route_t routes[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
static uint32_t next_link;
static struct ble_npl_event write_event;
static struct {
    uint32_t id;
    uint32_t link_id;
    TickType_t started;
    bool sent;
    esp_err_t result;
    char reason[96];
} command;

/* Three missed 1 s indications; 9 s cycle + 1 s report + 2 s margin. */
#define FRESH_TICKS pdMS_TO_TICKS(3000)
#define RESULT_TICKS pdMS_TO_TICKS(12000)

static void finish_locked(esp_err_t result, const char *reason)
{
    command.result = result;
    strlcpy(command.reason, reason, sizeof(command.reason));
}

static bool pending_locked(TickType_t now)
{
    if (command.result != ESP_ERR_NOT_FINISHED) return false;
    if (now - command.started < RESULT_TICKS) return true;
    finish_locked(ESP_ERR_TIMEOUT, "Dispense timed out");
    return false;
}

bool ble_accept_status(const ble_module_message_t *message, const module_status_t *status)
{
    const bool success = strcmp(status->state, "dispenseSucceeded") == 0;
    const bool terminal = success || strcmp(status->state, "dispenseFailed") == 0;
    bool accepted = false;
    portENTER_CRITICAL(&status_lock);
    for (size_t i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; ++i) {
        module_route_t *route = &routes[i];
        if (!route->link_id || route->link_id != message->link_id) continue;
        if (route->module_id[0] && strcmp(route->module_id, status->module_id)) break;
        if (terminal) {
            if (command.link_id != route->link_id || !command.sent ||
                command.id != status->request_id || !pending_locked(xTaskGetTickCount())) break;
            finish_locked(success ? ESP_OK : ESP_FAIL, success ? "Dispensed" :
                          strcmp(status->fault, "none") ? status->fault : "Dispense failed");
        }
        memcpy(route->module_id, status->module_id, sizeof(route->module_id));
        memcpy(route->dispenser_id, status->dispenser_id, sizeof(route->dispenser_id));
        route->received = message->received_tick;
        route->weight = status->weight_grams;
        route->idle = route->writable && status->weight_grams > 0 && strcmp(status->state, "idle") == 0 &&
                      strcmp(status->fault, "none") == 0 && !status->ir_detected &&
                      !(command.link_id == route->link_id && command.result == ESP_ERR_NOT_FINISHED);
        accepted = true;
        break;
    }
    portEXIT_CRITICAL(&status_lock);
    return accepted;
}

static module_route_t *find_locked(const char *module_id, TickType_t now)
{
    module_route_t *found = NULL;
    for (size_t i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; ++i) {
        module_route_t *route = &routes[i];
        if (route->link_id && !strcmp(route->module_id, module_id) &&
            now - route->received < FRESH_TICKS) {
            if (found) return NULL; /* Ambiguous identity. */
            found = route;
        }
    }
    return found;
}

bool ble_module_available(const char *module_id, double *weight_grams)
{
    portENTER_CRITICAL(&status_lock);
    module_route_t *route = find_locked(module_id, xTaskGetTickCount());
    *weight_grams = route ? route->weight : 0;
    bool available = route && route->idle;
    portEXIT_CRITICAL(&status_lock);
    return available;
}

static int on_written(uint16_t connection, const struct ble_gatt_error *error,
                      struct ble_gatt_attr *attr, void *arg)
{
    (void)connection;
    (void)attr;
    uint32_t id = (uintptr_t)arg;
    if (error->status) {
        portENTER_CRITICAL(&status_lock);
        if (command.id == id && pending_locked(xTaskGetTickCount())) {
            finish_locked(ESP_FAIL, "Module rejected command or write failed");
        }
        portEXIT_CRITICAL(&status_lock);
    }
    ESP_LOGI(TAG, "Dispense write request=%" PRIu32 " ATT status=%d", id, error->status);
    return 0;
}

static void send_command(struct ble_npl_event *event)
{
    (void)event;
    uint32_t id = 0;
    module_route_t target = {0};
    module_peer_t *peer = NULL;
    portENTER_CRITICAL(&status_lock);
    if (pending_locked(xTaskGetTickCount()) && !command.sent) {
        for (size_t i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; ++i) {
            if (routes[i].link_id != command.link_id) continue;
            id = command.id;
            target = routes[i];
            peer = &peers[i];
            command.sent = true;
            break;
        }
    }
    portEXIT_CRITICAL(&status_lock);
    if (!peer) return;
    /* Both identifiers passed module_status_parse's bounded ID alphabet. */
    char json[192];
    int length = snprintf(json, sizeof(json),
        "{\"command\":\"dispense\",\"dispenserId\":\"%s\",\"moduleId\":\"%s\",\"requestId\":%" PRIu32 "}",
        target.dispenser_id, target.module_id, id);
    if (length <= 0 || (size_t)length >= sizeof(json) ||
        ble_gattc_write_flat(peer->connection, peer->command_handle, json, length,
                             on_written, (void *)(uintptr_t)id) != 0) {
        portENTER_CRITICAL(&status_lock);
        if (command.id == id && pending_locked(xTaskGetTickCount())) {
            finish_locked(ESP_FAIL, "Cannot start BLE write");
        }
        portEXIT_CRITICAL(&status_lock);
    }
}

esp_err_t ble_dispense(const char *module_id, uint32_t request_id)
{
    if (!module_id || !request_id) return ESP_ERR_INVALID_ARG;
    portENTER_CRITICAL(&status_lock);
    TickType_t now = xTaskGetTickCount();
    module_route_t *route = find_locked(module_id, now);
    bool accepted = route && route->idle && !command.id;
    if (accepted) {
        command.id = request_id;
        command.link_id = route->link_id;
        command.started = now;
        command.sent = false;
        command.result = ESP_ERR_NOT_FINISHED;
        route->idle = false;
    }
    portEXIT_CRITICAL(&status_lock);
    if (!accepted) return ESP_ERR_INVALID_STATE;
    ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &write_event);
    return ESP_OK;
}

esp_err_t ble_dispense_result(uint32_t request_id, char *reason, size_t size)
{
    if (!request_id || !reason || !size) return ESP_ERR_INVALID_ARG;
    portENTER_CRITICAL(&status_lock);
    esp_err_t result = ESP_ERR_INVALID_STATE;
    if (command.id == request_id) {
        if (!pending_locked(xTaskGetTickCount())) {
            strlcpy(reason, command.reason, size);
            command.id = 0;
        }
        result = command.result;
    }
    portEXIT_CRITICAL(&status_lock);
    return result;
}

static void set_ready(bool value)
{
    portENTER_CRITICAL(&status_lock);
    ready = value;
    portEXIT_CRITICAL(&status_lock);
}

bool ble_is_ready(void)
{
    portENTER_CRITICAL(&status_lock);
    bool is_ready = ready;
    portEXIT_CRITICAL(&status_lock);
    return is_ready;
}

static int gap_event(struct ble_gap_event *event, void *arg);

static void start_scan(void)
{
    bool capacity = false;
    for (size_t i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; ++i) {
        if (peers[i].used && peers[i].connection == BLE_HS_CONN_HANDLE_NONE) {
            return;
        }
        capacity |= !peers[i].used;
    }
    if (!capacity || ble_gap_disc_active()) {
        set_ready(true);
        return;
    }
    const struct ble_gap_disc_params params = {
        .filter_duplicates = 0,
        .passive = 1,
        .itvl = 0x0060,
        .window = 0x0030,
    };
    int rc = ble_gap_disc(own_addr_type, BLE_HS_FOREVER, &params, gap_event, NULL);
    set_ready(rc == 0);
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot start BLE scan: %d", rc);
    }
}

static void fail_peer(module_peer_t *peer, const char *operation, int rc)
{
    ESP_LOGE(TAG, "%s failed for BLE connection %u: %d", operation, peer->connection, rc);
    int terminate_rc = ble_gap_terminate(peer->connection, BLE_ERR_REM_USER_CONN_TERM);
    if (terminate_rc != 0) {
        ESP_LOGE(TAG, "Cannot disconnect failed BLE peer: %d", terminate_rc);
        set_ready(false);
    }
}

static int on_subscribed(uint16_t conn_handle, const struct ble_gatt_error *error,
                         struct ble_gatt_attr *attr, void *arg)
{
    (void)conn_handle;
    (void)attr;
    module_peer_t *peer = arg;
    if (error->status != 0) {
        fail_peer(peer, "Status subscription", error->status);
    } else {
        if (++next_link == 0) ++next_link;
        peer->link_id = next_link;
        portENTER_CRITICAL(&status_lock);
        routes[peer - peers] = (module_route_t){
            .link_id = next_link,
            .writable = peer->command_handle != 0,
        };
        portEXIT_CRITICAL(&status_lock);
        ESP_LOGI(TAG, "Subscribed to module status on connection %u", peer->connection);
    }
    return 0;
}

static int on_descriptor(uint16_t conn_handle, const struct ble_gatt_error *error,
                         uint16_t chr_val_handle, const struct ble_gatt_dsc *descriptor,
                         void *arg)
{
    (void)chr_val_handle;
    module_peer_t *peer = arg;
    if (error->status == 0) {
        if (ble_uuid_u16(&descriptor->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
            peer->cccd_handle = descriptor->handle;
        }
    } else if (error->status == BLE_HS_EDONE && peer->cccd_handle != 0) {
        const uint8_t indications[] = {0x02, 0x00};
        int rc = ble_gattc_write_flat(conn_handle, peer->cccd_handle, indications,
                                     sizeof(indications), on_subscribed, peer);
        if (rc != 0) {
            fail_peer(peer, "Start status subscription", rc);
        }
    } else {
        fail_peer(peer, "Status descriptor discovery", error->status);
    }
    return 0;
}

static int on_characteristic(uint16_t conn_handle, const struct ble_gatt_error *error,
                             const struct ble_gatt_chr *characteristic, void *arg)
{
    module_peer_t *peer = arg;
    if (error->status == 0) {
        if (ble_uuid_cmp(&characteristic->uuid.u, &command_uuid.u) == 0 &&
            (characteristic->properties & BLE_GATT_CHR_PROP_WRITE)) {
            peer->command_handle = characteristic->val_handle;
        }
        if (ble_uuid_cmp(&characteristic->uuid.u, &status_uuid.u) == 0 &&
            (characteristic->properties & BLE_GATT_CHR_PROP_INDICATE)) {
            peer->status_handle = characteristic->val_handle;
            peer->descriptor_end = peer->service_end;
        } else if (peer->status_handle != 0 &&
                   characteristic->def_handle > peer->status_handle &&
                   characteristic->def_handle <= peer->descriptor_end) {
            peer->descriptor_end = characteristic->def_handle - 1;
        }
    } else if (error->status == BLE_HS_EDONE && peer->status_handle != 0 &&
               peer->descriptor_end > peer->status_handle) {
        int rc = ble_gattc_disc_all_dscs(conn_handle, peer->status_handle,
                                       peer->descriptor_end, on_descriptor, peer);
        if (rc != 0) {
            fail_peer(peer, "Start descriptor discovery", rc);
        }
    } else {
        fail_peer(peer, "Status characteristic discovery", error->status);
    }
    return 0;
}

static int on_service(uint16_t conn_handle, const struct ble_gatt_error *error,
                      const struct ble_gatt_svc *service, void *arg)
{
    module_peer_t *peer = arg;
    if (error->status == 0) {
        peer->service_start = service->start_handle;
        peer->service_end = service->end_handle;
    } else if (error->status == BLE_HS_EDONE && peer->service_start != 0) {
        int rc = ble_gattc_disc_all_chrs(conn_handle, peer->service_start,
                                       peer->service_end, on_characteristic, peer);
        if (rc != 0) {
            fail_peer(peer, "Start characteristic discovery", rc);
        }
    } else {
        fail_peer(peer, "ModuleControl service discovery", error->status);
    }
    return 0;
}

static int on_mtu(uint16_t conn_handle, const struct ble_gatt_error *error,
                  uint16_t mtu, void *arg)
{
    module_peer_t *peer = arg;
    if (error->status != 0 || mtu < 256) {
        fail_peer(peer, "Module status MTU negotiation",
                  error->status != 0 ? error->status : BLE_HS_EMSGSIZE);
        return 0;
    }
    int rc = ble_gattc_disc_svc_by_uuid(conn_handle, &service_uuid.u, on_service, peer);
    if (rc != 0) {
        fail_peer(peer, "Start service discovery", rc);
    }
    return 0;
}

static void connect_module(const struct ble_gap_disc_desc *device)
{
    struct ble_hs_adv_fields fields;
    if (ble_hs_adv_parse_fields(&fields, device->data, device->length_data) != 0) {
        ESP_LOGW(TAG, "Cannot parse BLE advertisement");
        return;
    }
    bool module = false;
    for (size_t i = 0; i < fields.num_uuids128; ++i) {
        module |= ble_uuid_cmp(&fields.uuids128[i].u, &service_uuid.u) == 0;
    }
    if (!module) {
        return;
    }
    module_peer_t *available = NULL;
    for (size_t i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; ++i) {
        if (peers[i].used) {
            if (peers[i].connection == BLE_HS_CONN_HANDLE_NONE ||
                (peers[i].address.type == device->addr.type &&
                 memcmp(peers[i].address.val, device->addr.val, sizeof(device->addr.val)) == 0)) {
                return;
            }
        } else if (available == NULL) {
            available = &peers[i];
        }
    }
    if (available == NULL) {
        return;
    }
    *available = (module_peer_t) {
        .used = true,
        .address = device->addr,
        .connection = BLE_HS_CONN_HANDLE_NONE,
    };
    int rc = ble_gap_disc_cancel();
    if (rc == 0) {
        rc = ble_gap_connect(own_addr_type, &available->address, 10000, NULL, gap_event, available);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot connect to module: %d", rc);
        memset(available, 0, sizeof(*available));
        start_scan();
    }
}

static int gap_event(struct ble_gap_event *event, void *arg)
{
    module_peer_t *peer = arg;
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        connect_module(&event->disc);
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        start_scan();
        break;
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status != 0) {
            ESP_LOGW(TAG, "Module connection failed: %d", event->connect.status);
            memset(peer, 0, sizeof(*peer));
        } else {
            peer->connection = event->connect.conn_handle;
            int rc = ble_gattc_exchange_mtu(peer->connection, on_mtu, peer);
            if (rc != 0) {
                fail_peer(peer, "Start MTU exchange", rc);
            }
        }
        start_scan();
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "Module disconnected: %d", event->disconnect.reason);
        portENTER_CRITICAL(&status_lock);
        routes[peer - peers] = (module_route_t){0};
        if (command.link_id == peer->link_id && pending_locked(xTaskGetTickCount())) {
            finish_locked(ESP_FAIL, "Module disconnected; dispense outcome unknown");
        }
        portEXIT_CRITICAL(&status_lock);
        memset(peer, 0, sizeof(*peer));
        start_scan();
        break;
    case BLE_GAP_EVENT_NOTIFY_RX:
        if (peer->link_id && event->notify_rx.indication &&
            event->notify_rx.attr_handle == peer->status_handle) {
            ble_module_message_t message = {.link_id = peer->link_id, .received_tick = xTaskGetTickCount()};
            message.length = OS_MBUF_PKTLEN(event->notify_rx.om);
            if (message.length == 0 || message.length >= sizeof(message.json)) {
                ESP_LOGW(TAG, "Invalid BLE status length: %u", (unsigned)message.length);
            } else if (os_mbuf_copydata(event->notify_rx.om, 0, message.length, message.json) != 0) {
                ESP_LOGE(TAG, "Cannot copy BLE module status");
            } else {
                module_callback(&message);
            }
        }
        break;
    default:
        break;
    }
    return 0;
}

static void on_reset(int reason)
{
    set_ready(false);
    portENTER_CRITICAL(&status_lock);
    memset(routes, 0, sizeof(routes));
    if (pending_locked(xTaskGetTickCount())) finish_locked(ESP_FAIL, "BLE reset; dispense outcome unknown");
    portEXIT_CRITICAL(&status_lock);
    memset(peers, 0, sizeof(peers));
    ESP_LOGE(TAG, "BLE host reset (reason %d)", reason);
}

static void on_sync(void)
{
    int rc = ble_hs_id_infer_auto(0, &own_addr_type);
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot determine BLE address type: %d", rc);
        return;
    }

    start_scan();
    ESP_LOGI(TAG, "BLE central scanning for ModuleControl peripherals");
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t ble_init(ble_module_callback_t callback)
{
    if (callback == NULL) {
        ESP_LOGE(TAG, "Module status callback is required");
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot initialize NimBLE: %s", esp_err_to_name(err));
        return err;
    }
    int rc = ble_att_set_preferred_mtu(256);
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot configure BLE MTU: %d", rc);
        return ESP_FAIL;
    }
    module_callback = callback;
    ble_npl_event_init(&write_event, send_command, NULL);

    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host_task);
    return ESP_OK;
}
