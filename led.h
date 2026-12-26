// Status LED on PD4, driven by blink patterns.
#ifndef LED_H
#define LED_H

#include <stdint.h>

// Pattern: durations in ms, on / off / on / off ..., ending with 0.
extern const uint16_t pat_idle[];
extern const uint16_t pat_bulk[];
extern const uint16_t pat_abs[];
extern const uint16_t pat_float[];
extern const uint16_t pat_fault[];

void led_init(void);
void led_mode(const uint16_t *p);   // switch pattern (no effect if it is already running)
void led_task(void);                // call often

#endif
