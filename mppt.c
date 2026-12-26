#include "mppt.h"
#include "config.h"
#include "sense.h"
#include "settings.h"

#define MPPT_PMIN 1000           // below this (about 1 W) there is no power to learn from: keep climbing

static uint16_t d_req;
static int8_t dir = 1;
static uint16_t step, step_max;
static uint32_t p_acc;
static uint8_t p_n;
static uint32_t p_prev;
static uint8_t first = 1;
static uint8_t down_run;         // consecutive steps in which the power fell

static uint16_t clampd(int32_t d) {
    if (d < DUTY_MIN) return DUTY_MIN;
    if (d > DUTY_MAX) return DUTY_MAX;
    return (uint16_t)d;
}

#if USE_SWEEP
#define SW_SETTLE_FRAMES 20      // wait after each sweep step
#define SW_AVG_FRAMES    8       // then average the power over this many frames

static uint8_t sw_on;
static uint16_t sw_d, sw_best_d, sw_step;
static uint32_t sw_best_p, sw_acc;
static uint8_t sw_settle, sw_n;
#endif

void mppt_reset(uint16_t duty) {
    d_req = clampd(duty);
    dir = 1;
    first = 1;
    down_run = 0;
    p_acc = 0;
    p_n = 0;
#if USE_SWEEP
    sw_on = 0;
#endif
    step_max = SCALE1024((uint32_t)cfg.mppt_step * 4096 / 1000 + 1);
    step = SCALE1024((uint32_t)cfg.mppt_step * 1024 / 1000 + 1);
    if (step > step_max) step = step_max;
}

uint16_t mppt_duty(void) { return d_req; }

void mppt_clamp(uint16_t m) {
    if (d_req > m) d_req = m;
}

#if USE_SWEEP
uint8_t mppt_sweeping(void) { return sw_on; }

void mppt_start_sweep(uint16_t from) {
    sw_on = 1;
    sw_d = clampd(from);
    sw_best_d = sw_d;
    sw_best_p = 0;
    sw_acc = 0;
    sw_n = 0;
    sw_settle = SW_SETTLE_FRAMES;
    sw_step = SCALE1024(8);
    d_req = sw_d;
}

static void sweep_frame(uint8_t limited, uint16_t max_up) {
    uint32_t p;
    if (sw_settle) { sw_settle--; return; }
    sw_acc += meas.pwr;
    if (++sw_n < SW_AVG_FRAMES) return;
    p = sw_acc / SW_AVG_FRAMES;
    sw_acc = 0;
    sw_n = 0;
    if (p > sw_best_p) { sw_best_p = p; sw_best_d = sw_d; }
    if (limited || !max_up || sw_d >= DUTY_MAX || (sw_d > sw_best_d && p * 8 < sw_best_p)) {
        sw_on = 0;                        // done: go to the best point and carry on tracking from there
        d_req = sw_best_d;
        p_prev = sw_best_p;
        first = 1;
        p_acc = 0;
        p_n = 0;
        dir = 1;
        return;
    }
    sw_d = clampd((int32_t)sw_d + (sw_step < max_up ? sw_step : max_up));
    d_req = sw_d;
    sw_settle = SW_SETTLE_FRAMES;
}
#endif

void mppt_frame(uint8_t limited, uint16_t max_up) {
    uint32_t p, diff;
    uint8_t flipped = 0, big;
    uint16_t s;

#if USE_SWEEP
    if (sw_on) { sweep_frame(limited, max_up); return; }
#endif
    if (limited) { p_acc = 0; p_n = 0; first = 1; return; }

    p_acc += meas.pwr;
    if (++p_n < (1 << MPPT_FRAMES_LOG2)) return;
    p = p_acc >> MPPT_FRAMES_LOG2;
    p_acc = 0;
    p_n = 0;

    if (first) {
        first = 0;
    } else {
        uint32_t thr = (p_prev >> 10) + 2;               // ignore changes below 0.1 %
        diff = (p > p_prev) ? p - p_prev : p_prev - p;
        big = diff > (p_prev >> 4);                      // more than 6 %: something changed fast
        if (p < p_prev) { if (down_run < 255) down_run++; } else down_run = 0;
        if (p < MPPT_PMIN) {
            dir = 1;                                     // no power yet (below the conduction point): climb
        } else if (p + thr < p_prev || down_run >= 6) {  // clearly lower, or six small drops in a row
            dir = -dir;
            flipped = 1;
            down_run = 0;
        }
        if (big) { step = step * 2; if (step > step_max) step = step_max; }
        else if (flipped && step > 1) step >>= 1;
    }
    p_prev = p;
    s = step;
    if (d_req >= DUTY_MAX) dir = -1;                     // never sit on a duty limit
    else if (d_req <= DUTY_MIN) dir = 1;
    if (dir > 0) {
        if (s > max_up) s = max_up;                      // do not step into a limit
        if (!s) first = 1;                               // holding: compare afresh next time
        d_req = clampd((int32_t)d_req + s);
    } else {
        d_req = clampd((int32_t)d_req - s);
    }
}
