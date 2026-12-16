set(drivers "${CMAKE_CURRENT_LIST_DIR}/../../../module-controller/main/peripherals")
idf_component_register(SRCS "main.c" "command.c"
                            "${drivers}/ir-sensor/ir_sensor.c"
                            "${drivers}/ir-sensor/ir_sensor_isr.S"
                            "${drivers}/load-cell/load_cell.c"
                            "${drivers}/load-cell/hx711.S"
                            "${drivers}/servo/servo.c"
                            "${drivers}/servo/dispense.S"
                       INCLUDE_DIRS "." "${drivers}"
                       PRIV_REQUIRES bt esp_driver_gpio esp_driver_ledc esp_timer)
