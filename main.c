#pragma config FOSC = HS
#pragma config WDTE = OFF
#pragma config PWRTE = ON
#pragma config BOREN = ON
#pragma config LVP = OFF
#pragma config CPD = OFF
#pragma config WRT = OFF
#pragma config CP = OFF

#include <xc.h>
#include "config.h"
#include "lcd.h"
#include "rtc.h"
#include "eeprom.h"

/* EEPROM STORAGE FOR 32 RECORDS */
#define NEXT_SLOT_ADDR  0
#define COUNT_ADDR      1
#define MAGIC_ADDR      2

#define RECORD_BASE     3
#define MAX_RECORDS     32
#define RECORD_SIZE     6
#define STORAGE_MAGIC   0xD2

#define PASSWORD_TIMEOUT_TICKS 15U
#define MENU_TIMEOUT_TICKS     25U
#define LOG_TIMEOUT_TICKS      255U
#define LOCKOUT_TICKS          4500U

/* ADC FUNCTIONS */

unsigned int read_adc(void)
{
    GO_nDONE = 1;
    while(GO_nDONE);
    return ((unsigned int)ADRESH << 8) | ADRESL;
}

void adc_init(void)
{
    ADCON0 = 0x81;
    ADCON1 = 0x8E;
    TRISAbits.TRISA0 = 1;
}

/* LCD FUNCTIONS */

void lcd_date(unsigned char day,
              unsigned char month,
              unsigned char year)
{
    lcd_dat('0' + day / 10);
    lcd_dat('0' + day % 10);
    lcd_dat('/');
    lcd_dat('0' + month / 10);
    lcd_dat('0' + month % 10);
    lcd_dat('/');
    lcd_dat('2');
    lcd_dat('0');
    lcd_dat('0' + year / 10);
    lcd_dat('0' + year % 10);
}

void lcd_time(unsigned char hour,
              unsigned char minute,
              unsigned char second)
{
    lcd_dat('0' + hour / 10);
    lcd_dat('0' + hour % 10);
    lcd_dat(':');
    lcd_dat('0' + minute / 10);
    lcd_dat('0' + minute % 10);
    lcd_dat(':');
    lcd_dat('0' + second / 10);
    lcd_dat('0' + second % 10);
}

void lcd_speed(unsigned int speed)
{
    if(speed > 999U)
        speed = 999U;

    lcd_dat('0' + (unsigned char)(speed / 100U));
    lcd_dat('0' + (unsigned char)((speed / 10U) % 10U));
    lcd_dat('0' + (unsigned char)(speed % 10U));
}

void lcd_two_digits(unsigned char number)
{
    lcd_dat('0' + number / 10U);
    lcd_dat('0' + number % 10U);
}

void display_gear(unsigned char gear)
{
    lcd_cmd(0x80);

    if(gear == 0)
        lcd_str("GEAR: REVERSE   ");
    else if(gear == 1)
        lcd_str("GEAR: NEUTRAL   ");
    else
    {
        lcd_str("GEAR: ");
        lcd_dat('0' + gear - 1);
        lcd_str("         ");
    }
}

/* PACKING AND UNPACKING RECORD DATA */

/*
 * Day       = 5 bits
 * Month     = 4 bits
 * Year      = 7 bits
 * Hour      = 5 bits
 * Minute    = 6 bits
 * Second    = 6 bits
 * Speed     = 8 bits
 * Gear      = 3 bits
 *
 * Total = 44 bits = 6 bytes
 */

void put_bits(unsigned char *data,
              unsigned char *position,
              unsigned char value,
              unsigned char width)
{
    unsigned char i;

    for(i = 0; i < width; i++)
    {
        if(value & (1U << i))
        {
            data[*position / 8U] |=
                (1U << (*position % 8U));
        }

        (*position)++;
    }
}

unsigned char get_bits(unsigned char *data,
                       unsigned char *position,
                       unsigned char width)
{
    unsigned char i;
    unsigned char value = 0;

    for(i = 0; i < width; i++)
    {
        if(data[*position / 8U] &
           (1U << (*position % 8U)))
        {
            value |= (1U << i);
        }

        (*position)++;
    }

    return value;
}

