#include "uart.h"
#include "regs.h"
#include "safety.h"

void uart_init(void) {
    PD_DDR |= (1 << 5);          // PD5 TX push-pull
    PD_CR1 |= (1 << 5);
    PD_DDR &= ~(1 << 6);         // PD6 RX input with pull-up
    PD_CR1 |= (1 << 6);
    UART1_CR1 = 0x00;
    UART1_CR3 = 0x00;
    UART1_BRR2 = 0x03;           // 16 MHz / 9600 = 1667 = 0x0683 (BRR2 first)
    UART1_BRR1 = 0x68;
    UART1_CR2 = 0x0C;            // transmitter and receiver on
}

void uart_putc(char c) {
#ifdef HOST_TEST
    host_tx((uint8_t)c);
#else
    while (!(UART1_SR & 0x80)) safety_kick();
    UART1_DR = (uint8_t)c;
#endif
}

void uart_puts(const char *s) {
    while (*s) uart_putc(*s++);
}

void uart_u32(uint32_t v) {
    static const uint32_t p10[9] = { 100000000UL, 10000000UL, 1000000UL, 100000UL, 10000UL, 1000UL, 100UL, 10UL, 1UL };
    uint8_t i, d;
    uint8_t started = 0;
    for (i = 0; i < 9; i++) {
        d = 0;
        while (v >= p10[i]) { v -= p10[i]; d++; }
        if (d || started || i == 8) { uart_putc('0' + d); started = 1; }
    }
}

void uart_i32(int32_t v) {
    if (v < 0) { uart_putc('-'); v = -v; }
    uart_u32((uint32_t)v);
}

void uart_fixed(uint16_t v, uint8_t dec) {
    static const uint16_t sc[4] = { 1, 10, 100, 1000 };
    uint16_t s = sc[dec];
    uint16_t ip = v / s;
    uint16_t fp = v - ip * s;
    uart_u32(ip);
    if (!dec) return;
    uart_putc('.');
    while (s > 10 && fp < s / 10) { uart_putc('0'); s /= 10; }       // leading zeros of the fraction
    uart_u32(fp);
}

int16_t rx_byte(void) {
#ifdef HOST_TEST
    return host_rx();
#else
    uint8_t sr = UART1_SR;
    if (sr & 0x20) return UART1_DR;
    if (sr & 0x08) (void)UART1_DR;               // clear an overrun
    return -1;
#endif
}
