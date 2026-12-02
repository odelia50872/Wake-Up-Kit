// inputs.cpp - User controls. What a button press means depends on the current state.
#include "inputs.h"
#include "clock_alarm.h"
#include "display.h"
#include "fill_control.h"

static int lastPotValue = -1;

// ---------------- Alarm button ----------------
static void onButtonInAlarm(ButtonEvent buttonEvent, unsigned long pressStartMs, unsigned long now) {
  if (buttonEvent == BTN_SHORT) {
    logLine(F("EVT snooze"));
    enterState(ST_SNOOZE);
  } else {
    alarm_stopAndFill(pressStartMs, now);
  }
}

static void abortFill() {
  logLine(F("EVT fill aborted by button"));
  showMessage("Fill aborted");
  enterState(ST_CLOCK);
}

static void toggleAlarmEnabled() {
  settings.alarmEnabled = !settings.alarmEnabled;
  markSettingsChanged();
  showMessage(settings.alarmEnabled ? "Alarm ON" : "Alarm OFF");
}

static void handleAlarmButton(unsigned long now) {
  unsigned long pressStartMs;
  ButtonEvent buttonEvent = hal_alarmButtonEvent(now, &pressStartMs);
  if (buttonEvent == BTN_NONE) return;
  bool isLong = (buttonEvent == BTN_LONG);

  switch (state) {
    case ST_ALARM:     onButtonInAlarm(buttonEvent, pressStartMs, now);           break;
    case ST_SNOOZE:
    case ST_SUNRISE:   if (isLong) alarm_stopAndFill(pressStartMs, now);          break;
    case ST_FILL_PREP:
    case ST_FILLING:   abortFill();                                               break;   // any press stops
    case ST_FAULT:     if (isLong) clearFault(F("EVT fault cleared"));            break;
    case ST_CLOCK:     if (isLong) toggleAlarmEnabled();                          break;
  }
}

// ---------------- Fill button ----------------
static void handleFillButton(unsigned long now) {
  if (!hal_fillButtonPressed(now) || state != ST_CLOCK) return;
  logLine(F("EVT fill button"));
  startFill(PREP_FILL);
}

// ---------------- Fill-height knob ----------------
// The default stays until the user actually turns the knob (small noise is ignored)
static void handleFillKnob() {
  int potValue = hal_potRead();
  if (lastPotValue < 0) lastPotValue = potValue;
  if (abs(potValue - lastPotValue) <= POT_MOVE_THRESHOLD) return;
  lastPotValue = potValue;
  settings.fillHeightMm = (uint16_t)map(potValue, 0, 1023, FILL_HEIGHT_MIN_MM, FILL_HEIGHT_MAX_MM);
  markSettingsChanged();
  char lcdMsg[17];
  snprintf_P(lcdMsg, sizeof(lcdMsg), PSTR("Fill h: %u mm"), settings.fillHeightMm);
  showMessage(lcdMsg);
}

void inputs_service(unsigned long now) {
  handleAlarmButton(now);
  handleFillButton(now);
  handleFillKnob();
  saveSettingsIfStable(now);
}
