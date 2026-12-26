// ADC sampling driven by the PWM block interrupt, delivered as one averaged frame at a time.
#ifndef ADC_H
#define ADC_H

#include <stdint.h>

typedef struct {
    uint16_t vout;               // sum of N_VOUT samples
    uint16_t iout;               // sum of N_IOUT samples
    uint16_t vin;                // sum of N_VIN samples
} AdcFrame;

extern volatile uint16_t adc_ocp_raw;   // single-sample over-current trip level (0..1023)

void adc_init(void);
void adc_isr_step(uint8_t slot);        // called from the block interrupt only
uint8_t adc_get_frame(AdcFrame *f);     // 1 if a new frame has arrived since the last call

#endif
