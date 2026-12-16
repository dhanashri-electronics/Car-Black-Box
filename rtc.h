
#ifndef RTC_H
#define RTC_H

void rtc_init(void);

void rtc_set_time(unsigned char hour,
                  unsigned char minute,
                  unsigned char second);

void rtc_get_time(unsigned char *hour,
                  unsigned char *minute,
                  unsigned char *second);

void rtc_set_date(unsigned char day,
                  unsigned char month,
                  unsigned char year);

void rtc_get_date(unsigned char *day,
                  unsigned char *month,
                  unsigned char *year);

#endif
