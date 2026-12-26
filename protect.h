// Fault detection. The fastest protection (over-current) lives in the PWM interrupt.
#ifndef PROTECT_H
#define PROTECT_H

#include <stdint.h>

#define FAULT_OVP 0x04           // battery voltage far above the absorption target

void protect_update_limits(void);   // call after any change of imax or the current calibration
uint8_t protect_check(void);        // fault bits seen since the last call (FAULT_*), 0 if none

#endif
