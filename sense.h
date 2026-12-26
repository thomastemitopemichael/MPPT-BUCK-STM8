// Turns ADC frames into volts, amps and power, with calibration.
#ifndef SENSE_H
#define SENSE_H

#include <stdint.h>
#include "adc.h"

typedef struct {
    uint16_t vin;                // mV
    uint16_t vout;               // mV (battery voltage)
    int16_t iout;                // mA (battery current)
    uint32_t pwr;                // vout x iout / 1024: about mW, used only for comparisons
} Meas;

extern Meas meas;

void sense_update(const AdcFrame *f);

// calibration (the values come from your meter; each returns 0 if it cannot be done now)
uint8_t cal_vout(uint16_t actual_mv);
uint8_t cal_vin(uint16_t actual_mv);
uint8_t cal_iout(uint16_t actual_ma);    // needs at least 0.5 A flowing
void cal_zero_current(void);             // call with the converter off and no battery current

#endif
