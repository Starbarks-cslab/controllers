    .section .text
    .global ir_sensor_obstacle_detected
    .type ir_sensor_obstacle_detected, @function

ir_sensor_obstacle_detected:
    lui     a0, 0x60004
    lw      a0, 60(a0)
    andi    a0, a0, 8
    seqz    a0, a0
    ret

    .size ir_sensor_obstacle_detected, .-ir_sensor_obstacle_detected
