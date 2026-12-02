// parse_utils.h - Small, bounded text parsers for times and numbers.
// Every parser checks its input and returns false / -1 instead of guessing.
#pragma once
#include <Arduino.h>

int  parseTwoDigits(const char* text);                                 // exactly two digits, else -1
bool parseHourMinute(const char* text, int* hour, int* minute);         // "HH:MM"
bool parseTimeOfDay(const char* text, uint32_t* secondsOfDayOut);       // "HH:MM" or "HH:MM:SS"
bool parseNumberInRange(const char* text, long minValue, long maxValue, long* valueOut);
