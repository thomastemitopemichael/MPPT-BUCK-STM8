#include "eeprom.h"
#include "regs.h"
#include "safety.h"

uint8_t ee_read(uint8_t off) {
    return REG8(EE_BASE + off);
}

void ee_write(uint8_t off, uint8_t v) {
    volatile uint8_t *p = &REG8(EE_BASE + off);
    uint16_t t;
    if (*p == v) return;                         // spare the EEPROM
    safety_kick();                               // a write takes a few ms
    FLASH_DUKR = 0xAE;                           // unlock data EEPROM
    FLASH_DUKR = 0x56;
    t = 0xFFFF;
    while (!(FLASH_IAPSR & 0x08) && --t) { }     // DUL
    *p = v;
    t = 0xFFFF;
    while (!(FLASH_IAPSR & 0x04) && --t) { }     // EOP
    FLASH_IAPSR &= ~0x08;                        // lock again
}

uint16_t ee_read16(uint8_t off) {
    return ((uint16_t)ee_read(off + 1) << 8) | ee_read(off);
}

void ee_write16(uint8_t off, uint16_t v) {
    ee_write(off, v & 0xFF);
    ee_write(off + 1, v >> 8);
}
