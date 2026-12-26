#include "charger.h"
#include "config.h"
#include "mppt.h"
#include "protect.h"
#include "pwm.h"
#include "sense.h"
#include "settings.h"
#include "timebase.h"

#define VBAND_MV     50          // no raising of the duty limit closer to the voltage target than this
#define IBAND_MA     200         // same for the current limit
#define LIMIT_UP_MS  20          // the duty limit creeps up one unit this often
#define HEADROOM_MV  1500        // Vin must be this far above Vout to start
#define MAX_RETRIES  5

typedef struct { uint8_t on; uint16_t t0; } Timer;

static void stop_run(uint16_t retry_s);

uint8_t ch_state = CH_IDLE;
uint8_t ch_limit;

static uint16_t d_limit = DUTY_MAX;
static uint16_t last_up_ms;
static uint16_t restart_at, fault_until;
static uint16_t vin_oc, abs_t0, last_sweep;
static uint8_t latched, fault_count, fault_bits;
static uint8_t manual;
static uint16_t manual_duty;
static Timer t_ok, t_lowvin, t_cv, t_tail, t_drop, t_good;

static void tm_set(Timer *t, uint8_t cond) {
    if (cond) {
        if (!t->on) { t->on = 1; t->t0 = now_secs(); }
    } else {
        t->on = 0;
    }
}

static uint16_t tm_secs(const Timer *t) {
    return t->on ? (uint16_t)(now_secs() - t->t0) : 0;
}

void charger_init(void) {
    ch_state = CH_IDLE;
    restart_at = now_secs();
}

const char *charger_state_name(void) {
    switch (ch_state) {
        case CH_BULK: return "BULK";
        case CH_ABS: return "ABS";
        case CH_FLOAT: return "FLOAT";
        case CH_FAULT: return "FAULT";
        default: return "IDLE";
    }
}

#ifdef HOST_TEST
uint16_t dbg_dlimit(void) { return d_limit; }
#endif
uint8_t charger_faults(void) { return fault_bits; }
uint8_t charger_latched(void) { return latched; }
uint8_t charger_is_manual(void) { return manual; }

void charger_manual(uint8_t on) {
    manual = on;
    if (on && manual_duty == 0) manual_duty = DUTY_MIN;
}

void charger_manual_duty_permille(uint16_t p) {
    manual_duty = (uint16_t)(((uint32_t)DUTY_FULL * p) / 1000);
}

// A setting that changes the limits was edited: stop for a moment and start again with the new values.
void charger_restart(void) {
    if (ch_state != CH_IDLE && ch_state != CH_FAULT) stop_run(3);
}

void charger_clear_faults(void) {
    fault_bits = 0;
    fault_count = 0;
    latched = 0;
    if (ch_state == CH_FAULT) { ch_state = CH_IDLE; restart_at = now_secs(); }
}

static uint8_t start_ok(void) {
    return (cfg.flags & FL_ENABLE) && !latched
        && meas.vin >= cfg.vinmin
        && meas.vin >= meas.vout + HEADROOM_MV
        && meas.vout >= cfg.vbatmin
        && meas.vout <= cfg.vabs + 300;
}

static void stop_run(uint16_t retry_s) {
    pwm_disable();
    ch_state = CH_IDLE;
    ch_limit = 0;
    restart_at = now_secs() + retry_s;
}

static void enter_fault(uint8_t bits) {
    pwm_disable();
    fault_bits |= bits;
    ch_state = CH_FAULT;
    ch_limit = 0;
    fault_until = now_secs() + 10;
    t_good.on = 0;
    if (++fault_count > MAX_RETRIES) latched = 1;
}

static void start_run(void) {
    uint16_t d0 = (uint16_t)(((uint32_t)meas.vout * 9 * DUTY_FULL) / ((uint32_t)meas.vin * 10));
    vin_oc = meas.vin;
    d_limit = DUTY_MAX;
    mppt_reset(d0);
    pwm_set_duty(d0);
    pwm_enable();
    ch_state = CH_BULK;
    last_sweep = now_secs();
    last_up_ms = now_ms();
    t_cv.on = t_tail.on = t_drop.on = t_lowvin.on = 0;
}