void pack_record(unsigned char day,
                 unsigned char month,
                 unsigned char year,
                 unsigned char hour,
                 unsigned char minute,
                 unsigned char second,
                 unsigned char speed,
                 unsigned char gear,
                 unsigned char *data)
{
    unsigned char position = 0;
    unsigned char i;

    for(i = 0; i < RECORD_SIZE; i++)
        data[i] = 0;

    if(day > 31) day = 1;
    if(month > 12) month = 1;
    if(year > 99) year = 0;
    if(hour > 23) hour = 0;
    if(minute > 59) minute = 0;
    if(second > 59) second = 0;
    if(gear > 5) gear = 1;

    put_bits(data, &position, day, 5);
    put_bits(data, &position, month, 4);
    put_bits(data, &position, year, 7);
    put_bits(data, &position, hour, 5);
    put_bits(data, &position, minute, 6);
    put_bits(data, &position, second, 6);
    put_bits(data, &position, speed, 8);
    put_bits(data, &position, gear, 3);
}

void unpack_record(unsigned char *data,
                   unsigned char *day,
                   unsigned char *month,
                   unsigned char *year,
                   unsigned char *hour,
                   unsigned char *minute,
                   unsigned char *second,
                   unsigned char *speed,
                   unsigned char *gear)
{
    unsigned char position = 0;

    *day = get_bits(data, &position, 5);
    *month = get_bits(data, &position, 4);
    *year = get_bits(data, &position, 7);
    *hour = get_bits(data, &position, 5);
    *minute = get_bits(data, &position, 6);
    *second = get_bits(data, &position, 6);
    *speed = get_bits(data, &position, 8);
    *gear = get_bits(data, &position, 3);
}

/* INITIALIZE EEPROM STORAGE */

void init_accident_storage(unsigned char *next_slot,
                           unsigned char *record_count)
{
    unsigned char next;
    unsigned char count;

    if(eeprom_read(MAGIC_ADDR) != STORAGE_MAGIC)
    {
        eeprom_write(NEXT_SLOT_ADDR, 0);
        eeprom_write(COUNT_ADDR, 0);
        eeprom_write(MAGIC_ADDR, STORAGE_MAGIC);
    }

    next = eeprom_read(NEXT_SLOT_ADDR);
    count = eeprom_read(COUNT_ADDR);

    if(next >= MAX_RECORDS || count > MAX_RECORDS)
    {
        next = 0;
        count = 0;

        eeprom_write(NEXT_SLOT_ADDR, 0);
        eeprom_write(COUNT_ADDR, 0);
        eeprom_write(MAGIC_ADDR, STORAGE_MAGIC);
    }

    *next_slot = next;
    *record_count = count;
}

/* SAVE ACCIDENT RECORD */

void save_accident(unsigned char day,
                   unsigned char month,
                   unsigned char year,
                   unsigned char hour,
                   unsigned char minute,
                   unsigned char second,
                   unsigned int speed,
                   unsigned char gear,
                   unsigned char *next_slot,
                   unsigned char *record_count)
{
    unsigned char slot;
    unsigned char address;
    unsigned char data[RECORD_SIZE];
    unsigned char i;

    slot = *next_slot;

    if(slot >= MAX_RECORDS)
        slot = 0;

    if(speed > 255U)
        speed = 255U;

    pack_record(day, month, year,
                hour, minute, second,
                (unsigned char)speed, gear, data);

    address = RECORD_BASE + (slot * RECORD_SIZE);

    for(i = 0; i < RECORD_SIZE; i++)
    {
        eeprom_write(address + i, data[i]);
    }

    *next_slot = (slot + 1U) % MAX_RECORDS;

    if(*record_count < MAX_RECORDS)
        (*record_count)++;

    eeprom_write(NEXT_SLOT_ADDR, *next_slot);
    eeprom_write(COUNT_ADDR, *record_count);
}

/* READ ACCIDENT RECORD */

unsigned char read_accident(unsigned char slot,
                            unsigned char *day,
                            unsigned char *month,
                            unsigned char *year,
                            unsigned char *hour,
                            unsigned char *minute,
                            unsigned char *second,
                            unsigned char *speed,
                            unsigned char *gear)
{
    unsigned char address;
    unsigned char data[RECORD_SIZE];
    unsigned char i;

    if(slot >= MAX_RECORDS)
        return 0;

    address = RECORD_BASE + (slot * RECORD_SIZE);

    for(i = 0; i < RECORD_SIZE; i++)
    {
        data[i] = eeprom_read(address + i);
    }

    unpack_record(data,
                  day, month, year,
                  hour, minute, second,
                  speed, gear);

    return 1;
}

/* DASHBOARD DISPLAY */

