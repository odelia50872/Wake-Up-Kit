// clock_alarm.cpp - Time of day, alarm schedule, sunrise light and buzzer patterns.
#include "clock_alarm.h"
#include "display.h"
#include "fill_control.h"
#include "parse_utils.h"

uint32_t secondsOfDay = 0;

static unsigned long lastTickMs = 0;
static unsigned long lastBeepToggleMs = 0;

// Quick-test alarm: ALARM_AFTER_START_MIN minutes after the current time (rounded up to a
// whole minute). Used at start-up and again after a TIME command, until the user sets an
// alarm with the ALARM command - from then on the user's alarm is kept.
static bool isTestAlarm = false;

// ---------------- Clock ----------------
unsigned long clock_hours()   { return (unsigned long)(secondsOfDay / 3600UL); }
unsigned long clock_minutes() { return (unsigned long)((secondsOfDay / 60UL) % 60UL); }
unsigned long clock_seconds() { return (unsigned long)(secondsOfDay % 60UL); }

// __TIME__ is the compile time as text "HH:MM:SS" - the compiler takes it from the computer
static uint32_t compileTimeSec() {
  const char* compileTime = __TIME__;
  return (uint32_t)parseTwoDigits(compileTime) * 3600UL +
         (uint32_t)parseTwoDigits(compileTime + 3) * 60UL +
         (uint32_t)parseTwoDigits(compileTime + 6);
}

static uint32_t alarmTimeOfDaySec() {
  return (uint32_t)settings.alarmHour * 3600UL + (uint32_t)settings.alarmMinute * 60UL;
}

static void setTestAlarmFromNow() {
  uint32_t alarmAtSec = secondsOfDay + (uint32_t)ALARM_AFTER_START_MIN * 60UL;
  alarmAtSec = ((alarmAtSec + 59UL) / 60UL) * 60UL % 86400UL;   // round up to a whole minute
  settings.alarmHour    = (uint8_t)(alarmAtSec / 3600UL);
  settings.alarmMinute  = (uint8_t)((alarmAtSec / 60UL) % 60UL);
  settings.alarmEnabled = 1;                    // not saved to EEPROM - test only
  isTestAlarm = true;
  char logMsg[40];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("ALARM set for test: %02u:%02u"),
             settings.alarmHour, settings.alarmMinute);
  logLine(logMsg);
}

void clock_init() {
  if (START_FROM_COMPILE_TIME) {
    secondsOfDay = (compileTimeSec() + UPLOAD_DELAY_SEC) % 86400UL;
    logLine(F("TIME taken from the computer (compile time)"));
    if (ALARM_AFTER_START_MIN > 0) setTestAlarmFromNow();   // quick test: alarm a few minutes from now
  } else {
    secondsOfDay = DEMO_START_SEC;
    logLine(F("TIME demo start 06:58:30"));
  }
  lastTickMs = millis();
}

void clock_setTime(uint32_t newSecondsOfDay) {
  secondsOfDay = newSecondsOfDay;
  logLine(F("OK time set"));
  if (isTestAlarm) setTestAlarmFromNow();       // keep the test alarm a few minutes ahead
}

// Starts the sunrise or the alarm when the clock reaches their time
static void checkAlarmSchedule() {
  if (!settings.alarmEnabled) return;
  uint32_t alarmTimeSec = alarmTimeOfDaySec();
  uint32_t sunriseStartSec = (alarmTimeSec + 86400UL - SUNRISE_SEC) % 86400UL;
  if (state == ST_CLOCK && secondsOfDay == sunriseStartSec) enterState(ST_SUNRISE);
  else if ((state == ST_CLOCK || state == ST_SUNRISE) && secondsOfDay == alarmTimeSec) enterState(ST_ALARM);
}

static void onSecondTick() {
  secondsOfDay = (secondsOfDay + 1) % 86400UL;
  checkAlarmSchedule();
}

