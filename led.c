#include "led.h"
#include "regs.h"
#include "timebase.h"

const uint16_t pat_idle[]  = { 60, 2940, 0 };
const uint16_t pat_bulk[]  = { 100, 100, 0 };
const uint16_t pat_abs[]   = { 400, 100, 0 };
const uint16_t pat_float[] = { 60, 940, 0 };
const uint16_t pat_fault[] = { 120, 150, 120, 150, 120, 1200, 0 };

static const uint16_t *pat = pat_idle;
static uint8_t idx;
static uint16_t last;

static void led_write(uint8_t on) {
    if (on) PD_ODR |= (1 << 4); else PD_ODR &= ~(1 << 4);
}

void led_init(void) {
    PD_DDR |= (1 << 4);
    PD_CR1 |= (1 << 4);
    PD_CR2 &= ~(1 << 4);
    led_write(1);
}

void led_mode(const uint16_t *p) {
    if (p == pat) return;
    pat = p;
    idx = 0;
    last = now_ms();
    led_write(1);
}

void led_task(void) {
    uint16_t t = now_ms();
    if ((uint16_t)(t - last) >= pat[idx]) {
        last = t;
        idx++;
        if (pat[idx] == 0) idx = 0;
        led_write(!(idx & 1));
    }
}
