#include "ble/module_status.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"

static bool copy_string(const cJSON *json, const char *name, char *buffer, size_t size)
{
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(json, name);
    if (!cJSON_IsString(value) || value->valuestring == NULL) {
        return false;
    }
    size_t length = strlen(value->valuestring);
    if (length == 0 || length >= size) {
        return false;
    }
    memcpy(buffer, value->valuestring, length + 1);
    return true;
}

static bool valid_id(const char *id)
{
    const char *allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
    return strspn(id, allowed) == strlen(id);
}

static bool valid_timestamp(const char *timestamp)
{
    if (strlen(timestamp) != 20) {
        return false;
    }
    for (size_t i = 0; i < 20; ++i) {
        if (i == 4 || i == 7) {
            if (timestamp[i] != '-') return false;
        } else if (i == 10) {
            if (timestamp[i] != 'T') return false;
        } else if (i == 13 || i == 16) {
            if (timestamp[i] != ':') return false;
        } else if (i == 19) {
            if (timestamp[i] != 'Z') return false;
        } else if (timestamp[i] < '0' || timestamp[i] > '9') {
            return false;
        }
    }
    int year, month, day, hour, minute, second;
    if (sscanf(timestamp, "%4d-%2d-%2dT%2d:%2d:%2dZ",
               &year, &month, &day, &hour, &minute, &second) != 6 ||
        year == 0 || month < 1 || month > 12 || hour > 23 ||
        minute > 59 || second > 59) {
        return false;
    }
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maximum = days[month - 1];
    if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
        ++maximum;
    }
    return day >= 1 && day <= maximum;
}

static const char *mqtt_state(const char *state)
{
    if (strcmp(state, "idle") == 0 || strcmp(state, "dispensing") == 0 ||
        strcmp(state, "fault") == 0) {
        return state;
    }
    if (strcmp(state, "dispenseSucceeded") == 0 || strcmp(state, "refillConfirmed") == 0) {
        return "idle";
    }
    if (strcmp(state, "dispenseFailed") == 0) {
        return "fault";
    }
    return NULL;
}

esp_err_t module_status_parse(const char *json, size_t length, module_status_t *status)
{
    if (json == NULL || status == NULL || length == 0 ||
        length >= MODULE_STATUS_JSON_SIZE || memchr(json, '\0', length) != NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(json, length, &end, false);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return ESP_ERR_INVALID_RESPONSE;
    }
    while (end < json + length && (*end == ' ' || *end == '\n' ||
                                  *end == '\r' || *end == '\t')) {
        ++end;
    }
    module_status_t candidate = {0};
    const cJSON *weight = cJSON_GetObjectItemCaseSensitive(root, "weightGrams");
    const cJSON *ir = cJSON_GetObjectItemCaseSensitive(root, "irDetected");
    const cJSON *timestamp = cJSON_GetObjectItemCaseSensitive(root, "timestamp");
    const cJSON *request = cJSON_GetObjectItemCaseSensitive(root, "requestId");
    bool valid = end == json + length &&
        copy_string(root, "dispenserId", candidate.dispenser_id, sizeof(candidate.dispenser_id)) &&
        copy_string(root, "moduleId", candidate.module_id, sizeof(candidate.module_id)) &&
        (cJSON_IsNull(timestamp) ||
         (copy_string(root, "timestamp", candidate.timestamp, sizeof(candidate.timestamp)) &&
          valid_timestamp(candidate.timestamp))) &&
        copy_string(root, "state", candidate.state, sizeof(candidate.state)) &&
        copy_string(root, "fault", candidate.fault, sizeof(candidate.fault)) &&
        valid_id(candidate.dispenser_id) && valid_id(candidate.module_id) &&
        mqtt_state(candidate.state) != NULL &&
        cJSON_IsNumber(weight) && isfinite(weight->valuedouble) && weight->valuedouble >= 0 &&
        cJSON_IsBool(ir);
    if (valid && request != NULL) {
        valid = cJSON_IsNumber(request) && request->valuedouble >= 1 &&
            request->valuedouble <= UINT32_MAX && floor(request->valuedouble) == request->valuedouble;
        if (valid) candidate.request_id = (uint32_t)request->valuedouble;
    }
    if (valid && strcmp(candidate.state, "dispenseSucceeded") == 0) {
        valid = candidate.request_id != 0 && cJSON_IsTrue(ir) && strcmp(candidate.fault, "none") == 0;
    }
    if (valid && strcmp(candidate.state, "dispenseFailed") == 0) {
        valid = candidate.request_id != 0;
    }
    if (valid) {
        candidate.weight_grams = weight->valuedouble;
        candidate.ir_detected = cJSON_IsTrue(ir);
        *status = candidate;
    }
    cJSON_Delete(root);
    return valid ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

esp_err_t module_status_to_server_json(const module_status_t *status, const char *flavor_id,
                                     const char *via, char **json)
{
    if (json == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *json = NULL;
    if (status == NULL || flavor_id == NULL || *flavor_id == '\0') {
        return ESP_ERR_INVALID_ARG;
    }
    const char *state = mqtt_state(status->state);
    if (state == NULL || !valid_timestamp(status->timestamp) ||
        !isfinite(status->weight_grams) || status->weight_grams < 0) {
        return ESP_ERR_INVALID_ARG;
    }
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    bool valid =
        cJSON_AddStringToObject(root, "dispenserId", status->dispenser_id) &&
        cJSON_AddStringToObject(root, "moduleId", status->module_id) &&
        cJSON_AddStringToObject(root, "timestamp", status->timestamp) &&
        cJSON_AddStringToObject(root, "flavorId", flavor_id) &&
        cJSON_AddNumberToObject(root, "weightGrams", status->weight_grams) &&
        cJSON_AddStringToObject(root, "state", state);
    if (valid && strcmp(state, "fault") == 0) {
        const char *fault = status->fault;
        if (strcmp(status->state, "dispenseFailed") == 0 && strcmp(fault, "none") == 0) {
            fault = "dispenseFailed";
        }
        valid = cJSON_AddStringToObject(root, "fault", fault) != NULL;
    }
    if (valid && via != NULL) {
        valid = cJSON_AddStringToObject(root, "via", via) != NULL;
    }
    if (valid) {
        *json = cJSON_PrintUnformatted(root);
    }
    cJSON_Delete(root);
    return *json != NULL ? ESP_OK : ESP_ERR_NO_MEM;
}
