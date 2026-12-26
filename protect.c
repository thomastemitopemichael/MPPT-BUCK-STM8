#include "protect.h"
#include "adc.h"
#include "pwm.h"
#include "sense.h"
#include "settings.h"

#define OVP_MARGIN_MV 1500

static uint8_t ovp_count;

// The interrupt cuts the PWM when a single current reading exceeds 1.3 x imax + 1 A.
void protect_update_limits(void) {
    uint32_t ma = (uint32_t)cfg.imax * 13 / 10 + 1000;
    uint32_t a16 = cfg.izero + ((ma << 12) / cfg.gi);
    uint32_t raw = (a16 >> 4) + 2;
    if (raw > 1020) raw = 1020;
    adc_ocp_raw = (uint16_t)raw;
}

uint8_t protect_check(void) {
    uint8_t f = pwm_take_faults();
    if (pwm_is_on() && meas.vout > cfg.vabs + OVP_MARGIN_MV) {
        if (++ovp_count >= 3) { f |= FAULT_OVP; ovp_count = 0; }
    } else {
        ovp_count = 0;
    }
    return f;
}
