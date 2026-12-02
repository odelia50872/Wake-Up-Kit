// hal.h - Hardware Abstraction Layer
// The application logic talks ONLY to these functions. To move the idea to a real
// water bar, replace the implementation (e.g. valve instead of servo) - not the logic.
#pragma once
#include <Arduino.h>

enum SonarResult : uint8_t { SONAR_NONE, SONAR_OK, SONAR_MISS };
enum ButtonEvent : uint8_t { BTN_NONE, BTN_SHORT, BTN_LONG };

struct Settings {            // saved in EEPROM
  uint8_t  magic;
  uint16_t fillHeightMm;
  uint16_t baseDistMm;
  uint8_t  alarmHour;
  uint8_t  alarmMinute;
  uint8_t  alarmEnabled;
};

void hal_init();

// Wake-up light - each colour 0 (off) .. 255 (full)
void hal_lightSet(uint8_t red, uint8_t green, uint8_t blue);

// Buzzer
void hal_buzzerOn(unsigned int freqHz);
void hal_buzzerOff();

// "Valve" - in the model a servo that tilts a bottle
void hal_valveSetAngle(uint8_t deg);

// Display (16x2)
void hal_lcdLine(uint8_t row, const char* text);

// Ultrasonic level sensor (non-blocking, echo measured by interrupt)
SonarResult hal_sonarService(unsigned long nowMs, uint16_t* distMm);
void hal_sonarStop();

// Inputs
ButtonEvent hal_alarmButtonEvent(unsigned long nowMs, unsigned long* pressStartMs);
bool hal_fillButtonPressed(unsigned long nowMs);   // true once per press
int  hal_potRead();                                  // 0..1023

// Settings (EEPROM)
bool hal_settingsLoad(Settings* settings);   // false if EEPROM empty / invalid
void hal_settingsSave(const Settings* settings);
