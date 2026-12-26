#include "commands.h"
#include "charger.h"
#include "config.h"
#include "protect.h"
#include "pwm.h"
#include "sense.h"
#include "settings.h"
#include "timebase.h"
#include "uart.h"

static char line[28];
static uint8_t llen;
static uint16_t tele_ms, tele_n;

// ---------------------------------------------------------------- the settings table

#define K_MILLI 0                // entered in volts / amps with decimals, stored in mV / mA
#define K_U16   1
#define K_U8    2

typedef struct {
    const char *name;            // with the "="
    void *field;
    uint8_t kind;
    uint16_t lo, hi;             // allowed range, in stored units
} Item;

static const Item items[] = {
    { "VABS=",     &cfg.vabs,      K_MILLI, 5000, 30000 },
    { "VFLOAT=",   &cfg.vfloat,    K_MILLI, 5000, 30000 },
    { "IMAX=",     &cfg.imax,      K_MILLI, 100, 19000 },
    { "VINMIN=",   &cfg.vinmin,    K_MILLI, 5000, 30000 },
    { "VBATMIN=",  &cfg.vbatmin,   K_MILLI, 2000, 20000 },
    { "TAIL=",     &cfg.tail,      K_MILLI, 10, 5000 },
    { "ABSMIN=",   &cfg.absmin,    K_U16, 1, 1000 },
#if USE_SWEEP
    { "SWEEP=",    &cfg.sweep_min, K_U8, 0, 255 },
#endif
    { "MPPTSTEP=", &cfg.mppt_step, K_U8, 1, 50 },
    { "TELE=",     &cfg.tele_s,    K_U8, 0, 255 },
};
#define N_ITEMS (sizeof(items) / sizeof(items[0]))

// ---------------------------------------------------------------- parsing helpers

static char upc(char c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }

// If s starts with kw (case-insensitive, kw in capitals) returns the text after it, else 0.
static const char *starts(const char *s, const char *kw) {
    while (*kw) {
        if (upc(*s) != *kw) return 0;
        s++; kw++;
    }
    return s;
}

static uint8_t is_cmd(const char *s, const char *kw) {
    const char *r = starts(s, kw);
    return r && *r == 0;
}

static void reply(uint8_t ok) { uart_puts(ok ? "OK\r\n" : "ERR\r\n"); }

// "14.4" -> 14400, "10" -> 10000 (up to 3 decimals)
static uint8_t parse_milli(const char *s, uint32_t *out) {
    uint32_t v = 0;
    uint8_t n = 0, dec = 0, seen_dot = 0;
    for (; *s; s++) {
        if (*s == '.' && !seen_dot) {
            seen_dot = 1;
        } else if (*s >= '0' && *s <= '9') {
            if (seen_dot) { if (dec >= 3) return 0; dec++; }
            v = v * 10 + (*s - '0');
            if (v > 1000000UL) return 0;
            n++;
        } else {
            return 0;
        }
    }
    if (!n) return 0;
    while (dec < 3) { v *= 10; dec++; }
    *out = v;
    return 1;
}

static uint8_t parse_uint(const char *s, uint16_t *out) {
    uint16_t r = 0;
    uint8_t n = 0;
    for (; *s >= '0' && *s <= '9'; s++, n++) {
        if (r > 6553) return 0;
        r = r * 10 + (*s - '0');
    }
    if (!n || *s) return 0;
    *out = r;
    return 1;
}

// ---------------------------------------------------------------- status

static void print_milli(uint16_t v, const char *unit) {
    uart_fixed(v, 3);
    uart_puts(unit);
}

static void print_duty(void) {
    uart_fixed((uint16_t)(((uint32_t)pwm_get_duty() * 1000) / DUTY_FULL), 1);
    uart_putc('%');
}

static void print_status(void) {
    uint8_t i;
    uart_puts("STATE="); uart_puts(charger_state_name());
    if (ch_limit) { uart_puts(" LIMIT="); uart_putc(ch_limit); }
    if (charger_faults()) {
        uart_puts(" FAULT=0x"); uart_u32(charger_faults());
        if (charger_latched()) uart_puts(" LATCHED");
    }
    if (charger_is_manual()) uart_puts(" MANUAL");
    uart_puts("\r\nVIN="); print_milli(meas.vin, "V VOUT="); print_milli(meas.vout, "V IOUT=");
    uart_i32(meas.iout); uart_puts("mA DUTY="); print_duty();
    for (i = 0; i < N_ITEMS; i++) {
        uart_puts(i % 4 ? " " : "\r\n");
        uart_puts(items[i].name);
        if (items[i].kind == K_MILLI) uart_fixed(*(uint16_t *)items[i].field, 3);
        else if (items[i].kind == K_U16) uart_u32(*(uint16_t *)items[i].field);
        else uart_u32(*(uint8_t *)items[i].field);
    }
    uart_puts("\r\nENABLE="); uart_putc((cfg.flags & FL_ENABLE) ? '1' : '0');
    uart_puts(" IZERO="); uart_u32(cfg.izero);
    uart_puts("\r\n");
}

