#include "pwm.h"
#include "adc.h"
#include "config.h"
#include "regs.h"

static volatile uint16_t d_units;        // requested duty
static volatile uint16_t d_base;         // timer counts
static volatile uint8_t d_frac;          // dither fraction
static volatile uint8_t out_on;
static volatile uint8_t isr_faults;
static volatile uint16_t hb;
static uint8_t slot;

#if FRAC_BITS
// bit reversed counting spreads the extra "+1" cycles evenly over the dither pattern
static const uint8_t brev4[16] = { 0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15 };
#endif

uint16_t scale1024(uint32_t x) {
    x = (x * DUTY_FULL) >> 10;
    return x ? (uint16_t)x : 1;
}

void pwm_init(void) {
    PC_DDR |= 0x40;                      // PC6 push-pull output, low
    PC_CR1 |= 0x40;
    PC_CR2 &= ~0x40;
    PC_ODR &= ~0x40;
    TIM1_PSCRH = 0;
    TIM1_PSCRL = 0;                      // 16 MHz
    TIM1_ARRH = (PWM_PERIOD - 1) >> 8;
    TIM1_ARRL = (PWM_PERIOD - 1) & 0xFF;
    TIM1_RCR = BLOCK_PERIODS - 1;        // one update interrupt per block
    TIM1_CCR1H = 0;
    TIM1_CCR1L = 0;
    TIM1_CCMR1 = 0x68;                   // PWM mode 1, preload on
    TIM1_CCER1 = 0x00;                   // output disconnected: the pin stays low
    TIM1_BKR = 0x80;                     // MOE
    TIM1_EGR = 0x01;                     // load the preloaded registers
    TIM1_SR1 = 0;
    TIM1_IER = 0x01;                     // update interrupt
    TIM1_CR1 = 0x81;                     // ARPE + counter enable
}

void pwm_enable(void) {
    out_on = 1;
    TIM1_CCER1 |= 0x01;
}

void pwm_disable(void) {
    TIM1_CCER1 &= ~0x01;
    out_on = 0;
}

uint8_t pwm_is_on(void) { return out_on; }

void pwm_set_duty(uint16_t units) {
    if (units > DUTY_MAX) units = DUTY_MAX;
    if (units < DUTY_MIN) units = DUTY_MIN;
    irq_off();
    d_units = units;
    d_base = units >> FRAC_BITS;
    d_frac = (uint8_t)(units & ((1 << FRAC_BITS) - 1));
    irq_on();
}

uint16_t pwm_get_duty(void) { return d_units; }

uint8_t pwm_take_faults(void) {
    uint8_t f;
    irq_off();
    f = isr_faults;
    isr_faults = 0;
    irq_on();
    return f;
}

void pwm_heartbeat(void) {
    irq_off();
    hb = 0;
    irq_on();
}

void pwm_cutoff_isr(uint8_t fault) {
    if (!out_on) return;                 // already off: nothing to cut, nothing to report
    TIM1_CCER1 &= ~0x01;
    out_on = 0;
    isr_faults |= fault;
}

// Runs once per block of BLOCK_PERIODS PWM cycles (64 us at 250 kHz).
void block_isr(void) {
    uint16_t c;
    TIM1_SR1 = 0;
    adc_isr_step(slot);

    c = d_base;                          // duty for the next block
#if FRAC_BITS
    if ((brev4[slot & ((1 << FRAC_BITS) - 1)] >> (4 - FRAC_BITS)) < d_frac) c++;
#endif
    TIM1_CCR1H = c >> 8;
    TIM1_CCR1L = c & 0xFF;

    slot = (slot + 1) & (FRAME_BLOCKS - 1);
    if (++hb > HB_LIMIT_BLOCKS) {        // dead-man timer
        pwm_cutoff_isr(FAULT_HB);
        hb = HB_LIMIT_BLOCKS;
    }
}
