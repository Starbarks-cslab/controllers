idf_component_register(SRCS "wifi/wifi.c" "time_sync/time_sync.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_wifi esp_event esp_netif nvs_flash)
