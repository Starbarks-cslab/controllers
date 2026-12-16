if(CONFIG_MODULE_USB_HIL)
    set(peripherals "peripherals/hil.c" "peripherals/hil_protocol.c")
else()
    set(peripherals "peripherals/ir-sensor/ir_sensor.c"
                    "peripherals/ir-sensor/ir_sensor_isr.S"
                    "peripherals/load-cell/load_cell.c"
                    "peripherals/load-cell/hx711.S"
                    "peripherals/servo/servo.c"
                    "peripherals/servo/dispense.S")
endif()

idf_component_register(SRCS "main.c"
                            "status/module_status.c"
                            "modes/working/sensors.c"
                            "modes/working/dispenser.c"
                            "modes/working/check_dispenser.c"
                            "modes/idle/self_test.c"
                            ${peripherals}
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES common bt esp_driver_gpio esp_driver_ledc esp_timer
                                     esp_wifi esp_netif esp_event mbedtls mqtt esp_driver_usb_serial_jtag)

if(MODULE_HIL AND NOT CONFIG_MODULE_USB_HIL)
    message(FATAL_ERROR "HIL requested but disabled in sdkconfig; use a fresh build-hil directory")
endif()

if(MODULE_PICO2)
    if(CONFIG_MODULE_USB_HIL OR COMM_TEST OR CMAKE_BINARY_DIR STREQUAL "${CMAKE_SOURCE_DIR}/build")
        message(FATAL_ERROR "Use -B build-pico2 -D MODULE_PICO2=1 separately from USB HIL and comm-test")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MODULE_PICO2=1)
endif()

# Keep the optional, locally configured communications drivers buildable.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/communication/config_comm.h")
    target_sources(${COMPONENT_LIB} PRIVATE communication/wifi.c communication/ble.c communication/mqtt.c)
endif()

if(CONFIG_COMM_TEST_ENABLED)
    target_link_libraries(${COMPONENT_LIB} PRIVATE idf::comm_test)
endif()
