#include "api/json_parse.h"

#include <math.h>

#include "esp_log.h"

static const char *TAG = "json_parse";

bool json_read_text(const cJSON *object, const char *name, const char **value, bool required)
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

bool json_read_nonnegative_number(const cJSON *object, const char *name, double *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsNumber(item) || !isfinite(item->valuedouble) || item->valuedouble < 0) {
        ESP_LOGE(TAG, "Invalid field: %s", name);
        return false;
    }
    *value = item->valuedouble;
    return true;
}

bool json_read_nonnegative_integer(const cJSON *object, const char *name, int64_t *value)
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
