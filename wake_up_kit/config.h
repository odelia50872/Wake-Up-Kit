// config.h - Hardware pins and system constants (Wake-up Station)
// All hardware-related numbers live here, so the logic never uses "magic numbers".
#pragma once
#include <Arduino.h>

// ---------------- Pins (Arduino UNO / Freenove Control Board) ----------------
// PWM pins on UNO: 3,5,6,9,10,11.
//  - Servo library uses Timer1  -> no PWM on 9,10
//  - tone() uses Timer2         -> no PWM on 3,11
//  => 5 and 6 are free PWM pins. Pin 11 shares Timer2 with tone(): its PWM works
//     whenever the buzzer is silent (sunrise, snooze). During the alarm the light is at
//     full brightness, which is a plain HIGH/LOW and needs no timer - so no conflict.
const uint8_t PIN_ECHO        = 2;   // HC-SR04 ECHO  (INT0 - external interrupt)
const uint8_t PIN_BTN_ALARM   = 3;   // Alarm button  (INT1 - external interrupt)
const uint8_t PIN_BTN_FILL    = 4;   // "Fill now" button (polled + debounce)
const uint8_t PIN_LED_RED     = 5;   // RGB LED red   (PWM)
const uint8_t PIN_LED_GREEN   = 6;   // RGB LED green (PWM)
const uint8_t PIN_TRIG        = 7;   // HC-SR04 TRIG
const uint8_t PIN_BUZZER      = 8;   // Passive buzzer (tone)
const uint8_t PIN_SERVO       = 9;   // Servo signal (tilts the bottle)
const uint8_t PIN_LED_BLUE    = 11;  // RGB LED blue  (PWM, Timer2 - see note above)
const uint8_t PIN_POT         = A0;  // Potentiometer - fill height (ADC)

// RGB LED type. Freenove-style common ANODE: the long leg goes to 5V and a colour
// lights when its pin is LOW. Set to false for a common CATHODE LED (long leg to GND).
const bool RGB_COMMON_ANODE   = true;
// LCD 1602 I2C: SDA = A4, SCL = A5 (fixed by hardware)
const uint8_t LCD_I2C_ADDR    = 0x27; // If the kit LCD stays blank, try 0x3F

// Direct register access used inside the ISRs (HAL <-> register example).
// Pin 2 = PORTD bit 2, pin 3 = PORTD bit 3. Reading PIND is faster than digitalRead().
#define ECHO_PIN_REG   PIND
#define ECHO_PIN_MASK  _BV(PD2)
#define BTN_PIN_REG    PIND
#define BTN_PIN_MASK   _BV(PD3)

// ---------------- Timing (ms) ----------------
const unsigned long LCD_PERIOD_MS        = 500;   // display refresh: 2 times per second
const unsigned long SONAR_PERIOD_MS      = 60;    // HC-SR04 needs >= 60 ms between pings
const unsigned long SONAR_ECHO_TIMEOUT_US= 25000; // ~4 m; longer = no echo
const unsigned long BTN_DEBOUNCE_MS      = 30;
const unsigned long BTN_LONG_PRESS_MS    = 1500;  // long press = stop alarm / clear fault
const unsigned long BEEP_ON_MS           = 400;
const unsigned long BEEP_OFF_MS          = 400;
const unsigned int  BEEP_FREQ_HZ         = 2000;
const unsigned int  FAULT_BEEP_FREQ_HZ   = 600;
const unsigned long FAULT_BEEP_ON_MS     = 200;   // short warning beep...
const unsigned long FAULT_BEEP_OFF_MS    = 1800;  // ...every 2 seconds while in FAULT
const unsigned long STATUS_FILL_REPORT_MS= 1000;  // UART level report while filling
const unsigned long MESSAGE_SHOW_MS      = 3000;  // how long a short LCD message stays

