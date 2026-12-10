#include "machine_identity.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "esp_log.h"

#include "service/service.h"

static const char *TAG = "machine_identity";
static SemaphoreHandle_t identity_lock;
static machine_snapshot_t *current;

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
    return current;
}

void machine_identity_release(void)
{
    BaseType_t given = xSemaphoreGive(identity_lock);
    configASSERT(given == pdTRUE);
}

esp_err_t machine_identity_refresh(int *status)
{
    machine_snapshot_t *snapshot = NULL;
    esp_err_t err = get_machine_snapshot(&snapshot, status);

    if (err != ESP_OK) 
        return err;

    machine_identity_acquire();
    machine_snapshot_t *old = current;
    current = snapshot;
    ESP_LOGI(TAG, "Updated configuration for %s with %u expected modules", snapshot->device.device_id, (unsigned)snapshot->module_count);
    machine_identity_release();
    machine_snapshot_delete(old);

    return ESP_OK;
}
