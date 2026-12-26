#include "app.h"
#include "adc.h"
#include "charger.h"
#include "commands.h"
#include "led.h"
#include "mppt.h"
#include "protect.h"
#include "pwm.h"
#include "regs.h"
#include "safety.h"
#include "sense.h"
#include "settings.h"
#include "timebase.h"
#include "uart.h"

static uint8_t warm;

void app_setup(void) {
    CLK_CKDIVR = 0x00;                           // 16 MHz
    time_init();
    uart_init();
    led_init();
    settings_load();
    protect_update_limits();
    adc_init();
    pwm_init();                                  // output stays off until the charger decides otherwise
    charger_init();
    safety_init();
    irq_on();
    uart_puts("\r\nMPPT BUCK - type HELP\r\n");
}

static const uint16_t *led_pattern(void) {
    switch (ch_state) {
        case CH_BULK: return pat_bulk;
        case CH_ABS: return pat_abs;
        case CH_FLOAT: return pat_float;
        case CH_FAULT: return pat_fault;
        default: return pat_idle;
    }
}

void app_loop(void) {
    AdcFrame f;
    safety_kick();
    if (adc_get_frame(&f)) {
        if (warm < 4) {
            warm++;                              // the first frames are incomplete
        } else {
            sense_update(&f);
            charger_step();
        }
    }
    led_mode(led_pattern());
    led_task();
    commands_task();
    telemetry_task();
}
