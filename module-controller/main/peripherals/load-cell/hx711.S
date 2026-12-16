/*
 * HX711 load-cell amplifier, driven directly through the ESP32-C3 GPIO and
 * IO MUX registers (no ESP-IDF GPIO driver). Wiring is selected in pins.h.
 *
 * HX711 two-wire protocol (datasheet, channel A, gain 128):
 *   - DT high: conversion in progress. DT low: a 24-bit sample is ready.
 *   - 24 SCK pulses shift the sample out, MSB first; DT is valid 0.1 us after
 *     each rising edge. Sample is 24-bit two's complement.
 *   - 1 extra pulse selects channel A, gain 128 for the next conversion.
 *   - SCK high for more than 60 us powers the chip down, so SCK idles low and
 *     interrupts are masked while clocking, so nothing can stretch a pulse.
 *
 * C equivalent:
 *
 *   void hx711_init(void)
 *   {
 *       SCK_IO_MUX = GPIO function, drive 2;                 // SCK: output
 *       SCK_OUT_SEL = SIG_GPIO_OUT_IDX;
 *       GPIO_OUT_W1TC = 1 << SCK; GPIO_ENABLE_W1TS = 1 << SCK;
 *       DT_IO_MUX = GPIO function, drive 2, input, pull-up;  // DT: input
 *       GPIO_ENABLE_W1TC = 1 << DT;
 *   }
 *
 *   bool hx711_ready(void) { return ((GPIO_IN >> DT) & 1) == 0; }
 *
 *   int32_t hx711_read(void)
 *   {
 *       uint32_t value = 0;
 *       disable interrupts;
 *       for (int i = 0; i < 24; i++) {
 *           GPIO_OUT_W1TS = 1 << SCK; delay();
 *           value = (value << 1) | ((GPIO_IN >> DT) & 1);
 *           GPIO_OUT_W1TC = 1 << SCK; delay();
 *       }
 *       GPIO_OUT_W1TS = 1 << SCK; delay();                   // 25th: A, 128
 *       GPIO_OUT_W1TC = 1 << SCK;
 *       restore interrupts;
 *       return (int32_t)(value << 8) >> 8;                   // sign-extend
 *   }
 *
 * The constants below must match load_cell.h and the ESP-IDF headers;
 * load_cell.c checks them with _Static_assert.
 */

#include "../pins.h"

    .equ GPIO_BASE,          0x60004000  /* DR_REG_GPIO_BASE */
    .equ GPIO_OUT_W1TS,      0x08        /* GPIO_OUT_W1TS_REG - base */
    .equ GPIO_OUT_W1TC,      0x0C        /* GPIO_OUT_W1TC_REG - base */
    .equ GPIO_ENABLE_W1TS,   0x24        /* GPIO_ENABLE_W1TS_REG - base */
    .equ GPIO_ENABLE_W1TC,   0x28        /* GPIO_ENABLE_W1TC_REG - base */
    .equ GPIO_IN,            0x3C        /* GPIO_IN_REG - base */
    .equ GPIO_FUNC0_OUT_SEL, 0x554       /* GPIO_FUNC0_OUT_SEL_CFG_REG - base */
    .equ SIG_GPIO_OUT_IDX,   128         /* output driven by GPIO_OUT */

    .equ IO_MUX_BASE,        0x60009000  /* DR_REG_IO_MUX_BASE */
    .equ IO_MUX_GPIO0,       0x04        /* IO_MUX_GPIOn_REG = base + 4 + 4n */
    .equ FUN_PU,             1 << 8      /* pull-up */
    .equ FUN_IE,             1 << 9      /* input enable */
    .equ FUN_DRV_2,          2 << 10     /* drive strength 2 (default) */
    .equ MCU_SEL_GPIO,       1 << 12     /* PIN_FUNC_GPIO */

    .equ SCK_PIN,            LOAD_CELL_SCK_GPIO
    .equ DT_PIN,             LOAD_CELL_DT_GPIO
    .equ SCK_MASK,           1 << SCK_PIN
    .equ DT_MASK,            1 << DT_PIN
    .equ SCK_IO_MUX,         IO_MUX_GPIO0 + 4 * SCK_PIN
    .equ DT_IO_MUX,          IO_MUX_GPIO0 + 4 * DT_PIN
    .equ SCK_OUT_SEL,        GPIO_FUNC0_OUT_SEL + 4 * SCK_PIN

    .equ DATA_BITS,          24
    .equ GAIN_PULSES,        1           /* 1: channel A, gain 128 */
    .equ MSTATUS_MIE,        0x8         /* machine interrupt enable */

    /* Half period of SCK. About 3 cycles per iteration: 64 gives ~1.2 us at
     * 160 MHz (~2.4 us at 80 MHz). The HX711 needs 0.2 to 50 us high. */
    .equ HALF_PERIOD_LOOPS,  64

