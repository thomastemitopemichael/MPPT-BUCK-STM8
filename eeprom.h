// Data EEPROM access (128 bytes at 0x4000).
#ifndef EEPROM_H
#define EEPROM_H

#include <stdint.h>

#define EE_BASE 0x4000

uint8_t ee_read(uint8_t off);
void ee_write(uint8_t off, uint8_t v);           // skips the write if the value is unchanged
uint16_t ee_read16(uint8_t off);
void ee_write16(uint8_t off, uint16_t v);

#endif
