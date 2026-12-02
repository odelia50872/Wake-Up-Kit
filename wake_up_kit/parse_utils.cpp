// parse_utils.cpp - Bounded text parsers (see parse_utils.h).
#include "parse_utils.h"

int parseTwoDigits(const char* text) {
  if (text[0] < '0' || text[0] > '9' || text[1] < '0' || text[1] > '9') return -1;
  return (text[0] - '0') * 10 + (text[1] - '0');
}

bool parseHourMinute(const char* text, int* hour, int* minute) {
  if (strlen(text) != 5 || text[2] != ':') return false;
  *hour = parseTwoDigits(text);
  *minute = parseTwoDigits(text + 3);
  return *hour >= 0 && *hour < 24 && *minute >= 0 && *minute < 60;
}

bool parseTimeOfDay(const char* text, uint32_t* secondsOfDayOut) {
  int hour, minute, second = 0;
  bool isValid;
  if (strlen(text) == 8 && text[5] == ':') {            // HH:MM:SS
    char hourMinutePart[6];
    memcpy(hourMinutePart, text, 5);
    hourMinutePart[5] = '\0';
    second = parseTwoDigits(text + 6);
    isValid = parseHourMinute(hourMinutePart, &hour, &minute) && second >= 0 && second < 60;
  } else {                                               // HH:MM
    isValid = parseHourMinute(text, &hour, &minute);
  }
  if (!isValid) return false;
  *secondsOfDayOut = (uint32_t)hour * 3600UL + (uint32_t)minute * 60UL + (uint32_t)second;
  return true;
}

bool parseNumberInRange(const char* text, long minValue, long maxValue, long* valueOut) {
  char* parseEnd;
  long value = strtol(text, &parseEnd, 10);
  if (parseEnd == text || *parseEnd != '\0') return false;   // empty or trailing junk
  if (value < minValue || value > maxValue) return false;
  *valueOut = value;
  return true;
}
