#include "timebase.h"
#include "regs.h"

static uint16_t ms;
static uint16_t secs;
static uint16_t ms_in_sec;
static uint16_t last_us;
static uint32_t us_acc;

void time_init(void) {
    TIM2_PSCR = 4;               // 16 MHz / 16 = 1 MHz
    TIM2_ARRH = 0xFF;
    TIM2_ARRL = 0xFF;
    TIM2_EGR = 0x01;             // load the prescaler
    TIM2_CR1 = 0x01;
}

uint16_t now_us(void) {
#ifdef HOST_TEST
    return host_us();
#else
    uint8_t hi = TIM2_CNTRH;     // read the high byte first
    uint8_t lo = TIM2_CNTRL;
    return ((uint16_t)hi << 8) | lo;
#endif
}

// Must run at least every 65 ms so no wrap of the microsecond counter is missed.
void tick(void) {
    uint16_t t = now_us();
    us_acc += (uint16_t)(t - last_us);
    last_us = t;
    while (us_acc >= 1000) {
        us_acc -= 1000;
        ms++;
        if (++ms_in_sec == 1000) { ms_in_sec = 0; secs++; }
    }
}

uint16_t now_ms(void) { tick(); return ms; }
uint16_t now_secs(void) { tick(); return secs; }
