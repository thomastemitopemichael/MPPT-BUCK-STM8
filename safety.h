// Watchdogs: the hardware watchdog and the PWM's own dead-man timer.
#ifndef SAFETY_H
#define SAFETY_H

void safety_init(void);          // start the independent watchdog (about 0.5 s)
void safety_kick(void);          // must run at least every 100 ms, otherwise the PWM is cut

#endif
