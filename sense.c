#include "sense.h"
#include "config.h"
#include "settings.h"

Meas meas;

// slow averages of the raw readings (1/16 ADC step), used for calibration
static uint16_t fil_vo, fil_i, fil_vin;
static uint8_t fil_ready;

static void filt(uint16_t *f, uint16_t raw) {
    if (!fil_ready) *f = raw;
    else *f += (int16_t)(raw - *f) >> 4;
}

static uint16_t volts(uint16_t avg16, uint16_t gain, int16_t off) {
    int32_t t = (int32_t)(((uint32_t)avg16 * gain) >> 12) - off;
    if (t < 0) return 0;
    if (t > 65535L) return 65535;
    return (uint16_t)t;
}

void sense_update(const AdcFrame *f) {
    uint16_t avo = f->vout * (16 / N_VOUT);        // averages in 1/16 ADC steps
    uint16_t ai = f->iout * (16 / N_IOUT);
    uint16_t avin = f->vin * (16 / N_VIN);
    int32_t t;

    filt(&fil_vo, avo);
    filt(&fil_i, ai);
    filt(&fil_vin, avin);
    fil_ready = 1;

    meas.vout = volts(avo, cfg.gv, cfg.voff);
    meas.vin = volts(avin, cfg.gvin, cfg.vinoff);

    t = (((int32_t)ai - cfg.izero) * (int32_t)cfg.gi) >> 12;
    if (t > 30000L) t = 30000L;
    if (t < -30000L) t = -30000L;
    meas.iout = (int16_t)t;

    meas.pwr = (meas.iout > 0) ? (((uint32_t)meas.vout * (uint16_t)meas.iout) >> 10) : 0;
}

// new gain = old gain x wanted / shown
static uint8_t cal_gain(uint16_t *gain, uint32_t shown, uint32_t wanted) {
    if (shown < 400 || wanted < 400) return 0;
    *gain = (uint16_t)(((uint32_t)*gain * wanted) / shown);
    return 1;
}

uint8_t cal_vout(uint16_t actual_mv) {
    return cal_gain(&cfg.gv, ((uint32_t)fil_vo * cfg.gv) >> 12, (int32_t)actual_mv + cfg.voff);
}

uint8_t cal_vin(uint16_t actual_mv) {
    return cal_gain(&cfg.gvin, ((uint32_t)fil_vin * cfg.gvin) >> 12, (int32_t)actual_mv + cfg.vinoff);
}

uint8_t cal_iout(uint16_t actual_ma) {
    int32_t d = (int32_t)fil_i - cfg.izero;
    if (d < 400) return 0;                           // needs at least about 0.5 A flowing
    return cal_gain(&cfg.gi, ((uint32_t)d * cfg.gi) >> 12, actual_ma);
}

void cal_zero_current(void) {
    cfg.izero = fil_i;
}
