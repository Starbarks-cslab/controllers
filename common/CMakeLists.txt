idf_component_register(SRCS "api/api_client.c"
                            "api/machine_snapshot.c"
                            "api/json_parse.c"
                            "wifi/wifi.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_http_client esp_wifi esp_event esp_netif nvs_flash)
