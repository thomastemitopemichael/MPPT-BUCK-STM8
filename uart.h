// UART1 at 9600 baud: text output without printf, and byte input.
#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);
void uart_u32(uint32_t v);                   // decimal
void uart_i32(int32_t v);                    // decimal with sign
void uart_fixed(uint16_t v, uint8_t dec);    // v / 10^dec with dec decimals, for example 14400,3 -> 14.400
int16_t rx_byte(void);                       // next received byte, or -1

#endif
