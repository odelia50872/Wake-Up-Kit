// app.cpp - Shared data, logging, settings persistence and the state machine transitions.
#include "app.h"
#include "clock_alarm.h"
#include "fill_control.h"

// ---------------- Shared data ----------------
State         state = ST_CLOCK;
Fault         fault = FAULT_NONE;
Settings      settings;
uint8_t       statusFlags = 0;
unsigned long stateEnterMs = 0;
unsigned long maxLoopDurationUs = 0;

static unsigned long settingsChangedMs = 0;

static const char* const STATE_NAMES[] = {
  "CLOCK", "SUNRISE", "ALARM", "SNOOZE", "FILL_PREP", "FILLING", "FAULT"
};
static const char* const FAULT_NAMES[] = { "none", "timeout", "sensor", "cup removed" };

const char* stateName(State stateValue) { return STATE_NAMES[stateValue]; }
const char* faultName(Fault faultValue) { return FAULT_NAMES[faultValue]; }

// ---------------- Logging ----------------
void logLine(const char* text) { Serial.println(text); }
void logLine(const __FlashStringHelper* text) { Serial.println(text); }

// ---------------- Settings persistence ----------------
void markSettingsChanged() {
  statusFlags |= FLAG_SETTINGS_DIRTY;
  settingsChangedMs = millis();
}

// Save to EEPROM only after the settings are stable (limits EEPROM wear)
void saveSettingsIfStable(unsigned long now) {
  if (!(statusFlags & FLAG_SETTINGS_DIRTY)) return;
  if (now - settingsChangedMs < POT_SAVE_DELAY_MS) return;
  hal_settingsSave(&settings);
  statusFlags &= ~FLAG_SETTINGS_DIRTY;
  logLine(F("SETTINGS saved to EEPROM"));
}

// ---------------- State machine ----------------
static void logTransition(State nextState) {
  char logMsg[64];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("STATE %s -> %s"), stateName(state), stateName(nextState));
  logLine(logMsg);
}

static void putOutputsInSafeState() {
  valveClose();                                 // bottle upright first
  hal_sonarStop();
  hal_lightSet(0, 0, 0);
}

static void onEnterFault() {
  putOutputsInSafeState();
  char logMsg[64];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("FAULT %s - long press or RESET to recover"), faultName(fault));
  logLine(logMsg);
}

// What each state does once, at the moment it starts
static void runEntryActions(State nextState) {
  switch (nextState) {
    case ST_CLOCK:     putOutputsInSafeState();           break;
    case ST_SUNRISE:                                      break;   // light is updated continuously
    case ST_ALARM:     alarm_onEnterAlarm();              break;
    case ST_SNOOZE:    setWakeLight(SNOOZE_BRIGHTNESS);   break;   // same colour, dimmed
    case ST_FILL_PREP: fill_onEnterPrep();                break;
    case ST_FILLING:   fill_onEnterFilling();             break;
    case ST_FAULT:     onEnterFault();                    break;
  }
}

void enterState(State nextState) {
  logTransition(nextState);
  state = nextState;
  stateEnterMs = millis();
  beep_stop(stateEnterMs);
  runEntryActions(nextState);
}

void raiseFault(Fault faultType) {
  fault = faultType;
  enterState(ST_FAULT);
}

void clearFault(const __FlashStringHelper* reason) {
  fault = FAULT_NONE;
  logLine(reason);
  enterState(ST_CLOCK);
}
