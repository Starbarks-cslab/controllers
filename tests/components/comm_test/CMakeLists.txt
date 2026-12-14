idf_component_register(SRCS "comm_test.c" "comm_net.c" "comm_mqtt.c" "comm_http.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_wifi esp_netif esp_event nvs_flash
                                     esp_http_client mbedtls)