void display_live(unsigned char day,
                  unsigned char month,
                  unsigned char year,
                  unsigned char hour,
                  unsigned char minute,
                  unsigned char second,
                  unsigned int speed,
                  unsigned char crash,
                  unsigned char gear)
{
    display_gear(gear);

    lcd_cmd(0xC0);
    lcd_str("DATE:");
    lcd_date(day, month, year);
    lcd_dat(' ');

    lcd_cmd(0x90);
    lcd_str("TIME:");
    lcd_time(hour, minute, second);
    lcd_str("   ");

    lcd_cmd(0xD0);
    lcd_str("SPD:");
    lcd_speed(speed);
    lcd_dat(' ');

    if(crash)
        lcd_str("CRASH!");
    else if(speed > 60U)
        lcd_str("OVERSPD");
    else
        lcd_str("NORMAL ");
}

/* RECORD DISPLAY */

void display_record(unsigned char number,
                    unsigned char total,
                    unsigned char day,
                    unsigned char month,
                    unsigned char year,
                    unsigned char hour,
                    unsigned char minute,
                    unsigned char second,
                    unsigned char speed,
                    unsigned char gear)
{
    lcd_cmd(0x80);
    lcd_str("REC ");
    lcd_two_digits(number);
    lcd_dat('/');
    lcd_two_digits(total);
    lcd_str(" CRASH ");

    lcd_cmd(0xC0);
    lcd_str("DATE:");
    lcd_date(day, month, year);
    lcd_dat(' ');

    lcd_cmd(0x90);
    lcd_str("TIME:");
    lcd_time(hour, minute, second);
    lcd_str("   ");

    lcd_cmd(0xD0);
    lcd_str("SPD:");
    lcd_speed(speed);
    lcd_str(" G:");

    if(gear == 0)
        lcd_dat('R');
    else if(gear == 1)
        lcd_dat('N');
    else
        lcd_dat('0' + gear - 1);

    lcd_str(" km/h");
}

void display_no_records(void)
{
    lcd_cmd(0x80);
    lcd_str("NO RECORDS FOUND ");

    lcd_cmd(0xC0);
    lcd_str("                ");

    lcd_cmd(0x90);
    lcd_str("                ");

    lcd_cmd(0xD0);
    lcd_str("                ");
}

/* PASSWORD DISPLAY */

void display_password(unsigned char position,
                      unsigned char digit)
{
    unsigned char i;

    lcd_cmd(0x80);
    lcd_str("ENTER PASSWORD  ");

    lcd_cmd(0xC0);
    lcd_str("CODE: ");

    for(i = 0; i < 4; i++)
    {
        if(i < position)
            lcd_dat('*');
        else if(i == position)
            lcd_dat('0' + digit);
        else
            lcd_dat('_');
    }

    lcd_str("          ");

    lcd_cmd(0x90);
    lcd_str("RB4:+  RB5:OK   ");

    lcd_cmd(0xD0);
    lcd_str("                ");
}

/* MAIN MENU */

void display_menu(unsigned char option)
{
    lcd_cmd(0x80);
    lcd_str("   MAIN MENU    ");

    lcd_cmd(0xC0);

    if(option == 0)
        lcd_str("> VIEW LOG      ");
    else
        lcd_str("  VIEW LOG      ");

    lcd_cmd(0x90);

    if(option == 1)
        lcd_str("> SET TIME      ");
    else
        lcd_str("  SET TIME      ");

    lcd_cmd(0xD0);
    lcd_str("RB4:NEXT RB5:OK ");
}

/* SET TIME DISPLAY */

void display_set_time(unsigned char hour,
                      unsigned char minute,
                      unsigned char second,
                      unsigned char field,
                      unsigned char blink_on)
{
    lcd_cmd(0x80);
    lcd_str("    SET TIME    ");

    lcd_cmd(0xC0);
    lcd_str("T:");

    if(field == 0) lcd_dat('[');
    else lcd_dat(' ');

    if(field == 0 && !blink_on) lcd_str("  ");
    else lcd_two_digits(hour);

    if(field == 0) lcd_dat(']');
    else lcd_dat(' ');

    lcd_dat(':');

    if(field == 1) lcd_dat('[');
    else lcd_dat(' ');

    if(field == 1 && !blink_on) lcd_str("  ");
    else lcd_two_digits(minute);

    if(field == 1) lcd_dat(']');
    else lcd_dat(' ');

    lcd_dat(':');

    if(field == 2) lcd_dat('[');
    else lcd_dat(' ');

    if(field == 2 && !blink_on) lcd_str("  ");
    else lcd_two_digits(second);

    if(field == 2) lcd_dat(']');
    else lcd_dat(' ');

    lcd_str("    ");

    lcd_cmd(0x90);
    lcd_str("RB4:+ RB3:NEXT  ");

    lcd_cmd(0xD0);
    lcd_str("RB5:SAVE RB2:ESC");
}

