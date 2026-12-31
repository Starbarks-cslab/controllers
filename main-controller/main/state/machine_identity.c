#include "machine_identity.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "esp_timer.h"

#include "ble/module_status.h"
#include "service/service.h"

#define MODULE_STATUS_TIMEOUT_US (5 * 1000 * 1000)

typedef struct observed_module {
    char module_id[MODULE_ID_MAX_LENGTH + 1];
    int64_t last_seen;
    double weight_grams;
    struct observed_module *next;
} observed_module_t;

static const char *TAG = "machine_identity";
static SemaphoreHandle_t identity_lock;
static machine_snapshot_t *current;
static observed_module_t *observed_modules;

/* The module's own reading is newer than the weight the server returned. */
static void apply_observation(machine_module_t *module, const observed_module_t *observed)
{
    module->ble_confirmed = true;
    module->has_weight = true;
    module->live_weight = true;
    module->weight_grams = observed->weight_grams;
}

esp_err_t machine_identity_init(void)
{
    if (identity_lock != NULL) 
        return ESP_ERR_INVALID_STATE;
    
    identity_lock = xSemaphoreCreateMutex();
    if (identity_lock == NULL) 
        return ESP_ERR_NO_MEM;
    return ESP_OK;
}

const machine_snapshot_t* machine_identity_acquire(void)
{
    configASSERT(identity_lock != NULL);
    BaseType_t taken = xSemaphoreTake(identity_lock, portMAX_DELAY);
    configASSERT(taken == pdTRUE);
    int64_t now = esp_timer_get_time();
    observed_module_t **link = &observed_modules;
    while (*link) {
        observed_module_t *observed = *link;
        if (now - observed->last_seen >= MODULE_STATUS_TIMEOUT_US) {
            *link = observed->next;
            free(observed);
        } else {
            link = &observed->next;
        }
    }
    if (current) {
        for (size_t i = 0; i < current->module_count; ++i) {
            current->modules[i].ble_confirmed = false;
            for (const observed_module_t *observed = observed_modules; observed; observed = observed->next) {
                if (strcmp(current->modules[i].module_id, observed->module_id) == 0) {
                    apply_observation(&current->modules[i], observed);
                    break;
                }
            }
        }
    }
    return current;
}

void machine_identity_release(void)
{
    BaseType_t given = xSemaphoreGive(identity_lock);
    configASSERT(given == pdTRUE);
}

esp_err_t machine_identity_observe_module(const char *module_id, double weight_grams)
{
    if (!module_id || !isfinite(weight_grams) || weight_grams < 0) return ESP_ERR_INVALID_ARG;
    size_t length = strnlen(module_id, MODULE_ID_MAX_LENGTH + 1);
    if (length == 0 || length > MODULE_ID_MAX_LENGTH) return ESP_ERR_INVALID_ARG;

    machine_identity_acquire();
    observed_module_t *observed = observed_modules;
    while (observed && strcmp(observed->module_id, module_id) != 0) observed = observed->next;
    if (!observed) {
        observed = malloc(sizeof(*observed));
        if (!observed) {
            machine_identity_release();
            return ESP_ERR_NO_MEM;
        }
        memcpy(observed->module_id, module_id, length + 1);
        observed->next = observed_modules;
        observed_modules = observed;
    }
    observed->last_seen = esp_timer_get_time();
    observed->weight_grams = weight_grams;
    if (current) {
        for (size_t i = 0; i < current->module_count; ++i) {
            if (strcmp(current->modules[i].module_id, module_id) == 0) {
                apply_observation(&current->modules[i], observed);
            }
        }
    }
    machine_identity_release();
    return ESP_OK;
}

esp_err_t machine_identity_refresh(int *status)
{
    machine_snapshot_t *snapshot = NULL;
    esp_err_t err = get_machine_snapshot(&snapshot, status);

    if (err != ESP_OK) 
        return err;

    machine_identity_acquire();
    machine_snapshot_t *old = current;
    for (size_t i = 0; i < snapshot->module_count; ++i) {
        for (const observed_module_t *observed = observed_modules; observed; observed = observed->next) {
            if (strcmp(snapshot->modules[i].module_id, observed->module_id) == 0) {
                apply_observation(&snapshot->modules[i], observed);
                break;
            }
        }
    }
    current = snapshot;
    ESP_LOGI(TAG, "Updated configuration for %s with %u expected modules", snapshot->device.device_id, (unsigned)snapshot->module_count);
    machine_identity_release();
    machine_snapshot_delete(old);

    return ESP_OK;
}
