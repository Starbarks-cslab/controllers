/*
 * Server reachability test for the ESP32-S3.
 *
 * Joins a Wi-Fi network and checks, step by step, whether the board can reach
 * the MQTT broker and the server's REST API from there. Each target is tried
 * on its public path and on the address it has on the server's own network:
 *
 *   name lookup -> TCP connection -> MQTT login / REST request
 *
 * The result table is printed on the serial monitor and the whole test is
 * repeated every CONFIG_TEST_REPEAT_SECONDS.
 */

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "lwip/inet.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "mqtt_client.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#define WIFI_TIMEOUT_MS    30000
#define TCP_TIMEOUT_S      6
#define MQTT_TIMEOUT_MS    20000
#define HTTP_TIMEOUT_MS    10000

#define WIFI_GOT_IP        BIT0
#define MQTT_CONNECTED     BIT1
#define MQTT_REFUSED       BIT2
#define MQTT_FAILED        BIT3
#define MQTT_PUBLISHED     BIT4

#define TEST_TOPIC "capsule-dispenser/v1/test-dispenser/main/status"

static const char *TAG = "test_server";

static EventGroupHandle_t events;
static esp_netif_t *station;
static int wifi_disconnect_reason;
static int mqtt_refusal_code;

typedef struct {
    const char *name;
    bool reached;
    char detail[160];
} result_t;

/* ---- Wi-Fi ---------------------------------------------------------------- */

static void on_network_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_disconnect_reason = ((wifi_event_sta_disconnected_t *)data)->reason;
        xEventGroupClearBits(events, WIFI_GOT_IP);
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(events, WIFI_GOT_IP);
    }
}

static void wifi_start(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    station = esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_network_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_network_event, NULL));

    wifi_config_t wifi = {0};
    strlcpy((char *)wifi.sta.ssid, CONFIG_TEST_WIFI_SSID, sizeof(wifi.sta.ssid));
    strlcpy((char *)wifi.sta.password, CONFIG_TEST_WIFI_PASSWORD, sizeof(wifi.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi));
    ESP_ERROR_CHECK(esp_wifi_start());
}

static void check_wifi(result_t *result)
{
    const EventBits_t bits = xEventGroupWaitBits(events, WIFI_GOT_IP, pdFALSE, pdTRUE,
                                                 pdMS_TO_TICKS(WIFI_TIMEOUT_MS));
    if ((bits & WIFI_GOT_IP) == 0) {
        snprintf(result->detail, sizeof(result->detail),
                 "not connected (last disconnect reason %d)", wifi_disconnect_reason);
        return;
    }
    esp_netif_ip_info_t ip = {0};
    esp_netif_dns_info_t dns = {0};
    esp_netif_get_ip_info(station, &ip);
    esp_netif_get_dns_info(station, ESP_NETIF_DNS_MAIN, &dns);
    result->reached = true;
    snprintf(result->detail, sizeof(result->detail), "address " IPSTR ", gateway " IPSTR ", DNS " IPSTR,
             IP2STR(&ip.ip), IP2STR(&ip.gw), IP2STR(&dns.ip.u_addr.ip4));
}

/* ---- Name lookup and TCP -------------------------------------------------- */

/* Splits scheme://host[:port][/path]; the port defaults to the scheme's. */
static bool split_uri(const char *uri, char *host, size_t host_size, int *port)
{
    const char *start = strstr(uri, "://");
    if (start == NULL) {
        return false;
    }
    const size_t scheme = (size_t)(start - uri);
    *port = strncmp(uri, "mqtts", scheme) == 0 ? 8883
          : strncmp(uri, "mqtt", scheme) == 0 ? 1883
          : strncmp(uri, "https", scheme) == 0 ? 443 : 80;
    start += 3;
    const size_t length = strcspn(start, ":/");
    if (length == 0 || length >= host_size) {
        return false;
    }
    memcpy(host, start, length);
    host[length] = '\0';
    if (start[length] == ':') {
        *port = atoi(start + length + 1);
    }
    return true;
}

/* Looks the host up and opens a TCP connection. On failure, says which step
 * failed in result->detail and returns false. */
