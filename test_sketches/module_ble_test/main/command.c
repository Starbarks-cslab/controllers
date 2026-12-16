#include "command.h"

#include <string.h>
#include "servo/servo_config.h"

command_t parse_command(const char *data, size_t length)
{
    if (length == 4 && !memcmp(data, "TARE", 4))
        return (command_t){.kind = TARE};
    if (length == 8 && !memcmp(data, "DISPENSE", 8))
        return (command_t){.kind = DISPENSE};
    if ((length == 7 || length == 8) && !memcmp(data, "ANGLE ", 6)) {
        int angle = 0;
        for (size_t i = 6; i < length; ++i) {
            if (data[i] < '0' || data[i] > '9') return (command_t){.kind = INVALID};
            angle = angle * 10 + data[i] - '0';
        }
        if (angle >= SERVO_LOAD_DEG && angle <= SERVO_RELEASE_DEG)
            return (command_t){.kind = ANGLE, .angle = angle};
    }
    return (command_t){.kind = INVALID};
}
