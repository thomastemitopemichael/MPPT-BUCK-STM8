#include "safety.h"
#include "pwm.h"
#include "regs.h"

void safety_init(void) {
    IWDG_KR = 0xCC;              // start
    IWDG_KR = 0x55;              // unlock the registers
    IWDG_PR = 0x06;              // divide by 256
    IWDG_RLR = 0xFF;             // 256 * 256 / 128 kHz = about 0.5 s
    IWDG_KR = 0xAA;
}

void safety_kick(void) {
    pwm_heartbeat();
    IWDG_KR = 0xAA;
}
