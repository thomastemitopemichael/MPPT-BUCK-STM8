// TIM1 PWM on PC6 (TIM1_CH1, needs the AFR0 option bit) and the block interrupt that drives
// dithering, ADC sampling and the fast protections.
#ifndef PWM_H
#define PWM_H

#include <stdint.h>

#define FAULT_OCP 0x01           // cut by the interrupt: output current over the hard limit
#define FAULT_HB  0x02           // cut by the interrupt: main loop stopped running

void pwm_init(void);             // output off, interrupt running (enable interrupts afterwards)
void pwm_enable(void);
void pwm_disable(void);
uint8_t pwm_is_on(void);
void pwm_set_duty(uint16_t units);   // in units of 1 / DUTY_FULL, limited to DUTY_MIN..DUTY_MAX
uint16_t pwm_get_duty(void);
uint8_t pwm_take_faults(void);   // faults detected inside the interrupt, cleared on read
void pwm_heartbeat(void);        // tell the interrupt that the main loop is alive

void block_isr(void);            // the TIM1 update interrupt (called from main.c)
void pwm_cutoff_isr(uint8_t fault);

#endif
