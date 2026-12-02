// display.cpp - LCD content. Line 1: time and alarm. Line 2: state or a short message.
#include "display.h"
#include "clock_alarm.h"
#include "fill_control.h"

static char lcdMessage[17];
static unsigned long lcdMessageUntilMs = 0;
static unsigned long lastLcdMs = 0;

void showMessage(const char* text) {
  strncpy(lcdMessage, text, sizeof(lcdMessage) - 1);
  lcdMessage[sizeof(lcdMessage) - 1] = '\0';
  lcdMessageUntilMs = millis() + MESSAGE_SHOW_MS;
}

static bool isMessageActive(unsigned long now) {
  return (long)(lcdMessageUntilMs - now) > 0;   // overflow-safe time comparison
}

// "HH:MM:SS  AHH:MM", or "A--:--" when the alarm is off
static void formatClockLine(char* lcdText, size_t size) {
  if (settings.alarmEnabled)
    snprintf_P(lcdText, size, PSTR("%02lu:%02lu:%02lu  A%02u:%02u"),
               clock_hours(), clock_minutes(), clock_seconds(), settings.alarmHour, settings.alarmMinute);
  else
    snprintf_P(lcdText, size, PSTR("%02lu:%02lu:%02lu  A--:--"),
               clock_hours(), clock_minutes(), clock_seconds());
}

static void formatStateLine(unsigned long now, char* lcdText, size_t size) {
  unsigned long inStateMs = now - stateEnterMs;
  switch (state) {
    case ST_CLOCK:     snprintf_P(lcdText, size, PSTR("Ready fill %umm"), settings.fillHeightMm); break;
    case ST_SUNRISE:   snprintf_P(lcdText, size, PSTR("Sunrise %lu%%"), (inStateMs / 10UL) / SUNRISE_SEC); break;
    case ST_ALARM:     snprintf_P(lcdText, size, PSTR("** WAKE UP! **")); break;
    case ST_SNOOZE:    snprintf_P(lcdText, size, PSTR("Snooze %lus"), SNOOZE_SEC - inStateMs / 1000UL); break;
    case ST_FILL_PREP: snprintf_P(lcdText, size, PSTR("Checking cup...")); break;
    case ST_FILLING:   snprintf_P(lcdText, size, PSTR("Fill %u/%umm"), fill_waterHeightMm(), fill_targetHeightMm()); break;
    case ST_FAULT:     snprintf_P(lcdText, size, PSTR("ERR %s"), faultName(fault)); break;
  }
}

static void updateLcd(unsigned long now) {
  char lcdText[17];
  formatClockLine(lcdText, sizeof(lcdText));
  hal_lcdLine(0, lcdText);

  if (isMessageActive(now)) { hal_lcdLine(1, lcdMessage); return; }
  formatStateLine(now, lcdText, sizeof(lcdText));
  hal_lcdLine(1, lcdText);
}

void display_service(unsigned long now) {
  if (now - lastLcdMs < LCD_PERIOD_MS) return;
  lastLcdMs = now;
  updateLcd(now);
}
