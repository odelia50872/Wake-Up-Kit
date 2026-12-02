// commands.cpp - UART commands. Every argument is validated; a bad command changes nothing.
#include "commands.h"
#include "clock_alarm.h"
#include "fill_control.h"
#include "parse_utils.h"

// ---------------- STATUS ----------------
void printStatus() {
  char logMsg[64];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("STATUS state=%s time=%02lu:%02lu:%02lu"),
             stateName(state), clock_hours(), clock_minutes(), clock_seconds());
  logLine(logMsg);
  snprintf_P(logMsg, sizeof(logMsg), PSTR("  alarm=%02u:%02u %s fill=%u mm base=%u mm"),
             settings.alarmHour, settings.alarmMinute, settings.alarmEnabled ? "ON" : "OFF",
             settings.fillHeightMm, settings.baseDistMm);
  logLine(logMsg);
  snprintf_P(logMsg, sizeof(logMsg), PSTR("  level=%u mm fault=%s flags=0x%02X maxLoop=%lu us"),
             fill_surfaceDistMm(), faultName(fault), statusFlags, maxLoopDurationUs);
  logLine(logMsg);
}

// ---------------- One function per command ----------------
static void cmdHelp() {
  logLine(F("CMDS: STATUS | TIME HH:MM[:SS] | ALARM HH:MM | ALARM OFF | FILL | STOP | HEIGHT mm | CAL | RESET"));
}

static void cmdTime(const char* timeArg) {
  uint32_t newSecondsOfDay;
  if (!parseTimeOfDay(timeArg, &newSecondsOfDay)) { logLine(F("ERR bad time (use TIME HH:MM or HH:MM:SS)")); return; }
  clock_setTime(newSecondsOfDay);
}

static void cmdAlarmOff() {
  alarm_disable();
  logLine(F("OK alarm off"));
}

static void cmdAlarm(const char* alarmArg) {
  int hour, minute;
  if (!parseHourMinute(alarmArg, &hour, &minute)) { logLine(F("ERR bad alarm (use ALARM HH:MM)")); return; }
  alarm_setUserAlarm((uint8_t)hour, (uint8_t)minute);
  char logMsg[48];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("OK alarm %02d:%02d"), hour, minute);
  logLine(logMsg);
}

static void cmdFill() {
  if (state != ST_CLOCK) { logLine(F("ERR busy")); return; }
  startFill(PREP_FILL);
}

static void cmdCalibrate() {
  if (state != ST_CLOCK) { logLine(F("ERR busy")); return; }
  logLine(F("CAL: make sure there is NO cup under the sensor"));
  startFill(PREP_CAL);
}

static void cmdStop() {
  if (state == ST_FAULT) { logLine(F("ERR in fault - use RESET")); return; }
  logLine(F("OK stopped"));
  enterState(ST_CLOCK);
}

static void cmdHeight(const char* heightArg) {
  long heightMm;
  if (!parseNumberInRange(heightArg, FILL_HEIGHT_MIN_MM, FILL_HEIGHT_MAX_MM, &heightMm)) {
    char logMsg[48];
    snprintf_P(logMsg, sizeof(logMsg), PSTR("ERR height must be %u..%u mm"), FILL_HEIGHT_MIN_MM, FILL_HEIGHT_MAX_MM);
    logLine(logMsg);
    return;
  }
  settings.fillHeightMm = (uint16_t)heightMm;
  markSettingsChanged();
  logLine(F("OK height set"));
}

static void cmdReset() {
  if (state != ST_FAULT) { logLine(F("ERR no fault")); return; }
  clearFault(F("OK fault cleared"));
}

// ---------------- Dispatch ----------------
static bool startsWith(const char* text, const char* prefix) {
  return strncmp(text, prefix, strlen(prefix)) == 0;
}

static void toUpperCase(char* text) {
  for (char* ch = text; *ch; ch++) *ch = toupper(*ch);
}

static void handleCommand(char* command) {
  toUpperCase(command);
  if      (strcmp(command, "HELP") == 0)      cmdHelp();
  else if (strcmp(command, "STATUS") == 0)    printStatus();
  else if (startsWith(command, "TIME "))      cmdTime(command + 5);
  else if (strcmp(command, "ALARM OFF") == 0) cmdAlarmOff();       // must come before "ALARM "
  else if (startsWith(command, "ALARM "))     cmdAlarm(command + 6);
  else if (strcmp(command, "FILL") == 0)      cmdFill();
  else if (strcmp(command, "CAL") == 0)       cmdCalibrate();
  else if (strcmp(command, "STOP") == 0)      cmdStop();
  else if (startsWith(command, "HEIGHT "))    cmdHeight(command + 7);
  else if (strcmp(command, "RESET") == 0)     cmdReset();
  else logLine(F("ERR unknown command (type HELP)"));
}

// ---------------- Line reader (bounded buffer) ----------------
void commands_service() {
  static char cmdBuffer[CMD_BUF_SIZE];
  static uint8_t cmdLength = 0;
  static bool isOverflow = false;
  while (Serial.available() > 0) {
    char incomingChar = (char)Serial.read();
    if (incomingChar == '\r' || incomingChar == '\n') {
      if (isOverflow) logLine(F("ERR command too long"));
      else if (cmdLength > 0) { cmdBuffer[cmdLength] = '\0'; handleCommand(cmdBuffer); }
      cmdLength = 0;
      isOverflow = false;
    } else if (cmdLength < CMD_BUF_SIZE - 1) {    // last place is kept for '\0'
      cmdBuffer[cmdLength++] = incomingChar;
    } else {
      isOverflow = true;                         // drop the rest of the line
    }
  }
}
