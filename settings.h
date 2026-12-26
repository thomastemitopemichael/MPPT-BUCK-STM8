// All settings and calibration values, kept in the data EEPROM as one block.
#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdint.h>

#define FL_ENABLE 0x01           // the charger may run

typedef struct {
    uint16_t vabs;               // absorption (constant voltage) target, mV
    uint16_t vfloat;             // float target, mV
    uint16_t imax;               // charge current limit, mA
    uint16_t vinmin;             // lowest input voltage to run at, mV
    uint16_t vbatmin;            // below this no battery is assumed, mV
    uint16_t tail;               // absorption ends when the current falls below this, mA
    uint16_t absmin;             // absorption time limit, minutes
    uint8_t flags;
    uint8_t sweep_min;           // minutes between global MPP sweeps, 0 = never
    uint8_t mppt_step;           // nominal MPPT step, per mille of duty
    uint8_t tele_s;              // seconds between telemetry lines, 0 = off
    uint16_t gv, gi, gvin;       // gains (unit per 1/16 ADC step, times 4096)
    uint16_t izero;              // current amp reading at zero current, 1/16 ADC steps
    int16_t voff, vinoff;        // voltage offsets, mV
} Settings;

extern Settings cfg;

void settings_load(void);        // loads from the EEPROM, writing defaults on the first start
void settings_save(void);        // writes every field that changed
void settings_defaults(void);    // factory settings (keeps nothing)

#endif
