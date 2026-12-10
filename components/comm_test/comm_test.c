/*
 * Communication test scenario.
 *
 * Main role (ESP32-S3), every round:
 *   - mainStatus over MQTT (retained) and to the server's REST endpoint;
 *   - every EVENT_ROUNDS rounds, a simulated dispense: reads the user's
 *     budget, then reports dispenseSucceeded over MQTT and REST;
 *   - every SUMMARY_ROUNDS rounds, the server's health check and the totals.
 *
 * Module role (ESP32-C3), every round:
 *   - moduleStatus over MQTT (retained) and to the server's REST endpoint,
 *     with a simulated weight that drops one capsule at a time and is
 *     refilled when it reaches zero, so the low-stock warning comes and goes.
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "comm_internal.h"
#include "comm_test.h"

#define TASK_STACK       8192
#define TASK_PRIORITY    5
#define EVENT_ROUNDS     6  /* one simulated dispense every this many rounds */
#define SUMMARY_ROUNDS   12
#define WEIGHT_ROUNDS    4  /* the simulated weight drops every this many rounds */

/* Matches the server's demo modules: 10 g per capsule, 0.5 g tolerance. */
#define UNIT_WEIGHT_GRAMS 10.0
#define FULL_WEIGHT_GRAMS 120.5

#define TOPIC_BASE "capsule-dispenser/v1/" CONFIG_COMM_TEST_DISPENSER_ID
#define REST_BASE  "/api/v1/realtime/devices/" CONFIG_COMM_TEST_DISPENSER_ID

static const char *TAG = "comm_test";

static void report_mqtt(const char *what, const char *topic, const char *payload, bool retain)
{
    if (!comm_mqtt_enabled()) {
        return;
    }
    if (comm_mqtt_publish(topic, payload, retain)) {
        ESP_LOGI(TAG, "MQTT %-13s -> %s", what, topic);
    } else {
        ESP_LOGW(TAG, "MQTT %-13s not sent: broker not connected", what);
    }
}

/* Returns the HTTP status; the response body is left in `response`. */
static int report_http(const char *what, const char *method, const char *path,
                       const char *card, const char *body, char *response, size_t size)
{
    if (!comm_http_enabled()) {
        return 0;
    }
    const int status = comm_http_request(method, path, card, body, response, size);
    if (status >= 200 && status < 300) {
        ESP_LOGI(TAG, "HTTP %-13s -> %d %s", what, status, response);
    } else {
        ESP_LOGW(TAG, "HTTP %-13s -> %d %s", what, status, response);
    }
    return status;
}

static void log_totals(void)
{
    const comm_mqtt_counters_t mqtt = comm_mqtt_counters();
    const comm_http_counters_t http = comm_http_counters();
    ESP_LOGI(TAG, "totals: MQTT sent %" PRIu32 ", acknowledged %" PRIu32 ", not sent %" PRIu32
                  " | HTTP ok %" PRIu32 ", failed %" PRIu32,
             mqtt.sent, mqtt.acked, mqtt.failed, http.ok, http.failed);
}

static void send_main_status(void)
{
    char timestamp[32], payload[256], response[128];
    comm_timestamp(timestamp, sizeof(timestamp));
    snprintf(payload, sizeof(payload),
             "{\"dispenserId\":\"%s\",\"timestamp\":\"%s\",\"connection\":\"primary\",\"fault\":\"none\"}",
             CONFIG_COMM_TEST_DISPENSER_ID, timestamp);

    report_mqtt("mainStatus", TOPIC_BASE "/main/status", payload, true);
    report_http("mainStatus", "POST", REST_BASE "/status", CONFIG_COMM_TEST_ADMIN_CARD,
                payload, response, sizeof(response));
}

