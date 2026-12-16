
#ifndef LCD_H
#define LCD_H

#define LENA PORTEbits.RE1
#define LDAT PORTEbits.RE2
#define LPORT PORTD

#define L_ON  0x0F
#define L_OFF 0x08
#define L_CLR 0x01
#define L_L1  0x80
#define L_L2  0xC0
#define L_CFG 0x38

void lcd_init(void);
void lcd_cmd(unsigned char val);
void lcd_dat(unsigned char val);
void lcd_str(const char *str);

#endif