static bool check_tcp(const char *uri, result_t *result)
{
    char host[96];
    int port;
    if (!split_uri(uri, host, sizeof(host), &port)) {
        snprintf(result->detail, sizeof(result->detail), "invalid address %s", uri);
        return false;
    }

    char service[8];
    snprintf(service, sizeof(service), "%d", port);
    const struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *found = NULL;
    const int lookup = getaddrinfo(host, service, &hints, &found);
    if (lookup != 0 || found == NULL) {
        snprintf(result->detail, sizeof(result->detail),
                 "name lookup failed: %s does not resolve on this network", host);
        return false;
    }
    char address[16];
    inet_ntoa_r(((struct sockaddr_in *)found->ai_addr)->sin_addr, address, sizeof(address));

    const int sock = socket(found->ai_family, found->ai_socktype, 0);
    bool connected = false;
    int error = 0;
    if (sock >= 0) {
        fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
        if (connect(sock, found->ai_addr, found->ai_addrlen) == 0) {
            connected = true;
        } else if (errno == EINPROGRESS) {
            fd_set writable;
            FD_ZERO(&writable);
            FD_SET(sock, &writable);
            struct timeval timeout = {.tv_sec = TCP_TIMEOUT_S};
            if (select(sock + 1, NULL, &writable, NULL, &timeout) > 0) {
                socklen_t size = sizeof(error);
                getsockopt(sock, SOL_SOCKET, SO_ERROR, &error, &size);
                connected = error == 0;
            } else {
                error = ETIMEDOUT;
            }
        } else {
            error = errno;
        }
        close(sock);
    }
    freeaddrinfo(found);

    if (!connected) {
        snprintf(result->detail, sizeof(result->detail), "%s%s%s: TCP port %d %s",
                 host, strcmp(host, address) == 0 ? "" : " is ", strcmp(host, address) == 0 ? "" : address, port,
                 error == ETIMEDOUT ? "did not answer (timeout)" :
                 error == ECONNREFUSED ? "refused the connection" : "is unreachable");
        return false;
    }
    snprintf(result->detail, sizeof(result->detail), "%s:%d", address, port);
    return true;
}

/* ---- MQTT ----------------------------------------------------------------- */

static void on_mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    const esp_mqtt_event_handle_t event = data;

    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        xEventGroupSetBits(events, MQTT_CONNECTED);
        break;
    case MQTT_EVENT_PUBLISHED:
        xEventGroupSetBits(events, MQTT_PUBLISHED);
        break;
    case MQTT_EVENT_ERROR:
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
            mqtt_refusal_code = event->error_handle->connect_return_code;
            xEventGroupSetBits(events, MQTT_REFUSED);
        } else {
            xEventGroupSetBits(events, MQTT_FAILED);
        }
        break;
    default:
        break;
    }
}

static void check_mqtt(const char *uri, result_t *result)
{
    if (!check_tcp(uri, result)) {
        return;
    }
    char where[40];
    strlcpy(where, result->detail, sizeof(where));

    esp_mqtt_client_config_t config = {
        .broker.address.uri = uri,
        .credentials.username = CONFIG_TEST_MQTT_USERNAME,
        .credentials.client_id = "test-server-sketch",
        .credentials.authentication.password = CONFIG_TEST_MQTT_PASSWORD,
        .network.disable_auto_reconnect = true,
    };
    if (strncmp(uri, "mqtts://", 8) == 0) {
        config.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    }

    xEventGroupClearBits(events, MQTT_CONNECTED | MQTT_REFUSED | MQTT_FAILED | MQTT_PUBLISHED);
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&config);
    if (client == NULL) {
        snprintf(result->detail, sizeof(result->detail), "could not create the MQTT client");
        return;
    }
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_mqtt_event, NULL);
    esp_mqtt_client_start(client);

    const EventBits_t bits = xEventGroupWaitBits(events, MQTT_CONNECTED | MQTT_REFUSED | MQTT_FAILED,
                                                 pdFALSE, pdFALSE, pdMS_TO_TICKS(MQTT_TIMEOUT_MS));
    if (bits & MQTT_CONNECTED) {
        result->reached = true;
        const int message = esp_mqtt_client_publish(client, TEST_TOPIC, "{\"test\":\"test-server-sketch\"}", 0, 1, 0);
        const bool published = message >= 0 &&
            (xEventGroupWaitBits(events, MQTT_PUBLISHED, pdFALSE, pdTRUE, pdMS_TO_TICKS(5000)) & MQTT_PUBLISHED);
        snprintf(result->detail, sizeof(result->detail), "%s, logged in as %s, test publish %s",
                 where, CONFIG_TEST_MQTT_USERNAME, published ? "acknowledged" : "not acknowledged");
    } else if (bits & MQTT_REFUSED) {
        /* The broker answered the MQTT handshake, so it was reached. */
        result->reached = true;
        snprintf(result->detail, sizeof(result->detail),
                 "%s, broker answered and refused the login (code %d%s)", where, mqtt_refusal_code,
                 CONFIG_TEST_MQTT_PASSWORD[0] == '\0' ? ", no password set in the test" : "");
    } else {
        snprintf(result->detail, sizeof(result->detail), "%s accepts TCP, but the %s handshake failed",
                 where, strncmp(uri, "mqtts://", 8) == 0 ? "TLS/MQTT" : "MQTT");
    }
    esp_mqtt_client_stop(client);
    esp_mqtt_client_destroy(client);
}

/* ---- REST ----------------------------------------------------------------- */

typedef struct {
    char data[96];
    size_t length;
} body_t;

static esp_err_t on_http_event(esp_http_client_event_t *event)
{
    body_t *body = event->user_data;
    if (event->event_id == HTTP_EVENT_ON_DATA) {
        const size_t room = sizeof(body->data) - 1 - body->length;
        const size_t count = (size_t)event->data_len < room ? (size_t)event->data_len : room;
        memcpy(body->data + body->length, event->data, count);
        body->length += count;
        body->data[body->length] = '\0';
    }
    return ESP_OK;
}

