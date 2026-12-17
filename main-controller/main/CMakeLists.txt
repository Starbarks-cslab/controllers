set(display_sources)
set(display_assets)
# Minimal builds discover dependencies before Kconfig is available.
set(display_deps esp_timer lvgl__lvgl esp_lcd esp_driver_spi lwip)
if(CONFIG_MACHINE_DISPLAY)
    list(APPEND display_assets "display/starbarks.rgb565")
    list(APPEND display_sources "display/machine_display.c")
    if(CONFIG_MACHINE_DISPLAY_PANEL)
        list(APPEND display_sources "display/ili9488.c")
    endif()
endif()

idf_component_register(SRCS "main.c"
                            "../../common/mqtt/mqtt.c"
                            "../../common/ble/ble.c"
                            "../../common/ble/module_status.c"
                            "state/machine_state.c"
                            "state/machine_identity.c"
                            "state/user_auth.c"
                            "state/selection_state.c"
                            "tunnel/reverse_test_tunnel.c"
                            "modes/working/user_input.c"
                            "modes/working/data_dispatcher.c"
                            "modes/working/module_receiver.c"
                            "modes/working/status_logging.c"
                            "modes/idle/self_test.c"
                            "service/service.c"
                            "service/api_client.c"
                            "service/machine_snapshot.c"
                            ${display_sources}
                            "drivers/input_driver.c"
                       EMBED_FILES ${display_assets}
                       INCLUDE_DIRS "." "drivers/include"
                       PRIV_REQUIRES common bt mqtt mbedtls espressif__cjson esp_driver_gpio esp_event esp_http_client esp_netif esp_hw_support ${display_deps})
