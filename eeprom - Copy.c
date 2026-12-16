
#include <xc.h>
#include "config.h"
#include "eeprom.h"

void eeprom_write(unsigned char address, unsigned char data)
{
    unsigned char gie_status;

    EEADR = address;
    EEDATA = data;

    EECON1bits.EEPGD = 0;
    EECON1bits.WREN = 1;

    // Temporarily disable global interrupts
    gie_status = INTCONbits.GIE;
    INTCONbits.GIE = 0;

    // Required EEPROM write sequence
    EECON2 = 0x55;
    EECON2 = 0xAA;

    EECON1bits.WR = 1;

    // Wait until writing is complete
    while(EECON1bits.WR);

    EECON1bits.WREN = 0;

    // Restore previous interrupt setting
    INTCONbits.GIE = gie_status;
}

unsigned char eeprom_read(unsigned char address)
{
    EEADR = address;

    EECON1bits.EEPGD = 0;

    EECON1bits.RD = 1;

    return EEDATA;
}
