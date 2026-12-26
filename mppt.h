// Maximum power point tracking by perturb and observe, with an optional global sweep.
#ifndef MPPT_H
#define MPPT_H

#include <stdint.h>

void mppt_reset(uint16_t duty);          // start tracking from this duty (units of 1 / DUTY_FULL)
uint16_t mppt_duty(void);                // duty requested by the tracker
void mppt_clamp(uint16_t max_duty);      // the limiters are binding: do not wind up above this
// Call once per measurement frame. max_up is how far the duty may still rise (duty units) before a
// voltage or current limit is reached; 0 = hold, do not step upward.
void mppt_frame(uint8_t limited, uint16_t max_up);
void mppt_start_sweep(uint16_t from_duty);   // scan upward from this duty and jump to the best point (USE_SWEEP)
uint8_t mppt_sweeping(void);                 // (USE_SWEEP)

#endif
