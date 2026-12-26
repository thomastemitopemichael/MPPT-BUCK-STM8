// STM8S003F3 register addresses used by the MPPT controller.
#ifndef REGS_H
#define REGS_H

#include <stdint.h>

#ifdef HOST_TEST
// Test build on a PC: registers live in an array; UART, clock and ADC are replaced by hooks.
extern uint8_t host_regs[65536];
extern void host_tx(uint8_t b);
extern int host_rx(void);
extern uint16_t host_us(void);
extern uint16_t host_adc(uint8_t channel);
#define REG8(a) (*(volatile uint8_t *)(host_regs + (a)))
#define irq_off() ((void)0)
#define irq_on()  ((void)0)
#else
#define REG8(a) (*(volatile uint8_t *)(a))
#define irq_off() __asm__("sim")
#define irq_on()  __asm__("rim")
#endif

#define CLK_CKDIVR REG8(0x50C6)

#define PC_ODR  REG8(0x500A)
#define PC_IDR  REG8(0x500B)
#define PC_DDR  REG8(0x500C)
#define PC_CR1  REG8(0x500D)
#define PC_CR2  REG8(0x500E)
#define PD_ODR  REG8(0x500F)
#define PD_IDR  REG8(0x5010)
#define PD_DDR  REG8(0x5011)
#define PD_CR1  REG8(0x5012)
#define PD_CR2  REG8(0x5013)

#define FLASH_IAPSR REG8(0x505F)
#define FLASH_DUKR  REG8(0x5064)

#define IWDG_KR    REG8(0x50E0)
#define IWDG_PR    REG8(0x50E1)
#define IWDG_RLR   REG8(0x50E2)

#define UART1_SR   REG8(0x5230)
#define UART1_DR   REG8(0x5231)
#define UART1_BRR1 REG8(0x5232)
#define UART1_BRR2 REG8(0x5233)
#define UART1_CR1  REG8(0x5234)
#define UART1_CR2  REG8(0x5235)
#define UART1_CR3  REG8(0x5236)

#define TIM1_CR1   REG8(0x5250)
#define TIM1_IER   REG8(0x5254)
#define TIM1_SR1   REG8(0x5255)
#define TIM1_EGR   REG8(0x5257)
#define TIM1_CCMR1 REG8(0x5258)
#define TIM1_CCER1 REG8(0x525C)
#define TIM1_PSCRH REG8(0x5260)
#define TIM1_PSCRL REG8(0x5261)
#define TIM1_ARRH  REG8(0x5262)
#define TIM1_ARRL  REG8(0x5263)
#define TIM1_RCR   REG8(0x5264)
#define TIM1_CCR1H REG8(0x5265)
#define TIM1_CCR1L REG8(0x5266)
#define TIM1_BKR   REG8(0x526D)

#define TIM2_CR1   REG8(0x5300)
#define TIM2_EGR   REG8(0x5306)
#define TIM2_CNTRH REG8(0x530C)
#define TIM2_CNTRL REG8(0x530D)
#define TIM2_PSCR  REG8(0x530E)
#define TIM2_ARRH  REG8(0x530F)
#define TIM2_ARRL  REG8(0x5310)

#define ADC_CSR    REG8(0x5400)
#define ADC_CR1    REG8(0x5401)
#define ADC_CR2    REG8(0x5402)
#define ADC_DRH    REG8(0x5404)
#define ADC_DRL    REG8(0x5405)
#define ADC_TDRL   REG8(0x5407)

#endif
