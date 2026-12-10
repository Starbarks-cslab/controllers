set(comm_test_sources)
if(CONFIG_COMM_TEST_ENABLED)
    list(APPEND comm_test_sources "comm_test.c"
                            "comm_net.c"
                            "comm_mqtt.c"
                            "comm_http.c")
endif()

idf_component_register(SRCS ${comm_test_sources}
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_wifi esp_netif esp_event nvs_flash
                                     esp_http_client mbedtls)
