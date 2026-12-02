// =============================================================================
//  Wake-up Station - Embedded Systems final project
//  Alarm clock + gradual "sunrise" light + LCD (I2C) + automatic water filling
//  with a non-contact ultrasonic level sensor and a servo-tilted bottle.
//
//  Files:
//    wake_up_kit.ino     setup() and loop() only
//    config.h            pins and system constants
//    hal.h / hal.cpp     hardware access (Hardware Abstraction Layer)
//    app.h / app.cpp     shared data, logging, settings, state transitions
//    clock_alarm.*       clock, alarm schedule, sunrise light, buzzer
//    fill_control.*      level sensing, median filter, valve, filling safety
//    inputs.*            buttons and fill-height knob
//    commands.*          UART commands (type HELP in the Serial Monitor, 9600 baud)
//    display.*           LCD content
//    parse_utils.*       bounded text parsers
// =============================================================================
#include "app.h"
#include "clock_alarm.h"
#include "commands.h"
#include "display.h"
#include "fill_control.h"
#include "inputs.h"

// First run (empty or invalid EEPROM): safe defaults
static void loadSettingsOrDefaults() {
  if (hal_settingsLoad(&settings)) return;
  settings.fillHeightMm = FILL_HEIGHT_DEFAULT_MM;
  settings.baseDistMm   = BASE_DIST_DEFAULT_MM;
  settings.alarmHour    = 7;
  settings.alarmMinute  = 0;
  settings.alarmEnabled = 1;
  hal_settingsSave(&settings);
  logLine(F("SETTINGS defaults written"));
}

// The work each state needs on every loop pass
static void runStateTasks(unsigned long now) {
  switch (state) {
    case ST_CLOCK:                                                                   break;
    case ST_SUNRISE:   sunrise_update(now);                                          break;
    case ST_ALARM:     alarm_serviceRinging(now);                                    break;
    case ST_SNOOZE:    alarm_serviceSnooze(now);                                     break;
    case ST_FILL_PREP: fill_servicePrep(now);                                        break;
    case ST_FILLING:   fill_serviceFilling(now);                                     break;
    case ST_FAULT:     beep_service(now, FAULT_BEEP_FREQ_HZ, FAULT_BEEP_ON_MS, FAULT_BEEP_OFF_MS); break;
  }
}

static void recordLoopDuration(unsigned long loopStartUs) {
  unsigned long loopDurationUs = micros() - loopStartUs;
  if (loopDurationUs > maxLoopDurationUs) maxLoopDurationUs = loopDurationUs;
}

// ---------------- Arduino entry points ----------------
void setup() {
  Serial.begin(9600);
  hal_init();
  loadSettingsOrDefaults();
  clock_init();
  logLine(F("Wake-up Station ready. Type HELP"));
  printStatus();
}

void loop() {
  unsigned long loopStartUs = micros();
  unsigned long now = millis();

  clock_service(now);
  commands_service();
  inputs_service(now);
  runStateTasks(now);
  display_service(now);

  recordLoopDuration(loopStartUs);
}
