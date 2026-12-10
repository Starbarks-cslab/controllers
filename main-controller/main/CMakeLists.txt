set(mock_input_sources)
if(CONFIG_MACHINE_MOCK_INPUT)
    list(APPEND mock_input_sources "drivers/mock/input_driver.c")
endif()

set(comm_test_dependency)
if(COMM_TEST)
    list(APPEND comm_test_dependency comm_test)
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
                            ${mock_input_sources}
                       INCLUDE_DIRS "." "drivers/include"
                       PRIV_REQUIRES common bt mqtt espressif__cjson esp_driver_gpio esp_driver_uart esp_driver_usb_serial_jtag esp_event esp_http_client esp_netif ${comm_test_dependency})
