// app.h - Shared types, shared data and core services of the Wake-up Station.
// Every module includes this file. The data itself is defined once, in app.cpp.
#pragma once
#include "config.h"
#include "hal.h"

// ---------------- States ----------------
enum State : uint8_t {
  ST_CLOCK,      // idle: shows time, waits for alarm / fill request
  ST_SUNRISE,    // light gets brighter before the alarm
  ST_ALARM,      // buzzer + full light
  ST_SNOOZE,     // alarm paused for SNOOZE_SEC
  ST_FILL_PREP,  // measuring the empty cup (or calibrating the base distance)
  ST_FILLING,    // bottle tilted, level monitored
  ST_FAULT       // safe state: bottle upright, warning beeps, waits for reset
};

enum Fault : uint8_t { FAULT_NONE, FAULT_TIMEOUT, FAULT_SENSOR, FAULT_CUP_REMOVED };

// ---------------- Status flags (bit operations) ----------------
// One byte holds several yes/no facts.
// Set: statusFlags |= X;  clear: statusFlags &= ~X;  toggle: statusFlags ^= X;  test: statusFlags & X
const uint8_t FLAG_CUP_PRESENT    = _BV(0);
const uint8_t FLAG_POURING        = _BV(1);
const uint8_t FLAG_SETTINGS_DIRTY = _BV(2);
const uint8_t FLAG_BEEP_ON        = _BV(3);

// ---------------- Shared data (static storage - no heap) ----------------
extern State         state;
extern Fault         fault;
extern Settings      settings;
extern uint8_t       statusFlags;
extern unsigned long stateEnterMs;        // millis() when the current state started
extern unsigned long maxLoopDurationUs;   // longest loop() pass, for diagnostics

// ---------------- Services ----------------
const char* stateName(State stateValue);
const char* faultName(Fault faultValue);

void logLine(const char* text);
void logLine(const __FlashStringHelper* text);   // text stays in Flash

void markSettingsChanged();
void saveSettingsIfStable(unsigned long now);    // EEPROM write only after the settings settle

void enterState(State nextState);
void raiseFault(Fault faultType);
void clearFault(const __FlashStringHelper* reason);
