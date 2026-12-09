#include "service.h"

#include <string.h>

#include "esp_log.h"

static const char *TAG = "service";

esp_err_t get_machine_snapshot(machine_snapshot_t **snapshot, int *http_status,
                               const api_client_config_t *config)
{
    if (!snapshot) return ESP_ERR_INVALID_ARG;
    *snapshot = NULL;

    cJSON *json = NULL;
    esp_err_t err = api_get_device_snapshot(config, &json, http_status);
    if (err != ESP_OK) return err;

    machine_snapshot_t *result = NULL;
    err = machine_snapshot_parse(json, &result);
    if (err != ESP_OK) {
        cJSON_Delete(json);
        return err;
    }
    if (strcmp(result->device.device_id, config->device_id) != 0) {
        ESP_LOGE(TAG, "Machine configuration has the wrong device ID");
        machine_snapshot_delete(result);
        return ESP_ERR_INVALID_RESPONSE;
    }
    *snapshot = result;
    return ESP_OK;
}