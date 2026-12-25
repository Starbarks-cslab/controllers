#include "mqtt_peripherals.h"

#include <stdio.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "module_mqtt.h"

static const char *TAG = "mqtt_peripherals";

/* Last report the broker holds: -1 none, 0 load cell missing, 1 load cell present. */
static int reported = -1;
static int64_t reported_at_us;

/* The report is repeated because the server's bridge forwards it only when it
 * is sent, so a dashboard opened later would otherwise never receive it. */
#define REPORT_PERIOD_US (30 * 1000000LL)

void mqtt_peripherals_report(bool load_cell_connected)
{
    if (!module_mqtt_is_connected()) {
        reported = -1; /* report again after the next connection */
        return;
    }
    int64_t now = esp_timer_get_time();
    bool changed = reported != (int)load_cell_connected;
    if (!changed && now - reported_at_us < REPORT_PERIOD_US) return;

    char topic[96];
    snprintf(topic, sizeof(topic), "capsule-dispenser/v1/controllers/%s/peripherals",
             module_mqtt_client_id());
    /* The servo and the IR sensor give no signal that tells a missing part
     * from a working one, so they are reported as unknown. */
    char json[96];
    snprintf(json, sizeof(json), "{\"loadCell\":\"%s\",\"servo\":\"unknown\",\"irSensor\":\"unknown\"}",
             load_cell_connected ? "connected" : "notConnected");

    int message_id = module_mqtt_enqueue(topic, json);
    if (message_id < 0) {
        ESP_LOGW(TAG, "Cannot queue peripheral report (result %d)", message_id);
        return;
    }
    reported = load_cell_connected;
    reported_at_us = now;
    if (changed) ESP_LOGI(TAG, "Reported peripherals: %s", json);
}
