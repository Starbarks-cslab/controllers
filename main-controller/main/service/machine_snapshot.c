#include "machine_snapshot.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

static const char *TAG = "machine_snapshot";

machine_stock_t machine_module_stock(const machine_module_t *module)
{
    if (!module) return MACHINE_STOCK_UNCERTAIN;
    /* A reading the module has just sent stands in for the server's confirmation. */
    const bool confirmed = module->live_weight ||
        (module->stock_state && strcmp(module->stock_state, "confirmed") == 0 &&
         module->has_weight && module->weight_observed_at);
    if (!confirmed ||
        !isfinite(module->weight_grams) || module->weight_grams < 0 ||
        !isfinite(module->sensor_tolerance) || module->sensor_tolerance < 0 ||
        !isfinite(module->unit_weight) || module->unit_weight <= 0) {
        return MACHINE_STOCK_UNCERTAIN;
    }
    return module->weight_grams - module->sensor_tolerance >= module->unit_weight
        ? MACHINE_STOCK_AVAILABLE : MACHINE_STOCK_EMPTY;
}

const char *machine_module_unavailable_reason(const machine_module_t *module)
{
    if (!module->ble_confirmed) return "Module offline";
    switch (machine_module_stock(module)) {
    case MACHINE_STOCK_EMPTY: return "Out of stock";
    case MACHINE_STOCK_UNCERTAIN: return "Stock uncertain";
    case MACHINE_STOCK_AVAILABLE: return NULL;
    }
    return "Stock uncertain";
}

static bool json_read_text(const cJSON *object, const char *name, const char **value, bool required)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!required && (!item || cJSON_IsNull(item))) {
        *value = NULL;
        return true;
    }
    if (!cJSON_IsString(item) || !*item->valuestring) {
        ESP_LOGE(TAG, "Invalid field: %s", name);
        return false;
    }
    *value = item->valuestring;
    return true;
}

static bool json_read_nonnegative_number(const cJSON *object, const char *name, double *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsNumber(item) || !isfinite(item->valuedouble) || item->valuedouble < 0) {
        ESP_LOGE(TAG, "Invalid field: %s", name);
        return false;
    }
    *value = item->valuedouble;
    return true;
}

static bool json_read_nonnegative_integer(const cJSON *object, const char *name, int64_t *value)
{
    double number;
    if (!json_read_nonnegative_number(object, name, &number)) return false;
    /* cJSON stores numbers as doubles, so larger integers cannot be represented reliably. */
    if (number > 9007199254740991.0 || floor(number) != number) {
        ESP_LOGE(TAG, "Invalid integer field: %s", name);
        return false;
    }
    *value = (int64_t)number;
    return true;
}

static bool parse_device(const cJSON *json, machine_device_t *device)
{
    return cJSON_IsObject(json) &&
           json_read_text(json, "deviceId", &device->device_id, true) &&
           json_read_text(json, "name", &device->name, true) &&
           json_read_text(json, "connection", &device->connection, true) &&
           json_read_text(json, "serviceState", &device->service_state, true) &&
           json_read_text(json, "fault", &device->fault, false) &&
           json_read_text(json, "lastStatus", &device->last_status, false);
}

static bool parse_module(const cJSON *json, machine_module_t *module)
{
    if (!cJSON_IsObject(json) ||
        !json_read_text(json, "moduleId", &module->module_id, true) ||
        !json_read_text(json, "flavorId", &module->flavor_id, true) ||
        !json_read_nonnegative_integer(json, "lowStockThreshold", &module->low_stock_threshold) ||
        !json_read_nonnegative_number(json, "unitWeight", &module->unit_weight) ||
        !json_read_nonnegative_number(json, "sensorTolerance", &module->sensor_tolerance) ||
        !json_read_nonnegative_integer(json, "verificationIntervalSeconds", &module->verification_interval_seconds) ||
        !json_read_nonnegative_integer(json, "retryLimit", &module->retry_limit) ||
        !json_read_text(json, "stockState", &module->stock_state, true) ||
        !json_read_text(json, "state", &module->state, true) ||
        !json_read_text(json, "weightObservedAt", &module->weight_observed_at, false) ||
        !json_read_text(json, "fault", &module->fault, false) ||
        !json_read_text(json, "lastStatus", &module->last_status, false)) {
        return false;
    }
    const cJSON *weight = cJSON_GetObjectItemCaseSensitive(json, "weightGrams");
    module->has_weight = weight && !cJSON_IsNull(weight);
    return !module->has_weight || json_read_nonnegative_number(json, "weightGrams", &module->weight_grams);
}

