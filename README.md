Car Black Box Using PIC16F877A

Description

The Car Black Box is an embedded system developed using the PIC16F877A microcontroller and Embedded C. It monitors vehicle parameters such as speed, gear position, date and time. In case of an accident, the system records important vehicle information in EEPROM for future reference.

Features

Real-time vehicle speed monitoring using ADC.

Gear position monitoring.

Date and time display using RTC.

LCD-based dashboard.

Overspeed detection and indication.

Accident detection using a crash switch.

Automatic accident data recording in internal EEPROM.

Stores accident details including date, time, speed and gear position.

Password-protected menu access.

View previously stored accident records.

Set date and time through the menu.

Password lockout after repeated incorrect attempts.

Hardware Used

PIC16F877A Microcontroller

16x4 LCD Display

Potentiometer for speed input

Push Buttons / Switches

RTC Module

Internal EEPROM

Software and Tools

Embedded C

MPLAB X IDE

MPLAB XC8 Compiler

PICSimLab Simulator

PICGenios Board

Microcontroller Peripherals Used

ADC

GPIO

Internal EEPROM

Timers / Delays

LCD Interfacing

Working Principle

The system continuously monitors vehicle speed and gear position. It displays the vehicle information along with date and time on the LCD. When a crash condition is detected, the system saves the accident details in EEPROM. The user can access the password-protected menu to view stored accident records and set the date and time.

Applications

Vehicle monitoring systems

Accident data recording

Automotive embedded systems