static void send_dispense_event(void)
{
    char response[128];

    /* The machine reads the budget before it dispenses. */
    const int status = report_http("budget", "GET", "/api/v1/users/me/budget",
                                   CONFIG_COMM_TEST_USER_CARD, NULL, response, sizeof(response));
    if (status == 200) {
        const char *value = strstr(response, "\"remainingCapsules\":");
        if (value != NULL && strtol(value + strlen("\"remainingCapsules\":"), NULL, 10) < 1) {
            ESP_LOGW(TAG, "budget exhausted; no dispense simulated (raise it in the dashboard)");
            return;
        }
    }

    char timestamp[32], event_id[40], payload[384];
    comm_timestamp(timestamp, sizeof(timestamp));
    comm_event_id(event_id, sizeof(event_id));
    snprintf(payload, sizeof(payload),
             "{\"eventId\":\"%s\",\"dispenserId\":\"%s\",\"moduleId\":\"%s\",\"timestamp\":\"%s\","
             "\"kind\":\"dispenseSucceeded\",\"cardIdentifier\":\"%s\",\"flavorId\":\"%s\",\"quantity\":1}",
             event_id, CONFIG_COMM_TEST_DISPENSER_ID, CONFIG_COMM_TEST_MODULE_ID, timestamp,
             CONFIG_COMM_TEST_USER_CARD, CONFIG_COMM_TEST_FLAVOR_ID);

    /* Same event ID on both paths, so a server reading both counts it once. */
    report_mqtt("event", TOPIC_BASE "/events", payload, false);
    report_http("event", "POST", REST_BASE "/events", CONFIG_COMM_TEST_ADMIN_CARD,
                payload, response, sizeof(response));
}

static void send_module_status(double weight_grams)
{
    char timestamp[32], payload[320], response[128];
    comm_timestamp(timestamp, sizeof(timestamp));
    snprintf(payload, sizeof(payload),
             "{\"dispenserId\":\"%s\",\"moduleId\":\"%s\",\"timestamp\":\"%s\",\"flavorId\":\"%s\","
             "\"weightGrams\":%.1f,\"state\":\"idle\"}",
             CONFIG_COMM_TEST_DISPENSER_ID, CONFIG_COMM_TEST_MODULE_ID, timestamp,
             CONFIG_COMM_TEST_FLAVOR_ID, weight_grams);

    report_mqtt("moduleStatus", TOPIC_BASE "/modules/" CONFIG_COMM_TEST_MODULE_ID "/status", payload, true);
    report_http("moduleStatus", "POST", REST_BASE "/modules/" CONFIG_COMM_TEST_MODULE_ID "/status",
                CONFIG_COMM_TEST_ADMIN_CARD, payload, response, sizeof(response));
}

static void comm_test_task(void *arg)
{
    const comm_test_role_t role = (comm_test_role_t)(intptr_t)arg;
    const bool is_main = role == COMM_TEST_ROLE_MAIN;

    ESP_LOGI(TAG, "communication test, %s role, dispenser %s",
             is_main ? "main" : "module", CONFIG_COMM_TEST_DISPENSER_ID);
    if (!comm_mqtt_enabled()) ESP_LOGW(TAG, "no broker URI set: MQTT is skipped");
    if (!comm_http_enabled()) ESP_LOGW(TAG, "no server URL set: REST is skipped");

    comm_net_start();
    if (comm_mqtt_enabled()) {
        if (is_main) {
            comm_mqtt_start("main-controller", CONFIG_COMM_TEST_MQTT_MAIN_PASSWORD);
        } else {
            comm_mqtt_start("module-controller", CONFIG_COMM_TEST_MQTT_MODULE_PASSWORD);
        }
    }

    double weight_grams = FULL_WEIGHT_GRAMS;
    TickType_t last_wake = xTaskGetTickCount();
    for (uint32_t round = 1;; round++) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(CONFIG_COMM_TEST_PERIOD_SECONDS * 1000));

        if (is_main) {
            send_main_status();
            if (round % EVENT_ROUNDS == 0) {
                send_dispense_event();
            }
        } else {
            if (round % WEIGHT_ROUNDS == 0) {
                weight_grams = weight_grams >= UNIT_WEIGHT_GRAMS ? weight_grams - UNIT_WEIGHT_GRAMS
                                                                 : FULL_WEIGHT_GRAMS;
            }
            send_module_status(weight_grams);
        }

        if (round % SUMMARY_ROUNDS == 0) {
            if (is_main) {
                char response[128];
                report_http("health", "GET", "/health", NULL, NULL, response, sizeof(response));
            }
            log_totals();
        }
    }
}

void comm_test_start(comm_test_role_t role)
{
    const BaseType_t created = xTaskCreate(comm_test_task, "comm_test", TASK_STACK,
                                           (void *)(intptr_t)role, TASK_PRIORITY, NULL);
    configASSERT(created == pdPASS);
}