// Wake-up light: ONE fixed colour (white), only the brightness changes.
// White = red + green + blue together. The three values below set the exact shade:
// if the white looks greenish, lower LIGHT_GREEN_MAX; if bluish, lower LIGHT_BLUE_MAX.
const uint8_t LIGHT_RED_MAX     = 255;  // red   level at full brightness
const uint8_t LIGHT_GREEN_MAX   = 255;  // green level at full brightness
const uint8_t LIGHT_BLUE_MAX    = 255;  // blue  level at full brightness
const uint8_t SNOOZE_BRIGHTNESS = 60;   // 0..255 - soft light while snoozing

// Clock start time.
//  true  = start from the computer's time at the moment of compiling (__TIME__).
//          The clock is right after upload; after a reset send TIME HH:MM:SS
//          (or run sync_time.ps1) to set it again.
//  false = demo start at 06:58:30, so the 07:00 alarm comes 90 s after power-up.
const bool     START_FROM_COMPILE_TIME = true;
const uint32_t UPLOAD_DELAY_SEC        = 0;   // add a few seconds if the clock is behind after upload
const uint32_t DEMO_START_SEC          = 6UL * 3600UL + 58UL * 60UL + 30UL;   // 06:58:30
// Quick test: when the clock starts from the computer's time, set the alarm this many
// minutes ahead (rounded up to a whole minute, so it rings 2-3 minutes after start).
// 0 = keep the alarm saved in EEPROM / set with the ALARM command.
const uint8_t  ALARM_AFTER_START_MIN   = 2;

// Demo values - for real use set SUNRISE_SEC to 20*60 and SNOOZE_SEC to 5*60
const uint32_t SUNRISE_SEC       = 60;    // light ramps up during the last 60 s before alarm
const uint32_t SNOOZE_SEC        = 30;
const unsigned long ALARM_MAX_MS = 5UL * 60UL * 1000UL; // alarm stops by itself after 5 min

// ---------------- Water filling ----------------
const uint8_t  SERVO_UPRIGHT_DEG    = 0;    // bottle standing (no pouring)
const uint8_t  SERVO_POUR_DEG       = 110;  // bottle tilted (pouring) - tune on the real model
const unsigned long SERVO_STEP_MS   = 20;   // tilt slowly: 1 degree every 20 ms
const uint16_t SONAR_MIN_VALID_MM   = 20;   // HC-SR04 cannot measure closer than ~2 cm
const uint16_t SONAR_MAX_VALID_MM   = 4000;
const uint16_t MIN_SAFE_DIST_MM     = 40;   // absolute ceiling: water never closer than this to the sensor
const uint16_t CUP_MIN_MM           = 5;    // reading must be this much shorter than base => cup present (calibrate!)
const uint16_t STOP_MARGIN_MM       = 3;    // stop a bit early - water keeps flowing while the bottle returns
const unsigned long FILL_TIMEOUT_MS = 20000;// no target after 20 s => fault (bottle empty / sensor problem)
const uint8_t  SONAR_MAX_MISSES     = 5;    // consecutive pings with no echo => sensor fault
const uint8_t  PREP_SAMPLES         = 5;    // readings taken before filling (calibrate empty bottom)

const uint16_t FILL_HEIGHT_DEFAULT_MM = 50; // safe default for most cups
const uint16_t FILL_HEIGHT_MIN_MM     = 20;
const uint16_t FILL_HEIGHT_MAX_MM     = 120;
const uint16_t BASE_DIST_DEFAULT_MM   = 200;// sensor -> table without a cup (use CAL command)
const int      POT_MOVE_THRESHOLD     = 40; // ADC counts; ignore small noise
const unsigned long POT_SAVE_DELAY_MS = 3000; // save to EEPROM after the knob is still for 3 s

// ---------------- Buffers (fixed sizes - no malloc) ----------------
const uint8_t MEDIAN_WINDOW = 5;   // ultrasonic median filter
const uint8_t CMD_BUF_SIZE  = 24;  // longest UART command (incl. '\0')
