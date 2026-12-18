/*
 * dispense(): releases one capsule and loads the next (ESP32-C3, RV32IMC).
 *
 *   esp_err_t dispense(int release_deg, int load_deg);
 *
 * 1. Turns counter-clockwise to release_deg: the capsule falls.
 * 2. Waits DISPENSE_DROP_MS for it to fall clear.
 * 3. Turns clockwise to load_deg: the next capsule drops in.
 *
 * The servo PWM itself stays in C (servo_move_to in servo.c). Standard RISC-V
 * calling convention (ilp32): arguments in a0/a1, result in a0, ra and s0
 * saved by the callee, stack kept 16-byte aligned.
 */

#include "sdkconfig.h"
#include "servo_config.h"

/* From esp_err.h, which is C only. */
#define ESP_ERR_INVALID_ARG 0x102

/* pdMS_TO_TICKS(DISPENSE_DROP_MS), worked out by the assembler. */
.equ DROP_TICKS, (DISPENSE_DROP_MS * CONFIG_FREERTOS_HZ) / 1000

    .section .text.dispense, "ax", @progbits
    .globl  dispense
    .type   dispense, @function
    .balign 2
dispense:
    /* Both angles in 0..SERVO_MAX_DEG. Unsigned compare, so a negative
     * angle looks huge and fails the same check. */
    li      t0, SERVO_MAX_DEG + 1
    bgeu    a0, t0, .Linvalid
    bgeu    a1, t0, .Linvalid

    /* release_deg must be counter-clockwise from load_deg. */
#if SERVO_CCW_INCREASES_ANGLE
    bge     a1, a0, .Linvalid       /* need release > load */
#else
    bge     a0, a1, .Linvalid       /* need release < load */
#endif

    addi    sp, sp, -16
    sw      ra, 12(sp)
    sw      s0, 8(sp)
    mv      s0, a1                  /* keep load_deg across the calls */

    /* Counter-clockwise: open the way and let the capsule fall. */
    call    servo_move_to           /* a0 = release_deg */
    bnez    a0, .Lreturn            /* PWM error: pass it on */

    li      a0, DROP_TICKS
    call    vTaskDelay

    /* Clockwise: back to the load position, the next capsule drops in. */
    mv      a0, s0
    call    servo_move_to           /* its result is ours */

.Lreturn:
    lw      ra, 12(sp)
    lw      s0, 8(sp)
    addi    sp, sp, 16
    ret

.Linvalid:
    li      a0, ESP_ERR_INVALID_ARG
    ret

    .size   dispense, . - dispense
