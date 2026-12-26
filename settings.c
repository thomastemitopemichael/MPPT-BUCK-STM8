#include "settings.h"
#include "config.h"
#include "eeprom.h"

#define MAGIC 0xC4               // change this whenever the Settings structure changes

Settings cfg;

static const Settings defaults = {
    14400,                       // vabs
    13600,                       // vfloat
    10000,                       // imax
    8000,                        // vinmin
    6000,                        // vbatmin
    500,                         // tail
    120,                         // absmin
    FL_ENABLE,                   // flags
    0,                           // sweep_min
    4,                           // mppt_step
    2,                           // tele_s
    GV_DEFAULT, GI_DEFAULT, GVIN_DEFAULT, IZERO_DEFAULT,
    0, 0,                        // voff, vinoff
};

void settings_defaults(void) {
    const uint8_t *s = (const uint8_t *)&defaults;
    uint8_t *d = (uint8_t *)&cfg;
    uint8_t i;
    for (i = 0; i < sizeof(cfg); i++) d[i] = s[i];
}

void settings_save(void) {
    const uint8_t *p = (const uint8_t *)&cfg;
    uint8_t i;
    for (i = 0; i < sizeof(cfg); i++) ee_write(1 + i, p[i]);     // only changed bytes are written
    ee_write(0, MAGIC);
}

void settings_load(void) {
    uint8_t *p = (uint8_t *)&cfg;
    uint8_t i;
    if (ee_read(0) != MAGIC) {
        settings_defaults();
        settings_save();
        return;
    }
    for (i = 0; i < sizeof(cfg); i++) p[i] = ee_read(1 + i);
}
