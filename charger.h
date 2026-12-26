// Charger state machine: start-up conditions, MPPT with voltage and current limiting,
// absorption / float stages, retries after faults.
#ifndef CHARGER_H
#define CHARGER_H

#include <stdint.h>

#define CH_IDLE  0               // converter off, waiting for good conditions
#define CH_BULK  1               // tracking the maximum power point, limited by imax / vabs
#define CH_ABS   2               // holding the absorption voltage
#define CH_FLOAT 3               // holding the float voltage
#define CH_FAULT 4               // stopped after a fault

extern uint8_t ch_state;
extern uint8_t ch_limit;         // 0 = not limited, 'V' = voltage limit, 'I' = current limit

void charger_init(void);
void charger_step(void);                     // once per measurement frame
void charger_restart(void);                  // after a setting changed: restart with the new values
void charger_clear_faults(void);
uint8_t charger_faults(void);                // fault bits seen since the last clear
uint8_t charger_latched(void);
void charger_manual(uint8_t on);             // fixed duty instead of tracking (the limits stay active)
void charger_manual_duty_permille(uint16_t permille);
uint8_t charger_is_manual(void);
const char *charger_state_name(void);

#endif
