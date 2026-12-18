set(MODULE_DIR "../../../../module-controller/module")
set(BLE_DIR "${MODULE_DIR}/communication/ble")
set(SERVO_DIR "${MODULE_DIR}/peripherals/servo")

idf_component_register(SRCS "test_ble_dispense.c"
                            "${BLE_DIR}/module_ble.c"
                            "${SERVO_DIR}/servo.c"
                            "${SERVO_DIR}/dispense.S"
                       INCLUDE_DIRS "${BLE_DIR}" "${SERVO_DIR}" "../../../../common/include"
                       PRIV_REQUIRES bt esp_driver_gpio esp_driver_ledc)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    CONFIG_MODULE_DISPENSER_ID="bench"
    CONFIG_MODULE_ID="test-ble-dispense")
