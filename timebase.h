// Clock from TIM2: 1 microsecond ticks, plus millisecond and second counters.
#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

void time_init(void);
uint16_t now_us(void);           // free-running microsecond counter, wraps every 65.5 ms
uint16_t now_ms(void);           // milliseconds, wraps every 65.5 s
uint16_t now_secs(void);         // seconds, wraps every 18 hours
void tick(void);                 // keeps the counters up to date (the functions above call it)

#endif
