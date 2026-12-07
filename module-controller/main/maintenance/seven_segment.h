#pragma once

/* Single-digit common-anode 7-segment display on seven GPIOs. */

void seven_segment_init(void);

/* Shows a digit from 0 to 9; anything else blanks the display. */
void seven_segment_show(int digit);