// ---------------------------------------------------------------- commands

static void handle_line(char *l) {
    const char *v;
    uint16_t n;
    uint32_t m;
    uint8_t i, ok;

    for (i = 0; i < N_ITEMS; i++) {                 // NAME=value settings from the table
        const Item *it = &items[i];
        if (!(v = starts(l, it->name))) continue;
        if (it->kind == K_MILLI) {
            ok = parse_milli(v, &m) && m >= it->lo && m <= it->hi;
            if (ok) *(uint16_t *)it->field = (uint16_t)m;
        } else {
            ok = parse_uint(v, &n) && n >= it->lo && n <= it->hi;
            if (ok) {
                if (it->kind == K_U16) *(uint16_t *)it->field = n;
                else *(uint8_t *)it->field = (uint8_t)n;
            }
        }
        if (ok) {
            settings_save();
            protect_update_limits();
            if (it->field != &cfg.tele_s) charger_restart();
        }
        reply(ok);
        return;
    }

    if ((v = starts(l, "ENABLE="))) {
        ok = parse_uint(v, &n) && n <= 1;
        if (ok) { cfg.flags = n ? (cfg.flags | FL_ENABLE) : (cfg.flags & ~FL_ENABLE); settings_save(); }
        reply(ok);
    } else if ((v = starts(l, "MANUAL="))) {
        ok = parse_uint(v, &n) && n <= 1;
        if (ok) charger_manual(n);
        reply(ok);
    } else if ((v = starts(l, "DUTY="))) {
        ok = parse_uint(v, &n) && n <= 1000;
        if (ok) charger_manual_duty_permille(n);
        reply(ok);
    } else if ((v = starts(l, "CALVOUT="))) {
        ok = parse_milli(v, &m) && m < 60000 && cal_vout((uint16_t)m);
        if (ok) settings_save();
        reply(ok);
    } else if ((v = starts(l, "CALVIN="))) {
        ok = parse_milli(v, &m) && m < 60000 && cal_vin((uint16_t)m);
        if (ok) settings_save();
        reply(ok);
    } else if ((v = starts(l, "CALI="))) {
        ok = parse_milli(v, &m) && m < 30000 && cal_iout((uint16_t)m);
        if (ok) { settings_save(); protect_update_limits(); charger_restart(); }
        reply(ok);
    } else if (is_cmd(l, "ZERO")) {
        ok = !pwm_is_on();
        if (ok) { cal_zero_current(); settings_save(); protect_update_limits(); }
        reply(ok);
    } else if (is_cmd(l, "CLEAR")) {
        charger_clear_faults();
        reply(1);
    } else if (is_cmd(l, "DEFAULTS")) {
        settings_defaults();
        settings_save();
        protect_update_limits();
        charger_restart();
        reply(1);
    } else if (is_cmd(l, "STATUS")) {
        print_status();
    } else if (is_cmd(l, "HELP")) {
        uart_puts("STATUS lists the settings: NAME=value changes one\r\n");
    }
}

void commands_task(void) {
    int16_t b;
    char c;
    while ((b = rx_byte()) >= 0) {
        c = (char)b;
        if (c == '\r' || c == '\n') {
            if (llen) {
                line[llen] = 0;
                llen = 0;
                handle_line(line);
            }
        } else if (llen < sizeof(line) - 1) {
            line[llen++] = c;
        } else {
            llen = 0;                            // too long: drop it
        }
    }
}

// V=14.400 I=7.350 P=105 VIN=18.400 D=62.3% BULK V
void telemetry_task(void) {
    uint16_t t;
    uint16_t i;
    if (!cfg.tele_s) return;
    t = now_ms();
    if ((uint16_t)(t - tele_ms) < 1000) return;
    tele_ms = t;
    if (++tele_n < cfg.tele_s) return;
    tele_n = 0;
    i = meas.iout > 0 ? (uint16_t)meas.iout : 0;
    uart_puts("V="); uart_fixed(meas.vout, 3);
    uart_puts(" I="); uart_fixed(i, 3);
    uart_puts(" P="); uart_u32(((uint32_t)meas.vout * i) / 1000000UL);
    uart_puts(" VIN="); uart_fixed(meas.vin, 3);
    uart_puts(" D="); print_duty();
    uart_putc(' '); uart_puts(charger_state_name());
    if (ch_limit) { uart_putc(' '); uart_putc(ch_limit); }
    uart_puts("\r\n");
}
