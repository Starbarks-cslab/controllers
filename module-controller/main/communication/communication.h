#pragma once

/* Communication of the module controller: Wi-Fi station, BLE peripheral
 * towards the main controller and MQTT client towards the broker. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#if !__has_include("communication/config_comm.h")
#error "Copy main/communication/config_comm.h.example to config_comm.h and fill it in."
#endif
#include "communication/config_comm.h"

typedef enum {
    COMM_SOURCE_BLE,
    COMM_SOURCE_MQTT,
} comm_source_t;

/* A command received from the main controller (BLE) or the broker (MQTT).
 * `data` is the raw payload, NUL-terminated. */
typedef struct {
    comm_source_t source;
    size_t length;
    char data[COMM_COMMAND_MAX_LEN + 1];
} comm_command_t;

/* Runs in the BLE host or MQTT task: keep it short, e.g. post to a queue. */
typedef void (*comm_command_cb_t)(const comm_command_t *command);

/* ---- Wi-Fi (wifi.c) ---- */

/* Starts the station and returns; reconnects by itself after a disconnect. */
esp_err_t comm_wifi_init(void);
/* ESP_OK once an IP address is obtained, ESP_ERR_TIMEOUT otherwise. */
esp_err_t comm_wifi_wait_connected(uint32_t timeout_ms);
bool comm_wifi_is_connected(void);

/* ---- BLE (ble.c) ---- */

esp_err_t comm_ble_init(comm_command_cb_t on_command);
bool comm_ble_is_connected(void);
/* True when the main controller has enabled status indications. */
bool comm_ble_is_subscribed(void);
/* Stores the status for reads and indicates it to a subscribed central.
 * ESP_ERR_INVALID_STATE when nobody is subscribed. */
esp_err_t comm_ble_send_status(const char *json, size_t length);

/* ---- MQTT (mqtt.c); call after comm_wifi_init() ---- */

esp_err_t comm_mqtt_init(comm_command_cb_t on_command);
bool comm_mqtt_is_connected(void);
/* Retained, on COMM_MQTT_STATUS_TOPIC. Dropped while disconnected
 * (ESP_ERR_INVALID_STATE): the next period sends a fresh one. */
esp_err_t comm_mqtt_publish_status(const char *json);
/* On COMM_MQTT_EVENTS_TOPIC. Kept in the outbox while disconnected. */
esp_err_t comm_mqtt_publish_event(const char *json);
