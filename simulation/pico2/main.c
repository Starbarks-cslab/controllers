#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "hardware/clocks.h"
#include "hardware/pio.h"
#include "bridge.pio.h"
#include "bridge.h"
#include "controls.h"
#include "hil_protocol.h"

enum { DT = 2, SCK = 3, PWM_IN = 4, IR = 5, HX = 0, PWM = 1 };
#define HELLO "HELLO PICO2:" MODULE_ID
_Static_assert(sizeof(HELLO) + 8 <= HIL_LINE_SIZE, "Module ID too long");

static void send_frame(const char *payload)
{
    char line[HIL_LINE_SIZE];
    int n = hil_encode(line, payload);
    if (!n) panic("Invalid bridge frame");
    stdio_put_string(line, n, false, false);
}

static void init_pins(void)
{
    gpio_init_mask(CONTROL_MASK);
    gpio_put_masked(CONTROL_MASK, 0);
    for (unsigned pin = ENC_A; pin <= CANCEL_PIN; ++pin) gpio_disable_pulls(pin);
    gpio_init(IR);
    gpio_put(IR, false);
    gpio_set_dir(IR, GPIO_OUT);
    pio_gpio_init(pio0, SCK);
    pio_gpio_init(pio0, DT);
    pio_gpio_init(pio0, PWM_IN);
    // GPIO9 and GPIO8 are C3 boot straps. Never bias them low during reset.
    gpio_pull_up(SCK);
    gpio_pull_up(PWM_IN);

    uint offset = pio_add_program(pio0, &servo_program);
    pio_sm_config c = servo_program_get_default_config(offset);
    sm_config_set_in_pins(&c, PWM_IN);
    sm_config_set_jmp_pin(&c, PWM_IN);
    sm_config_set_clkdiv(&c, clock_get_hz(clk_sys) / 2000000.0f);
    pio_sm_init(pio0, PWM, offset, &c);
    pio_sm_set_enabled(pio0, PWM, true);
}

static void reset_hx(uint offset)
{
    pio_sm_config c = hx711_program_get_default_config(offset);
    sm_config_set_in_pins(&c, SCK);
    sm_config_set_set_pins(&c, DT, 1);
    sm_config_set_out_pins(&c, DT, 1);
    sm_config_set_out_shift(&c, false, false, 32);
    pio_sm_init(pio0, HX, offset, &c);
    pio_sm_set_pins_with_mask(pio0, HX, 1u << DT, 1u << DT);
    pio_sm_set_consecutive_pindirs(pio0, HX, DT, 1, true);
    pio_sm_set_enabled(pio0, HX, true);
}

static void receive(sensor_snapshot_t *latest, control_t *control)
{
    static char line[HIL_LINE_SIZE];
    static size_t length;
    for (int i = 0; i < HIL_LINE_SIZE; ++i) {
        int ch = getchar_timeout_us(0);
        if (ch < 0) break;
        if (length < sizeof(line)) line[length++] = (char)ch;
        if (ch != '\n') continue;
        sensor_frame_t frame;
        if (length >= 10 && !memcmp(line, "@H1 INPUT ", 10)) {
            const char *payload = hil_payload(line, length);
            uint64_t now = time_us_64();
            if (!payload || !sensor_fresh(*latest, now) || !control_start(control, payload, now))
                puts("Input rejected: invalid, busy or stale");
        } else if (hil_decode(line, length, &frame)) {
            sensor_snapshot_t previous = *latest;
            sensor_accept(latest, frame, time_us_64());
            if (latest->valid && previous.epoch == latest->epoch) {
                // A whole occlusion can fit between the bench's 50 ms snapshots.
                uint32_t missed = missed_entries(previous.frame, latest->frame);
                if (missed > 6) {
                    puts("Invalid IR count; resynchronizing");
                    *latest = (sensor_snapshot_t){0};
                } else {
                    for (uint32_t j = 0; j < missed; ++j) {
                        gpio_put(IR, false);
                        sleep_us(2000);
                        gpio_put(IR, true);
                        sleep_us(2000);
                        gpio_put(IR, false);
                    }
                    if (frame.blocked && (missed || (previous.frame.blocked &&
                                                     previous.frame.entries != frame.entries))) {
                        gpio_put(IR, false);
                        sleep_us(2000);
                    }
                    gpio_put(IR, frame.blocked);
                }
            }
        } else {
            puts("Invalid HIL frame");
        }
        length = 0;
    }
}

int main(void)
{
    stdio_init_all();
    init_pins();
    uint offset = pio_add_program(pio0, &hx711_program);
    reset_hx(offset);
    sensor_snapshot_t latest = {0};
    control_t control = {0};
    uint64_t hello_at = 0, sample_at = 0;
    unsigned reads = 0;
    uint32_t move = 0;
    bool pending = false, extended = false, live = false;
    while (true) {
        bool connected = stdio_usb_connected();
        if (connected) {
            if (time_us_64() >= hello_at) {
                send_frame(HELLO);
                hello_at = time_us_64() + 500000;
            }
            receive(&latest, &control);
        } else {
            hello_at = 0;
            latest = (sensor_snapshot_t){0};
        }
        uint64_t now = time_us_64();
        bool fresh = sensor_fresh(latest, now);
        if (!fresh) control = (control_t){0};
        gpio_set_dir_masked(CONTROL_MASK, control_low_mask(&control, now));
        if (!fresh && live) {
            gpio_put(IR, false);
            reset_hx(offset);
            pending = false;
            if (connected) puts("Sensor stream stale; outputs idle");
        }
        live = fresh;
        while (!pio_sm_is_rx_fifo_empty(pio0, PWM)) {
            uint32_t us = pio_sm_get(pio0, PWM);
            if (servo_transition(us, &extended) && live) {
                char payload[32];
                if (!++move) ++move;
                snprintf(payload, sizeof(payload), "SERVO %lu %u", (unsigned long)move, (unsigned)extended);
                send_frame(payload);
            }
        }
        if (live && !pio_sm_is_rx_fifo_empty(pio0, HX)) {
            pio_sm_get(pio0, HX);
            if (reads < EMPTY_READS) ++reads;
            pending = false;
        }
        if (live && !pending && now >= sample_at) {
            pio_sm_put(pio0, HX, hx_word(latest.frame.mg, reads));
            sample_at = now + 100000;
            pending = true;
        }
        sleep_us(100);
    }
}