/* MAIN PROGRAM */

void main(void)
{
    unsigned char day, month, year;
    unsigned char hour, minute, second;

    unsigned char saved_day, saved_month, saved_year;
    unsigned char saved_hour, saved_minute, saved_second;
    unsigned char saved_speed, saved_gear;

    unsigned char rb0_previous = 1;
    unsigned char rb1_previous = 1;
    unsigned char rb2_previous = 1;
    unsigned char rb3_previous = 1;
    unsigned char rb4_previous = 1;
    unsigned char rb5_previous = 1;

    unsigned char crash = 0;
    unsigned char crash_display_timer = 0;

    unsigned char gear = 1;

    unsigned char next_slot = 0;
    unsigned char record_count = 0;

    unsigned char browse_offset = 0;
    unsigned char record_view_active = 0;
    unsigned char selected_slot;

    unsigned int record_timer = 0;
    unsigned int adc_value;
    unsigned int speed;

    const unsigned char password[4] = {1, 2, 3, 4};

    unsigned char entered_password[4] = {0, 0, 0, 0};
    unsigned char password_position = 0;
    unsigned char password_digit = 0;
    unsigned char password_state;

    unsigned char menu_option = 0;
    unsigned char ui_state = 0;
    unsigned char i;

    unsigned char password_attempts = 0;
    unsigned int lockout_timer = 0;

    unsigned char password_timer = 0;
    unsigned int menu_timer = 0;

    unsigned char set_field = 0;
    unsigned char edit_hour = 0;
    unsigned char edit_minute = 0;
    unsigned char edit_second = 0;

    unsigned char blink_on = 1;
    unsigned char blink_counter = 0;

    unsigned char button_rb0;
    unsigned char button_rb1;
    unsigned char button_rb2;
    unsigned char button_rb3;
    unsigned char button_rb4;
    unsigned char button_rb5;

    lcd_init();
    rtc_init();
    adc_init();

    TRISBbits.TRISB0 = 1;
    TRISBbits.TRISB1 = 1;
    TRISBbits.TRISB2 = 1;
    TRISBbits.TRISB3 = 1;
    TRISBbits.TRISB4 = 1;
    TRISBbits.TRISB5 = 1;

    init_accident_storage(&next_slot, &record_count);

    while(1)
    {
        rtc_get_date(&day, &month, &year);
        rtc_get_time(&hour, &minute, &second);

        adc_value = read_adc();
        speed = (adc_value * 200UL) / 1023UL;

        button_rb0 = (PORTBbits.RB0 == 0 && rb0_previous == 1);
        button_rb1 = (PORTBbits.RB1 == 0 && rb1_previous == 1);
        button_rb2 = (PORTBbits.RB2 == 0 && rb2_previous == 1);
        button_rb3 = (PORTBbits.RB3 == 0 && rb3_previous == 1);
        button_rb4 = (PORTBbits.RB4 == 0 && rb4_previous == 1);
        button_rb5 = (PORTBbits.RB5 == 0 && rb5_previous == 1);

        /* ACCIDENT CAPTURE */

        if(button_rb0)
        {
            __delay_ms(30);

            if(PORTBbits.RB0 == 0)
            {
                crash = 1;
                crash_display_timer = 15;

                save_accident(day, month, year,
                              hour, minute, second,
                              speed, gear,
                              &next_slot, &record_count);

                ui_state = 0;
                record_view_active = 0;
                record_timer = 0;
                browse_offset = 0;
                password_timer = 0;
                menu_timer = 0;
            }
        }

        if(lockout_timer > 0)
            lockout_timer--;

        /* GEAR CONTROLS */

        if(ui_state == 0 && !record_view_active)
        {
            if(button_rb1)
            {
                __delay_ms(30);

                if(PORTBbits.RB1 == 0 && gear < 5)
                    gear++;
            }

            if(button_rb3)
            {
                __delay_ms(30);

                if(PORTBbits.RB3 == 0 && gear > 0)
                    gear--;
            }
        }

        /* SHOW LOCKOUT MESSAGE */

        if(ui_state == 0 && lockout_timer > 0 &&
           !record_view_active && (button_rb4 || button_rb2))
        {
            lcd_cmd(0x80);
            lcd_str("ACCESS LOCKED   ");
            lcd_cmd(0xC0);
            lcd_str("WAIT 15 MINUTES ");
            __delay_ms(500);
        }

        /* OPEN PASSWORD SCREEN */

        if(ui_state == 0 && record_timer == 0 &&
           !record_view_active && lockout_timer == 0 &&
           (button_rb4 || button_rb2))
        {
            __delay_ms(30);

            if(PORTBbits.RB4 == 0 || PORTBbits.RB2 == 0)
            {
                ui_state = 1;
                password_position = 0;
                password_digit = 0;
                password_timer = PASSWORD_TIMEOUT_TICKS;

                for(i = 0; i < 4; i++)
                    entered_password[i] = 0;

                display_password(password_position, password_digit);

                button_rb4 = 0;
                button_rb2 = 0;
            }
        }

        /* PASSWORD ENTRY */

        if(ui_state == 1)
        {
            if(button_rb4)
            {
                __delay_ms(30);

                if(PORTBbits.RB4 == 0)
                {
                    password_digit = (password_digit + 1U) % 10U;
                    password_timer = PASSWORD_TIMEOUT_TICKS;

                    display_password(password_position,
                                     password_digit);
                }
            }

            if(button_rb5)
            {
                __delay_ms(30);

                if(PORTBbits.RB5 == 0)
                {
                    entered_password[password_position] = password_digit;

                    password_position++;
                    password_digit = 0;
                    password_timer = PASSWORD_TIMEOUT_TICKS;

                    if(password_position >= 4)
                    {
                        password_state = 1;

                        for(i = 0; i < 4; i++)
                        {
                            if(entered_password[i] != password[i])
                                password_state = 0;
                        }

                        if(password_state)
                        {
                            password_attempts = 0;
                            ui_state = 2;
                            menu_option = 0;
                            menu_timer = MENU_TIMEOUT_TICKS;

                            display_menu(menu_option);
                            button_rb5 = 0;
                        }
                        else
                        {
                            password_attempts++;

                            lcd_cmd(0x80);
                            lcd_str(" WRONG PASSWORD ");

                            lcd_cmd(0xC0);
                            lcd_str(" TRY AGAIN       ");

                            __delay_ms(1000);

                            if(password_attempts >= 3)
                            {
                                lockout_timer = LOCKOUT_TICKS;
                                password_attempts = 0;

                                lcd_cmd(0x80);
                                lcd_str("ACCESS LOCKED   ");

                                lcd_cmd(0xC0);
                                lcd_str("WAIT 15 MINUTES ");

                                __delay_ms(1000);
                            }

                            ui_state = 0;
                        }
                    }
                    else
                    {
                        display_password(password_position,
                                         password_digit);
                    }
                }
            }

            if(password_timer > 0)
                password_timer--;

            if(password_timer == 0 && ui_state == 1)
            {
                ui_state = 0;

                lcd_cmd(0x80);
                lcd_str("TIMEOUT         ");

                lcd_cmd(0xC0);
                lcd_str("                ");

                __delay_ms(300);
            }
        }

        /* MAIN MENU */

        if(ui_state == 2)
        {
            if(button_rb4)
            {
                __delay_ms(30);

                if(PORTBbits.RB4 == 0)
                {
                    menu_option = (menu_option + 1U) % 2U;
                    menu_timer = MENU_TIMEOUT_TICKS;

                    display_menu(menu_option);
                }
            }

            if(button_rb5)
            {
                __delay_ms(30);

                if(PORTBbits.RB5 == 0)
                {
                    menu_timer = MENU_TIMEOUT_TICKS;

                    if(menu_option == 0)
                    {
                        ui_state = 0;
                        browse_offset = 0;
                        record_view_active = 1;
                        record_timer = LOG_TIMEOUT_TICKS;

                        button_rb5 = 0;
                    }
                    else
                    {
                        rtc_get_time(&edit_hour,
                                     &edit_minute,
                                     &edit_second);

                        set_field = 0;
                        ui_state = 3;
                        menu_timer = MENU_TIMEOUT_TICKS;
                        blink_on = 1;
                        blink_counter = 0;

                        button_rb5 = 0;

                        display_set_time(edit_hour,
                                         edit_minute,
                                         edit_second,
                                         set_field,
                                         blink_on);
                    }
                }
            }

            if(menu_timer > 0)
                menu_timer--;

            if(menu_timer == 0 && ui_state == 2)
                ui_state = 0;
        }

        /* SET TIME */

        if(ui_state == 3)
        {
            if(button_rb4)
            {
                __delay_ms(30);

                if(PORTBbits.RB4 == 0)
                {
                    if(set_field == 0)
                        edit_hour = (edit_hour + 1U) % 24U;
                    else if(set_field == 1)
                        edit_minute = (edit_minute + 1U) % 60U;
                    else
                        edit_second = (edit_second + 1U) % 60U;

                    menu_timer = MENU_TIMEOUT_TICKS;
                    blink_on = 1;
                    blink_counter = 0;

                    display_set_time(edit_hour,
                                     edit_minute,
                                     edit_second,
                                     set_field,
                                     blink_on);
                }
            }

            if(button_rb3)
            {
                __delay_ms(30);

                if(PORTBbits.RB3 == 0)
                {
                    set_field = (set_field + 1U) % 3U;
                    menu_timer = MENU_TIMEOUT_TICKS;
                    blink_on = 1;
                    blink_counter = 0;

                    display_set_time(edit_hour,
                                     edit_minute,
                                     edit_second,
                                     set_field,
                                     blink_on);
                }
            }

            if(button_rb5)
            {
                __delay_ms(30);

                if(PORTBbits.RB5 == 0)
                {
                    rtc_set_time(edit_hour,
                                 edit_minute,
                                 edit_second);

                    ui_state = 0;
                    record_view_active = 0;
                    record_timer = 0;

                    lcd_cmd(0x80);
                    lcd_str("TIME UPDATED    ");

                    lcd_cmd(0xC0);
                    lcd_str("                ");

                    __delay_ms(700);
                }
            }

            if(button_rb2)
            {
                __delay_ms(30);

                if(PORTBbits.RB2 == 0)
                    ui_state = 0;
            }

            if(menu_timer > 0)
                menu_timer--;

            if(menu_timer == 0 && ui_state == 3)
                ui_state = 0;
        }

        /* BROWSE RECORDS USING RB2 */

        if(ui_state == 0 && record_view_active && button_rb2)
        {
            __delay_ms(30);

            if(PORTBbits.RB2 == 0)
            {
                if(record_count > 0)
                {
                    browse_offset++;

                    if(browse_offset >= record_count)
                        browse_offset = 0;
                }

                record_timer = LOG_TIMEOUT_TICKS;
            }
        }

        /* BLINK SELECTED TIME FIELD */

        if(ui_state == 3)
        {
            blink_counter++;

            if(blink_counter >= 2U)
            {
                blink_counter = 0;
                blink_on = !blink_on;

                display_set_time(edit_hour,
                                 edit_minute,
                                 edit_second,
                                 set_field,
                                 blink_on);
            }
        }

        /* UPDATE PREVIOUS BUTTON STATES */

        rb0_previous = PORTBbits.RB0;
        rb1_previous = PORTBbits.RB1;
        rb2_previous = PORTBbits.RB2;
        rb3_previous = PORTBbits.RB3;
        rb4_previous = PORTBbits.RB4;
        rb5_previous = PORTBbits.RB5;

        /* DISPLAY RECORDS */

        if(ui_state == 0 && record_view_active)
        {
            if(record_count == 0)
            {
                display_no_records();
            }
            else
            {
                selected_slot =
                    (next_slot + MAX_RECORDS - 1U - browse_offset)
                    % MAX_RECORDS;

                if(read_accident(selected_slot,
                                 &saved_day,
                                 &saved_month,
                                 &saved_year,
                                 &saved_hour,
                                 &saved_minute,
                                 &saved_second,
                                 &saved_speed,
                                 &saved_gear))
                {
                    display_record(browse_offset + 1U,
                                   record_count,
                                   saved_day,
                                   saved_month,
                                   saved_year,
                                   saved_hour,
                                   saved_minute,
                                   saved_second,
                                   saved_speed,
                                   saved_gear);
                }
                else
                {
                    display_no_records();
                }
            }

            if(record_timer > 0)
                record_timer--;

            if(record_timer == 0)
            {
                record_view_active = 0;
                browse_offset = 0;
            }
        }
        else if(ui_state == 0)
        {
            display_live(day, month, year,
                         hour, minute, second,
                         speed, crash, gear);
        }

        /* CRASH DISPLAY TIMER */

        if(crash_display_timer > 0)
        {
            crash_display_timer--;

            if(crash_display_timer == 0)
                crash = 0;
        }

        __delay_ms(200);
    }
}