esp_err_t machine_snapshot_parse(cJSON *json, machine_snapshot_t **snapshot)
{
    if (!snapshot) return ESP_ERR_INVALID_ARG;
    *snapshot = NULL;
    if (!json) return ESP_ERR_INVALID_ARG;
    const cJSON *modules = cJSON_GetObjectItemCaseSensitive(json, "modules");
    if (!cJSON_IsObject(json) || !cJSON_IsArray(modules)) {
        ESP_LOGE(TAG, "Invalid snapshot");
        return ESP_ERR_INVALID_RESPONSE;
    }

    machine_snapshot_t *result = calloc(1, sizeof(*result));
    if (!result) return ESP_ERR_NO_MEM;
    result->module_count = (size_t)cJSON_GetArraySize(modules);
    if (result->module_count) {
        result->modules = calloc(result->module_count, sizeof(*result->modules));
        if (!result->modules) {
            free(result);
            return ESP_ERR_NO_MEM;
        }
    }
    if (!parse_device(cJSON_GetObjectItemCaseSensitive(json, "device"), &result->device)) {
        ESP_LOGE(TAG, "Invalid device in snapshot");
        free(result->modules);
        free(result);
        return ESP_ERR_INVALID_RESPONSE;
    }
    size_t index = 0;
    const cJSON *module;
    cJSON_ArrayForEach(module, modules) {
        if (!parse_module(module, &result->modules[index++])) {
            ESP_LOGE(TAG, "Invalid module in snapshot");
            free(result->modules);
            free(result);
            return ESP_ERR_INVALID_RESPONSE;
        }
    }
    result->json = json;
    *snapshot = result;
    return ESP_OK;
}

void machine_snapshot_delete(machine_snapshot_t *snapshot)
{
    if (!snapshot) return;
    cJSON_Delete(snapshot->json);
    cJSON_Delete(snapshot->flavors_json);
    free(snapshot->modules);
    free(snapshot);
}

esp_err_t machine_snapshot_set_flavors(machine_snapshot_t *snapshot, cJSON *flavors)
{
    if (!snapshot || !flavors || snapshot->flavors_json) {
        ESP_LOGE(TAG, "Invalid flavor catalogue assignment");
        return ESP_ERR_INVALID_ARG;
    }
    const cJSON *items = cJSON_GetObjectItemCaseSensitive(flavors, "items");
    if (!cJSON_IsArray(items)) {
        ESP_LOGE(TAG, "Invalid flavor catalogue");
        return ESP_ERR_INVALID_RESPONSE;
    }
    const cJSON *item;
    cJSON_ArrayForEach(item, items) {
        const char *id;
        const char *name;
        if (!json_read_text(item, "flavorId", &id, true) ||
            !json_read_text(item, "name", &name, true)) {
            return ESP_ERR_INVALID_RESPONSE;
        }
    }
    for (size_t i = 0; i < snapshot->module_count; ++i) {
        const char *name = NULL;
        cJSON_ArrayForEach(item, items) {
            const cJSON *id = cJSON_GetObjectItemCaseSensitive(item, "flavorId");
            if (strcmp(id->valuestring, snapshot->modules[i].flavor_id) == 0) {
                name = cJSON_GetObjectItemCaseSensitive(item, "name")->valuestring;
                break;
            }
        }
        if (!name) {
            ESP_LOGE(TAG, "No name for flavor %s", snapshot->modules[i].flavor_id);
            for (size_t j = 0; j < i; ++j) snapshot->modules[j].flavor_name = NULL;
            return ESP_ERR_INVALID_RESPONSE;
        }
        snapshot->modules[i].flavor_name = name;
    }
    snapshot->flavors_json = flavors;
    return ESP_OK;
}
