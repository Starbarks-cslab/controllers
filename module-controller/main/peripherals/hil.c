#include "driver/usb_serial_jtag_vfs.h"
#include "esp_timer.h"
#include "hil_protocol.h"
#include "tasks.h"
#include <inttypes.h>
#include <stdio.h>
#include <unistd.h>

static void send_frame(const char *payload)
{
    char line[HIL_LINE_SIZE];
    int n = hil_encode(line, payload);
    if (n > 0) write(STDOUT_FILENO, line, n);
}

void peripherals_init(void)
{
    usb_serial_jtag_vfs_set_rx_line_endings(ESP_LINE_ENDINGS_LF);
    usb_serial_jtag_vfs_set_tx_line_endings(ESP_LINE_ENDINGS_LF);
}

void sensors_task(void *arg)
{
    char line[HIL_LINE_SIZE];
    size_t used = 0;
    int64_t hello_at = 0;
    for (;;) {
        int64_t now = esp_timer_get_time();
        if (now >= hello_at) {
            send_frame("HELLO " CONFIG_MODULE_ID);
            hello_at = now + 1000000;
        }
        char data[128];
        ssize_t n = read(STDIN_FILENO, data, sizeof(data));
        for (ssize_t i = 0; i < n; ++i) {
            if (used < sizeof(line)) line[used++] = data[i];
            if (data[i] == '\n') {
                sensor_frame_t sample;
                if (hil_decode(line, used, &sample)) sensors_update(sample);
                used = 0;
            }
        }
        vTaskDelay(1);
    }
}

static bool move(const dispense_command_t *command, bool swing)
{
    sensor_snapshot_t s = sensors_snapshot();
    if (!s.valid || s.epoch != command->before.epoch) return false;
    // Distinct wire IDs prevent a delayed swing acknowledgement satisfying rest.
    static uint32_t id;
    if (!id) id = s.frame.servo_id;
    do {
        ++id;
    } while (!id || id == s.frame.servo_id);
    char payload[32];
    snprintf(payload, sizeof(payload), "SERVO %" PRIu32 " %u", id, (unsigned)swing);
    send_frame(payload);
    int64_t deadline = esp_timer_get_time() + 3200000;
    while (esp_timer_get_time() < deadline) {
        vTaskDelay(1);
        s = sensors_snapshot();
        if (!s.valid || s.epoch != command->before.epoch) return false;
        if (s.frame.servo_id == id && s.frame.reached) return true;
    }
    return false;
}

bool peripherals_dispense(const dispense_command_t *command)
{
    return move(command, true) && move(command, false);
}
