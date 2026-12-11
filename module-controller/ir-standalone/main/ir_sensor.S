    .section .text
    .global ir_sensor_gpio3_level
    .type ir_sensor_gpio3_level, @function

ir_sensor_gpio3_level:
    lui     a0, 0x60004
    lw      a0, 60(a0)
    andi    a0, a0, 8
    ret

    .size ir_sensor_gpio3_level, .-ir_sensor_gpio3_level