// Voltage and current limiters: the duty limit drops at once when a limit is exceeded and creeps
// back up slowly while both readings are well below their limits.
static void limiter(uint16_t target) {
    int16_t over_v = (int16_t)(meas.vout - target);             // both fit in 16 bits (<= 30 V, <= 30 A)
    int16_t over_i = meas.iout - (int16_t)cfg.imax;
    uint16_t now = now_ms();

    if (over_v > 0 || over_i > 0) {
        uint16_t a = over_v > 0 ? (uint16_t)over_v >> 4 : 0;     // 16 mV per 1/1024
        uint16_t b = over_i > 0 ? (uint16_t)over_i >> 8 : 0;     // 256 mA per 1/1024
        uint16_t dec = SCALE1024(1 + (a > b ? a : b));
        if (dec > DUTY_FULL / 16) dec = DUTY_FULL / 16;
        d_limit = (d_limit > DUTY_MIN + dec) ? d_limit - dec : DUTY_MIN;
        ch_limit = (a > b || (a == b && over_v > 0)) ? 'V' : 'I';
        last_up_ms = now;
    } else if (over_v < -VBAND_MV && over_i < -IBAND_MA) {
        if ((uint16_t)(now - last_up_ms) >= LIMIT_UP_MS) {
            last_up_ms = now;
            if (d_limit < DUTY_MAX) d_limit++;
        }
    }
}

// How far the duty can still rise before the voltage or current limit is reached: about half of what
// the readings suggest, to be safe, but at least one unit while there is clear room. Duty units;
// 0 = no room (hold). hold_kind says which limit is the one in the way.
static char hold_kind;

static uint16_t headroom(uint16_t target) {
    int16_t room_v = (int16_t)(target - meas.vout);
    int16_t room_i = (int16_t)cfg.imax - meas.iout;
    uint16_t uv, ui, u;
    if (room_v < 0) room_v = 0;
    if (room_i < 0) room_i = 0;
    uv = (uint16_t)room_v >> 5;                           // half of 16 mV per 1/1024 of duty
    ui = (uint16_t)room_i >> 9;                           // half of 256 mA per 1/1024 of duty
    u = (ui < uv) ? ui : uv;
    hold_kind = (ui <= uv) ? 'I' : 'V';
    if (!u && room_i >= 300 && room_v >= 40) u = 1;
    return u ? SCALE1024(u) : 0;
}

static void run_logic(void) {
    uint16_t target = (ch_state == CH_FLOAT) ? cfg.vfloat : cfg.vabs;
    uint16_t req, fin, up;
    uint8_t limited;

    if (!(cfg.flags & FL_ENABLE)) { stop_run(0); return; }
    if (meas.vout < cfg.vbatmin) { stop_run(10); return; }
    tm_set(&t_lowvin, meas.vin < cfg.vinmin || meas.vin < meas.vout + 500);
    if (tm_secs(&t_lowvin) >= 1) { stop_run(10); return; }

    limiter(target);
    req = manual ? manual_duty : mppt_duty();
    limited = d_limit < req;
    fin = limited ? d_limit : req;
    if (limited) mppt_clamp(d_limit);
    pwm_set_duty(fin);
    up = headroom(target);
    if (!limited) ch_limit = up ? 0 : hold_kind;
    if (!manual) mppt_frame(limited, up);

#if USE_SWEEP
    if (cfg.sweep_min && !manual && !limited && !mppt_sweeping()
        && (uint16_t)(now_secs() - last_sweep) >= (uint16_t)cfg.sweep_min * 60u) {
        last_sweep = now_secs();
        mppt_start_sweep((uint16_t)(((uint32_t)meas.vout * 7 * DUTY_FULL) / ((uint32_t)vin_oc * 10)));
    }
#endif

    tm_set(&t_good, 1);
    if (tm_secs(&t_good) >= 300) fault_count = 0;

    if (ch_state == CH_BULK) {
        tm_set(&t_cv, meas.vout + 100 >= cfg.vabs);
        if (tm_secs(&t_cv) >= 5) { ch_state = CH_ABS; abs_t0 = now_secs(); t_tail.on = 0; }
    } else if (ch_state == CH_ABS) {
        tm_set(&t_tail, meas.iout < (int16_t)cfg.tail);
        if (tm_secs(&t_tail) >= 60 || (uint16_t)(now_secs() - abs_t0) >= (uint16_t)cfg.absmin * 60u) {
            ch_state = CH_FLOAT;
            t_drop.on = 0;
        }
    } else {
        tm_set(&t_drop, meas.vout + 600 < cfg.vfloat);
        if (tm_secs(&t_drop) >= 30) { ch_state = CH_BULK; t_cv.on = 0; }
    }
}

void charger_step(void) {
    uint8_t f = protect_check();
    if (f && ch_state != CH_FAULT) enter_fault(f);

    if (ch_state == CH_IDLE) {
        pwm_disable();
        tm_set(&t_ok, start_ok());
        if (tm_secs(&t_ok) >= 2 && (int16_t)(now_secs() - restart_at) >= 0) start_run();
    } else if (ch_state == CH_FAULT) {
        pwm_disable();
        if (!latched && (int16_t)(now_secs() - fault_until) >= 0) {
            ch_state = CH_IDLE;
            restart_at = now_secs();
        }
    } else {
        run_logic();
    }
}
