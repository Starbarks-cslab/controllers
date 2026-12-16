#pragma once

// Shared by C and preprocessed RISC-V assembly.
#ifdef MODULE_PICO2
#define LOAD_CELL_DT_GPIO  10
#define LOAD_CELL_SCK_GPIO 9
#define SERVO_SIGNAL_GPIO  8
#define IR_SENSOR_GPIO     7
#else
#define LOAD_CELL_DT_GPIO  6
#define LOAD_CELL_SCK_GPIO 5
#define SERVO_SIGNAL_GPIO  10
#define IR_SENSOR_GPIO     3
#endif
