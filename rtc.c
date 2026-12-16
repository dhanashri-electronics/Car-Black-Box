
#include <xc.h>
#include "config.h"
#include "rtc.h"

#define RTC_WRITE 0xD0
#define RTC_READ  0xD1

unsigned char dec_to_bcd(unsigned char value)
{
    return ((value / 10) << 4) | (value % 10);
}

unsigned char bcd_to_dec(unsigned char value)
{
    return ((value >> 4) * 10) + (value & 0x0F);
}

void i2c_wait(void)
{
    while((SSPCON2 & 0x1F) || SSPSTATbits.R_W);
}

void i2c_start(void)
{
    i2c_wait();
    SSPCON2bits.SEN = 1;
    while(SSPCON2bits.SEN);
}

void i2c_stop(void)
{
    i2c_wait();
    SSPCON2bits.PEN = 1;
    while(SSPCON2bits.PEN);
}

void i2c_restart(void)
{
    i2c_wait();
    SSPCON2bits.RSEN = 1;
    while(SSPCON2bits.RSEN);
}

void i2c_write(unsigned char data)
{
    i2c_wait();
    SSPBUF = data;

    while(SSPSTATbits.BF);

    i2c_wait();
}

unsigned char i2c_read(void)
{
    unsigned char data;

    i2c_wait();

    SSPCON2bits.RCEN = 1;

    while(!SSPSTATbits.BF);

    data = SSPBUF;

    i2c_wait();

    return data;
}

void i2c_ack(void)
{
    SSPCON2bits.ACKDT = 0;
    SSPCON2bits.ACKEN = 1;

    while(SSPCON2bits.ACKEN);
}

void i2c_nack(void)
{
    SSPCON2bits.ACKDT = 1;
    SSPCON2bits.ACKEN = 1;

    while(SSPCON2bits.ACKEN);
}

void rtc_init(void)
{
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;

    SSPSTAT = 0x80;
    SSPCON = 0x28;
    SSPCON2 = 0x00;
    SSPADD = 19;
}

void rtc_set_time(unsigned char hour,
                  unsigned char minute,
                  unsigned char second)
{
    i2c_start();

    i2c_write(RTC_WRITE);
    i2c_write(0x00);

    i2c_write(dec_to_bcd(second));
    i2c_write(dec_to_bcd(minute));
    i2c_write(dec_to_bcd(hour));

    i2c_stop();
}

void rtc_get_time(unsigned char *hour,
                  unsigned char *minute,
                  unsigned char *second)
{
    i2c_start();

    i2c_write(RTC_WRITE);
    i2c_write(0x00);

    i2c_restart();

    i2c_write(RTC_READ);

    *second = bcd_to_dec(i2c_read() & 0x7F);
    i2c_ack();

    *minute = bcd_to_dec(i2c_read() & 0x7F);
    i2c_ack();

    *hour = bcd_to_dec(i2c_read() & 0x3F);
    i2c_nack();

    i2c_stop();
}

void rtc_set_date(unsigned char day,
                  unsigned char month,
                  unsigned char year)
{
    i2c_start();

    i2c_write(RTC_WRITE);
    i2c_write(0x03);

    i2c_write(0x01);
    i2c_write(dec_to_bcd(day));
    i2c_write(dec_to_bcd(month));
    i2c_write(dec_to_bcd(year));

    i2c_stop();
}

void rtc_get_date(unsigned char *day,
                  unsigned char *month,
                  unsigned char *year)
{
    i2c_start();

    i2c_write(RTC_WRITE);
    i2c_write(0x04);

    i2c_restart();

    i2c_write(RTC_READ);

    *day = bcd_to_dec(i2c_read() & 0x3F);
    i2c_ack();

    *month = bcd_to_dec(i2c_read() & 0x1F);
    i2c_ack();

    *year = bcd_to_dec(i2c_read());
    i2c_nack();

    i2c_stop();
}
