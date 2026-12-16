set(mock_input_sources)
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
    if(CONFIG_MACHINE_DISPLAY_MIRROR)
        list(APPEND display_sources "display/mirror.c")
    endif()
endif()
if(CONFIG_MACHINE_MOCK_INPUT)
    list(APPEND mock_input_sources "drivers/mock/input_driver.c")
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
                            "modes/maintenance/maintenance.c"
                            "service/service.c"
                            "service/api_client.c"
                            "service/machine_snapshot.c"
                            ${display_sources}
                            ${mock_input_sources}
                       EMBED_FILES ${display_assets}
                       INCLUDE_DIRS "." "drivers/include"
                       PRIV_REQUIRES common bt mqtt mbedtls espressif__cjson esp_driver_gpio esp_driver_uart esp_driver_usb_serial_jtag esp_event esp_http_client esp_netif esp_hw_support ${display_deps})

if(CONFIG_COMM_TEST_ENABLED)
    target_link_libraries(${COMPONENT_LIB} PRIVATE idf::comm_test)
endif()
