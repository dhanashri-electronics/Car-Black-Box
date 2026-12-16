
#ifndef EEPROM_H
#define EEPROM_H

void eeprom_write(unsigned char address, unsigned char data);
unsigned char eeprom_read(unsigned char address);

#endif
