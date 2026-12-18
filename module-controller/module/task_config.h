#pragma once

#define RECOVER_PRIORITY         2
#define RECOVER_STACK            4096
#define RECOVER_PERIOD_MS        10000

#define MODULE_STATUS_PRIORITY  4
#define MODULE_STATUS_STACK     4096
#define MODULE_STATUS_PERIOD_MS 1000

#define BLE_STATUS_PRIORITY      3
#define BLE_STATUS_STACK         4096

#define MODULE_MQTT_PRIORITY     3
#define MODULE_MQTT_STACK        4096

#define MEASURE_PRIORITY         4
#define MEASURE_STACK            4096
#define MEASURE_PERIOD_MS        100

#define BLE_COMMAND_PRIORITY     4
#define BLE_COMMAND_STACK        3072
#define BLE_COMMAND_PERIOD_MS    100

#define DISPENSER_PRIORITY       6
#define DISPENSER_STACK          4096

#define SELF_TEST_PRIORITY       2
#define SELF_TEST_STACK          4096
#define SELF_TEST_PERIOD_MS      10000