void clock_service(unsigned long now) {
  while (now - lastTickMs >= 1000UL) {          // catches up if a loop pass was slow
    lastTickMs += 1000UL;
    onSecondTick();
  }
}

// ---------------- Alarm settings ----------------
void alarm_setUserAlarm(uint8_t hour, uint8_t minute) {
  settings.alarmHour = hour;
  settings.alarmMinute = minute;
  settings.alarmEnabled = 1;
  isTestAlarm = false;                          // the user's own alarm - TIME no longer moves it
  markSettingsChanged();
}

void alarm_disable() {
  settings.alarmEnabled = 0;
  isTestAlarm = false;
  markSettingsChanged();
}

void alarm_stopAndFill(unsigned long pressStartMs, unsigned long now) {
  char logMsg[48];
  unsigned long latency = now - (pressStartMs + BTN_LONG_PRESS_MS);
  snprintf_P(logMsg, sizeof(logMsg), PSTR("EVT alarm stopped (latency %lu ms)"), latency);
  logLine(logMsg);
  showMessage("Good morning!");
  startFill(PREP_FILL);                         // wake-up station: pour water after waking
}

// ---------------- Per-state work ----------------
void alarm_onEnterAlarm() {
  setWakeLight(255);                            // same colour, full brightness
  hal_buzzerOn(BEEP_FREQ_HZ);
  statusFlags |= FLAG_BEEP_ON;
}

void alarm_serviceRinging(unsigned long now) {
  beep_service(now, BEEP_FREQ_HZ, BEEP_ON_MS, BEEP_OFF_MS);
  if (now - stateEnterMs > ALARM_MAX_MS) {
    logLine(F("EVT alarm timed out"));
    enterState(ST_CLOCK);
  }
}

void alarm_serviceSnooze(unsigned long now) {
  if (now - stateEnterMs >= SNOOZE_SEC * 1000UL) enterState(ST_ALARM);
}

void sunrise_update(unsigned long now) {
  unsigned long sunriseDurationMs = SUNRISE_SEC * 1000UL;
  unsigned long elapsedMs = now - stateEnterMs;
  if (elapsedMs > sunriseDurationMs) elapsedMs = sunriseDurationMs;
  unsigned long progressPerMille = (elapsedMs * 1000UL) / sunriseDurationMs;   // 0..1000
  // The eye is more sensitive at low light, so brightness follows progress squared:
  // it starts very gently and speeds up later, which looks like an even, smooth rise.
  uint8_t brightness = (uint8_t)((progressPerMille * progressPerMille * 255UL) / 1000000UL);
  setWakeLight(brightness);
}

// ---------------- Light and buzzer ----------------
// Same white at every brightness: all three channels are scaled by the same factor
void setWakeLight(uint8_t brightness) {
  uint8_t red   = (uint8_t)(((uint16_t)LIGHT_RED_MAX   * brightness) / 255U);
  uint8_t green = (uint8_t)(((uint16_t)LIGHT_GREEN_MAX * brightness) / 255U);
  uint8_t blue  = (uint8_t)(((uint16_t)LIGHT_BLUE_MAX  * brightness) / 255U);
  hal_lightSet(red, green, blue);
}

void beep_stop(unsigned long now) {
  hal_buzzerOff();
  statusFlags &= ~FLAG_BEEP_ON;
  lastBeepToggleMs = now;
}

void beep_service(unsigned long now, unsigned int freqHz, unsigned long beepOnMs, unsigned long beepOffMs) {
  unsigned long phaseDurationMs = (statusFlags & FLAG_BEEP_ON) ? beepOnMs : beepOffMs;
  if (now - lastBeepToggleMs < phaseDurationMs) return;
  lastBeepToggleMs = now;
  statusFlags ^= FLAG_BEEP_ON;                  // toggle bit
  if (statusFlags & FLAG_BEEP_ON) hal_buzzerOn(freqHz); else hal_buzzerOff();
}
