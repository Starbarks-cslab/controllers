#pragma once

#define MODULE_CONTROL_ID_MAX_LEN 32
#define MODULE_CONTROL_MTU 256

#define MODULE_CONTROL_UUID(characteristic) BLE_UUID128_INIT( \
    0x01, 0x50, 0x91, 0x9d, 0x6b, 0x6b, 0x08, 0x8f, \
    0x77, 0x4e, 0xc5, 0x2d, characteristic, 0x00, 0xe1, 0xa5)
#define MODULE_CONTROL_SERVICE_UUID MODULE_CONTROL_UUID(0x00)
#define MODULE_CONTROL_COMMAND_UUID MODULE_CONTROL_UUID(0x01)
#define MODULE_CONTROL_STATUS_UUID MODULE_CONTROL_UUID(0x02)

#define MODULE_CONTROL_DISPENSE_PREFIX(dispenser, module) \
    "{\"command\":\"dispense\",\"dispenserId\":\"" dispenser \
    "\",\"moduleId\":\"" module "\",\"requestId\":"
