// clock_alarm.h - Time of day, alarm schedule, sunrise light and buzzer patterns.
#pragma once
#include "app.h"

extern uint32_t secondsOfDay;                 // 0..86399

// Clock
void clock_init();                            // start time (compile time or demo) + test alarm
void clock_service(unsigned long now);        // advances the clock once per second
void clock_setTime(uint32_t newSecondsOfDay); // TIME command
unsigned long clock_hours();
unsigned long clock_minutes();
unsigned long clock_seconds();

// Alarm settings
void alarm_setUserAlarm(uint8_t hour, uint8_t minute);   // ALARM HH:MM
void alarm_disable();                                     // ALARM OFF
void alarm_stopAndFill(unsigned long pressStartMs, unsigned long now);

// Per-state work
void alarm_onEnterAlarm();
void alarm_serviceRinging(unsigned long now);   // ST_ALARM
void alarm_serviceSnooze(unsigned long now);    // ST_SNOOZE
void sunrise_update(unsigned long now);         // ST_SUNRISE

// Light and buzzer
void setWakeLight(uint8_t brightness);          // 0 = off, 255 = full
void beep_stop(unsigned long now);
void beep_service(unsigned long now, unsigned int freqHz, unsigned long beepOnMs, unsigned long beepOffMs);
