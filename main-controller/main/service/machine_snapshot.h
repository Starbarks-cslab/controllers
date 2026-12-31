#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cJSON.h"
#include "esp_err.h"

typedef struct {
    const char* device_id;
    const char* name;
    const char* connection;
    const char* service_state;
    const char* fault;
    const char* last_status;
} machine_device_t;

typedef struct {
    const char* module_id;
    const char* flavor_id;
    const char* flavor_name;
    
    int64_t low_stock_threshold;

    double unit_weight;
    double sensor_tolerance;
    int64_t verification_interval_seconds;
    int64_t retry_limit;

    bool has_weight;
    double weight_grams;
    /* weight_grams is the module's latest BLE reading, not the server's record. */
    bool live_weight;

    const char* weight_observed_at;
    const char* stock_state;
    const char* state;
    const char* fault;
    const char* last_status;
    bool ble_confirmed;

} machine_module_t;

typedef struct {
    machine_device_t device;
    machine_module_t *modules;
    size_t module_count;
    cJSON *json;
    cJSON *flavors_json;
} machine_snapshot_t;

typedef enum {
    MACHINE_STOCK_AVAILABLE,
    MACHINE_STOCK_EMPTY,
    MACHINE_STOCK_UNCERTAIN,
} machine_stock_t;

machine_stock_t machine_module_stock(const machine_module_t *module);
const char *machine_module_unavailable_reason(const machine_module_t *module);
esp_err_t machine_snapshot_parse(cJSON *json, machine_snapshot_t **snapshot);
esp_err_t machine_snapshot_set_flavors(machine_snapshot_t *snapshot, cJSON *flavors);
void machine_snapshot_delete(machine_snapshot_t *snapshot);
