#pragma once

/*
 * Servo settings shared by servo.c and dispense.S. Macros only: this file is
 * also included from assembly.
 *
 * On a standard servo a larger angle (wider pulse) turns the horn
 * counter-clockwise; if the servo is mounted the other way round, set
 * SERVO_CCW_INCREASES_ANGLE to 0.
 */

#define SERVO_CCW_INCREASES_ANGLE 1

#define SERVO_MAX_DEG             180

/* Default target angles, in degrees. */
#define SERVO_RELEASE_DEG         90 /* counter-clockwise: the capsule falls */
#define SERVO_LOAD_DEG            0  /* clockwise: the next capsule drops in */

/* Time the horn stays open for the capsule to fall clear. */
#define DISPENSE_DROP_MS          1000
