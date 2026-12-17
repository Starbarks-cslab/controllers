idf_component_register(SRCS "main.c"
                            "tasks/recover.c"
                            "../../common/ble/peripheral.c"
                            "../../common/ble/module_status.c"
                            "communication/com_init.c"
                            "communication/module_mqtt.c"
                            "peripherals/ir-sensor/ir_sensor.c"
                            "peripherals/ir-sensor/ir_sensor_isr.S"
                            "peripherals/load-cell/load_cell.c"
                            "peripherals/servo/servo.c"
                            "peripherals/servo/dispense.S"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES common bt esp_driver_gpio esp_driver_ledc esp_timer
                                     esp_wifi esp_event mbedtls mqtt espressif__cjson)