/* Busy-wait half an SCK period. Uses t5. */
.macro HALF_PERIOD
    li    t5, HALF_PERIOD_LOOPS
9:
    addi  t5, t5, -1
    bnez  t5, 9b
.endm

    /* In IRAM, like IRAM_ATTR: a flash cache miss must not stretch a pulse. */
    .section .iram1.hx711, "ax"
    .align   2

/* void hx711_init(void) */
    .global  hx711_init
    .type    hx711_init, @function
hx711_init:
    li    t0, GPIO_BASE
    li    t1, IO_MUX_BASE

    /* SCK: GPIO function, output through GPIO_OUT, driven low */
    li    t2, MCU_SEL_GPIO | FUN_DRV_2
    sw    t2, SCK_IO_MUX(t1)
    li    t2, SIG_GPIO_OUT_IDX
    sw    t2, SCK_OUT_SEL(t0)
    li    t2, SCK_MASK
    sw    t2, GPIO_OUT_W1TC(t0)         # low first, then enable: no glitch
    sw    t2, GPIO_ENABLE_W1TS(t0)

    /* DT: GPIO function, input with pull-up (reads "not ready" if unplugged) */
    li    t2, MCU_SEL_GPIO | FUN_DRV_2 | FUN_IE | FUN_PU
    sw    t2, DT_IO_MUX(t1)
    li    t2, DT_MASK
    sw    t2, GPIO_ENABLE_W1TC(t0)
    ret
    .size hx711_init, .-hx711_init

/* bool hx711_ready(void) */
    .global  hx711_ready
    .type    hx711_ready, @function
hx711_ready:
    li    t0, GPIO_BASE
    lw    a0, GPIO_IN(t0)
    srli  a0, a0, DT_PIN
    andi  a0, a0, 1
    xori  a0, a0, 1                     # DT low = ready
    ret
    .size hx711_ready, .-hx711_ready

/* int32_t hx711_read(void) -- call only when hx711_ready() */
    .global  hx711_read
    .type    hx711_read, @function
hx711_read:
    li    t0, GPIO_BASE
    li    t1, SCK_MASK
    li    t2, DATA_BITS                 # bits left
    li    a0, 0                         # value
    csrrci t6, mstatus, MSTATUS_MIE     # t6 = old mstatus; interrupts off

1:  /* one data bit */
    sw    t1, GPIO_OUT_W1TS(t0)         # SCK high: HX711 shifts the next bit
    HALF_PERIOD
    lw    t3, GPIO_IN(t0)               # sample DT before the falling edge
    sw    t1, GPIO_OUT_W1TC(t0)         # SCK low
    srli  t3, t3, DT_PIN
    andi  t3, t3, 1
    slli  a0, a0, 1
    or    a0, a0, t3                    # value = value << 1 | DT
    HALF_PERIOD
    addi  t2, t2, -1
    bnez  t2, 1b

    li    t2, GAIN_PULSES
2:  /* gain/channel pulses for the next conversion; DT is ignored */
    sw    t1, GPIO_OUT_W1TS(t0)
    HALF_PERIOD
    sw    t1, GPIO_OUT_W1TC(t0)
    HALF_PERIOD
    addi  t2, t2, -1
    bnez  t2, 2b

    andi  t6, t6, MSTATUS_MIE
    csrs  mstatus, t6                   # interrupts back on, if they were on

    slli  a0, a0, 8                     # sign-extend 24 -> 32 bits
    srai  a0, a0, 8
    ret
    .size hx711_read, .-hx711_read
