/* MQTT client for the communication test. */

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "mqtt_client.h"

#include "comm_internal.h"

static const char *TAG = "comm_mqtt";

static esp_mqtt_client_handle_t client;
static atomic_bool connected;
static atomic_uint_fast32_t sent, acked, failed;

static void on_mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    const esp_mqtt_event_handle_t event = data;

    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        atomic_store(&connected, true);
        ESP_LOGI(TAG, "connected to %s", CONFIG_COMM_TEST_MQTT_URI);
        break;
    case MQTT_EVENT_DISCONNECTED:
        atomic_store(&connected, false);
        ESP_LOGW(TAG, "disconnected; the client retries by itself");
        break;
    case MQTT_EVENT_PUBLISHED:
        atomic_fetch_add(&acked, 1);
        break;
    case MQTT_EVENT_ERROR:
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
            ESP_LOGE(TAG, "broker refused the connection (code %d); check the username and password",
                     event->error_handle->connect_return_code);
        } else {
            ESP_LOGE(TAG, "transport error (TLS 0x%x, socket errno %d)",
                     (unsigned)event->error_handle->esp_tls_last_esp_err,
                     event->error_handle->esp_transport_sock_errno);
        }
        break;
    default:
        break;
    }
}

bool comm_mqtt_enabled(void)
{
    return CONFIG_COMM_TEST_MQTT_URI[0] != '\0';
}

void comm_mqtt_start(const char *username, const char *password)
{
    static char client_id[40];
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(client_id, sizeof(client_id), "comm-test-%s-%02x%02x%02x",
             username, mac[3], mac[4], mac[5]);

    esp_mqtt_client_config_t config = {
        .broker.address.uri = CONFIG_COMM_TEST_MQTT_URI,
        .credentials.username = username,
        .credentials.client_id = client_id,
        .credentials.authentication.password = password,
    };
    if (strncmp(CONFIG_COMM_TEST_MQTT_URI, "mqtts://", 8) == 0) {
        config.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    }

    client = esp_mqtt_client_init(&config);
    ESP_ERROR_CHECK(client == NULL ? ESP_FAIL : ESP_OK);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_mqtt_event, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(client));
    ESP_LOGI(TAG, "connecting to %s as %s (client ID %s)", CONFIG_COMM_TEST_MQTT_URI, username, client_id);
}

bool comm_mqtt_publish(const char *topic, const char *payload, bool retain)
{
    if (client == NULL || !atomic_load(&connected) ||
        esp_mqtt_client_publish(client, topic, payload, 0, 1, retain) < 0) {
        atomic_fetch_add(&failed, 1);
        return false;
    }
    atomic_fetch_add(&sent, 1);
    return true;
}

comm_mqtt_counters_t comm_mqtt_counters(void)
{
    return (comm_mqtt_counters_t){
        .sent = (uint32_t)atomic_load(&sent),
        .acked = (uint32_t)atomic_load(&acked),
        .failed = (uint32_t)atomic_load(&failed),
    };
}
