set(mock_input_sources)
if(CONFIG_MACHINE_MOCK_INPUT)
    list(APPEND mock_input_sources "drivers/mock/input_driver.c")
endif()

set(gpio_input_sources)
if(CONFIG_MACHINE_GPIO_INPUT)
    list(APPEND gpio_input_sources "drivers/input_driver.c" "drivers/gpio/input_filter.c")
endif()

set(display_sources)
if(CONFIG_MACHINE_ILI9488_DISPLAY)
    include("drivers/display/ui/file_list_gen.cmake")
    list(APPEND display_sources "drivers/display/display.c" "drivers/display/display_ui.c")
    list(APPEND display_sources ${LV_EDITOR_PROJECT_SOURCES})
endif()

idf_component_register(SRCS "main.c"
                            "../../common/mqtt/mqtt.c"
                            "../../common/ble/ble.c"
                            "../../common/ble/module_status.c"
                            "state/machine_state.c"
                            "state/machine_identity.c"
                            "state/user_auth.c"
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
                            ${mock_input_sources}
                            ${gpio_input_sources}
                       INCLUDE_DIRS "." "drivers/include"
                       PRIV_REQUIRES common bt mbedtls mqtt espressif__cjson esp_app_format esp_hw_support esp_driver_gpio esp_driver_spi esp_driver_uart esp_driver_usb_serial_jtag esp_event esp_http_client esp_lcd esp_netif esp_timer atanisoft__esp_lcd_ili9488 espressif__esp_lvgl_port lvgl__lvgl)

if(CONFIG_MACHINE_ILI9488_DISPLAY)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LV_LVGL_H_INCLUDE_SIMPLE)
endif()
