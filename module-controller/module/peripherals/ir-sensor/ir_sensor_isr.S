/*
 * IR break-beam interrupt handler, called by the ESP-IDF GPIO ISR service as a
 * normal function: the service saves the registers, clears the interrupt
 * status and returns from the interrupt. C equivalent:
 *
 *   void IRAM_ATTR ir_sensor_isr(void *queue)
 *   {
 *       ir_sensor_event_t event = {
 *           .blocked = gpio_get_level(IR_SENSOR_GPIO) == IR_SENSOR_BLOCKED_LEVEL,
 *           .at_us = esp_timer_get_time(),
 *       };
 *       BaseType_t woken = pdFALSE;
 *       xQueueGenericSendFromISR(queue, &event, &woken, queueSEND_TO_BACK);
 *       if (woken) vPortYieldFromISR();
 *   }
 *
 * The constants below must match ir_sensor.h and the ESP-IDF headers;
 * ir_sensor.c checks them with _Static_assert.
 */

#include "../pins.h"

    .equ GPIO_IN_REG,        0x6000403C  /* DR_REG_GPIO_BASE + 0x3C */
    .equ IR_PIN,             IR_SENSOR_GPIO
    .equ IR_BLOCKED_LEVEL,   1           /* IR_SENSOR_BLOCKED_LEVEL */
    .equ QUEUE_SEND_TO_BACK, 0           /* queueSEND_TO_BACK */

/* Stack frame, 32 bytes (the RISC-V ABI keeps sp 16-byte aligned):
 *    0  ir_sensor_event_t.blocked  (bool)
 *    8  ir_sensor_event_t.at_us    (int64: low word at 8, high word at 12)
 *   16  BaseType_t woken
 *   24  saved s0
 *   28  saved ra
 */
    .equ FRAME,      32
    .equ EV_BLOCKED, 0
    .equ EV_AT_LO,   8
    .equ EV_AT_HI,   12
    .equ WOKEN,      16
    .equ SAVED_S0,   24
    .equ SAVED_RA,   28

    .section .iram1.ir_sensor_isr, "ax"  /* in IRAM, like IRAM_ATTR */
    .global  ir_sensor_isr
    .type    ir_sensor_isr, @function
    .align   2

/* void ir_sensor_isr(void *queue) */
ir_sensor_isr:
    addi  sp, sp, -FRAME
    sw    ra, SAVED_RA(sp)
    sw    s0, SAVED_S0(sp)
    mv    s0, a0                    # s0 = queue; callee-saved, survives calls

    /* blocked = ((GPIO_IN >> IR_PIN) & 1) == IR_BLOCKED_LEVEL */
    li    t0, GPIO_IN_REG
    lw    t1, 0(t0)
    srli  t1, t1, IR_PIN
    andi  t1, t1, 1
    .if IR_BLOCKED_LEVEL == 0
    xori  t1, t1, 1                 # low = blocked: invert
    .endif
    sb    t1, EV_BLOCKED(sp)

    call  esp_timer_get_time        # int64 returned in a0 (low) / a1 (high)
    sw    a0, EV_AT_LO(sp)
    sw    a1, EV_AT_HI(sp)

    /* xQueueGenericSendFromISR(queue, &event, &woken, queueSEND_TO_BACK) */
    sw    zero, WOKEN(sp)           # woken = pdFALSE
    mv    a0, s0
    addi  a1, sp, EV_BLOCKED
    addi  a2, sp, WOKEN
    li    a3, QUEUE_SEND_TO_BACK
    call  xQueueGenericSendFromISR  # if the queue is full the edge is dropped

    /* portYIELD_FROM_ISR(woken): switch to the woken task on interrupt exit */
    lw    t0, WOKEN(sp)
    beqz  t0, 1f
    call  vPortYieldFromISR
1:
    lw    s0, SAVED_S0(sp)
    lw    ra, SAVED_RA(sp)
    addi  sp, sp, FRAME
    ret

    .size ir_sensor_isr, .-ir_sensor_isr