/* Returns the HTTP status, or -1 when there was no answer. */
static int http_get(const char *base, const char *path, const char *card, body_t *body)
{
    char url[192];
    snprintf(url, sizeof(url), "%s%s", base, path);
    memset(body, 0, sizeof(*body));

    esp_http_client_config_t config = {
        .url = url,
        .timeout_ms = HTTP_TIMEOUT_MS,
        .event_handler = on_http_event,
        .user_data = body,
    };
    if (strncmp(url, "https://", 8) == 0) {
        config.crt_bundle_attach = esp_crt_bundle_attach;
    }
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return -1;
    }
    if (card != NULL) {
        esp_http_client_set_header(client, "X-Card-Identifier", card);
    }
    const int status = esp_http_client_perform(client) == ESP_OK ? esp_http_client_get_status_code(client) : -1;
    esp_http_client_cleanup(client);
    return status;
}

static void check_rest(const char *base, result_t *result)
{
    if (!check_tcp(base, result)) {
        return;
    }
    char where[40];
    strlcpy(where, result->detail, sizeof(where));

    body_t health, budget;
    const int health_status = http_get(base, "/health", NULL, &health);
    if (health_status < 0) {
        snprintf(result->detail, sizeof(result->detail), "%s accepts TCP, but the %s request got no answer",
                 where, strncmp(base, "https://", 8) == 0 ? "HTTPS" : "HTTP");
        return;
    }
    const int budget_status = http_get(base, "/api/v1/users/me/budget", CONFIG_TEST_CARD, &budget);
    result->reached = health_status == 200;
    snprintf(result->detail, sizeof(result->detail), "%s, /health -> %d, budget -> %d %.60s",
             where, health_status, budget_status, budget.data);
}

/* Control: a public web site, to tell "this Wi-Fi has no internet" apart from
 * "the server is not reachable". Any HTTP answer counts. */
static void check_internet(const char *base, result_t *result)
{
    if (!check_tcp(base, result)) {
        return;
    }
    char where[40];
    strlcpy(where, result->detail, sizeof(where));

    body_t body;
    const int status = http_get(base, "/", NULL, &body);
    result->reached = status > 0;
    snprintf(result->detail, sizeof(result->detail), "%s, %s", where,
             status > 0 ? "web request answered" : "accepts TCP, but the web request got no answer");
}

/* ---- Test run -------------------------------------------------------------- */

static void run_check(result_t *result, const char *name, const char *target,
                      void (*check)(const char *, result_t *))
{
    result->name = name;
    result->reached = false;
    if (target[0] == '\0') {
        snprintf(result->detail, sizeof(result->detail), "skipped (no address set)");
        return;
    }
    ESP_LOGI(TAG, "checking %s: %s", name, target);
    check(target, result);
}

static void test_task(void *arg)
{
    events = xEventGroupCreate();
    wifi_start();

    for (unsigned run = 1;; run++) {
        result_t wifi = {.name = "Wi-Fi \"" CONFIG_TEST_WIFI_SSID "\""};
        result_t internet = {0};
        result_t checks[4] = {0};

        ESP_LOGI(TAG, "run %u: joining Wi-Fi \"%s\"", run, CONFIG_TEST_WIFI_SSID);
        check_wifi(&wifi);
        if (wifi.reached) {
            run_check(&internet, "Internet (control)", CONFIG_TEST_INTERNET_URL, check_internet);
            run_check(&checks[0], "MQTT, public path", CONFIG_TEST_MQTT_PUBLIC_URI, check_mqtt);
            run_check(&checks[1], "MQTT, local address", CONFIG_TEST_MQTT_LOCAL_URI, check_mqtt);
            run_check(&checks[2], "REST, public path", CONFIG_TEST_REST_PUBLIC_URL, check_rest);
            run_check(&checks[3], "REST, local address", CONFIG_TEST_REST_LOCAL_URL, check_rest);
        }

        const bool mqtt = checks[0].reached || checks[1].reached;
        const bool rest = checks[2].reached || checks[3].reached;
        printf("\n==== TEST RESULT (run %u) ====\n", run);
        printf("%-22s %s  %s\n", wifi.name, wifi.reached ? "PASS" : "FAIL", wifi.detail);
        if (wifi.reached) {
            printf("%-22s %s  %s\n", internet.name, internet.reached ? "PASS" : "FAIL", internet.detail);
        }
        for (size_t i = 0; wifi.reached && i < 4; i++) {
            printf("%-22s %s  %s\n", checks[i].name, checks[i].reached ? "PASS" : "FAIL", checks[i].detail);
        }
        printf("MQTT broker reachable: %s\n", mqtt ? "YES" : "NO");
        printf("REST API reachable:    %s\n", rest ? "YES" : "NO");
        printf("OVERALL: %s\n", mqtt && rest ? "SUCCESS" : "FAILURE");
        printf("==== END ====\n\n");

        vTaskDelay(pdMS_TO_TICKS(CONFIG_TEST_REPEAT_SECONDS * 1000));
    }
}

void app_main(void)
{
    xTaskCreate(test_task, "test_server", 8192, NULL, 5, NULL);
}
