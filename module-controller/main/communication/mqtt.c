/* MQTT client of the module controller. Publishes the module status and
 * events and receives commands, with the settings of config_comm.h. */

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "mqtt_client.h"

#include "communication/communication.h"

static const char *TAG = "comm_mqtt";
static esp_mqtt_client_handle_t client;
static atomic_bool connected;
static comm_command_cb_t command_callback;
static char client_id[48];

static void on_data(const esp_mqtt_event_handle_t event)
{
    if (event->topic_len != (int)strlen(COMM_MQTT_COMMAND_TOPIC) ||
        strncmp(event->topic, COMM_MQTT_COMMAND_TOPIC, event->topic_len) != 0) {
        return; /* continuation of a fragmented message, or another topic */
    }
    if (event->total_data_len == 0 || event->total_data_len > COMM_COMMAND_MAX_LEN) {
        ESP_LOGW(TAG, "Rejected %d-byte command", event->total_data_len);
        return;
    }
    comm_command_t command = {.source = COMM_SOURCE_MQTT, .length = event->data_len};
    memcpy(command.data, event->data, command.length);
    command.data[command.length] = '\0';
    ESP_LOGI(TAG, "Command received: %s", command.data);
    if (command_callback != NULL) {
        command_callback(&command);
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    const esp_mqtt_event_handle_t event = data;

    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        atomic_store(&connected, true);
        ESP_LOGI(TAG, "Connected to %s", COMM_MQTT_URI);
        if (esp_mqtt_client_subscribe(client, COMM_MQTT_COMMAND_TOPIC, COMM_MQTT_QOS) < 0) {
            ESP_LOGE(TAG, "Cannot subscribe to %s", COMM_MQTT_COMMAND_TOPIC);
        }
        break;
    case MQTT_EVENT_DISCONNECTED:
        atomic_store(&connected, false);
        ESP_LOGW(TAG, "Disconnected; the client reconnects by itself");
        break;
    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "Subscribed to %s", COMM_MQTT_COMMAND_TOPIC);
        break;
    case MQTT_EVENT_DATA:
        on_data(event);
        break;
    case MQTT_EVENT_ERROR:
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
            ESP_LOGE(TAG, "Broker refused the connection (code %d); check the username and password",
                     event->error_handle->connect_return_code);
        } else {
            ESP_LOGE(TAG, "Transport error (TLS 0x%x, socket errno %d)",
                     (unsigned)event->error_handle->esp_tls_last_esp_err,
                     event->error_handle->esp_transport_sock_errno);
        }
        break;
    default:
        break;
    }
}

esp_err_t comm_mqtt_init(comm_command_cb_t on_command)
{
    if (client != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    command_callback = on_command;

    uint8_t mac[6];
    esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) {
        return err;
    }
    snprintf(client_id, sizeof(client_id), COMM_MQTT_CLIENT_ID_PREFIX "%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    esp_mqtt_client_config_t config = {
        .broker.address.uri = COMM_MQTT_URI,
        .credentials = {
            .client_id = client_id,
            .username = COMM_MQTT_USERNAME,
            .authentication.password = COMM_MQTT_PASSWORD,
        },
        .session.keepalive = COMM_MQTT_KEEPALIVE_S,
        .outbox.limit = COMM_MQTT_OUTBOX_LIMIT,
    };
    if (strncmp(COMM_MQTT_URI, "mqtts://", 8) == 0) {
        config.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    }

    client = esp_mqtt_client_init(&config);
    if (client == NULL) {
        ESP_LOGE(TAG, "Cannot create MQTT client");
        return ESP_ERR_NO_MEM;
    }
    err = esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_event, NULL);
    if (err == ESP_OK) {
        err = esp_mqtt_client_start(client);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot start MQTT client: %s", esp_err_to_name(err));
        esp_mqtt_client_destroy(client);
        client = NULL;
        return err;
    }
    ESP_LOGI(TAG, "Connecting to %s as %s (client ID %s)", COMM_MQTT_URI, COMM_MQTT_USERNAME, client_id);
    return ESP_OK;
}

bool comm_mqtt_is_connected(void)
{
    return atomic_load(&connected);
}

/* Enqueues without blocking the caller; the MQTT task sends it. */
static esp_err_t publish(const char *topic, const char *json, bool retain)
{
    if (client == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (json == NULL || *json == '\0') {
        return ESP_ERR_INVALID_ARG;
    }
    int message_id = esp_mqtt_client_enqueue(client, topic, json, 0, COMM_MQTT_QOS, retain, true);
    if (message_id < 0) {
        ESP_LOGW(TAG, "Cannot queue message to %s (result %d)", topic, message_id);
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t comm_mqtt_publish_status(const char *json)
{
    if (!atomic_load(&connected)) {
        return ESP_ERR_INVALID_STATE;
    }
    return publish(COMM_MQTT_STATUS_TOPIC, json, true);
}

esp_err_t comm_mqtt_publish_event(const char *json)
{
    return publish(COMM_MQTT_EVENTS_TOPIC, json, false);
}
