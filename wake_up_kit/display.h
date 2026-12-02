// display.h - What the 16x2 LCD shows: clock line + status line or a short message.
#pragma once
#include "app.h"

void showMessage(const char* text);            // shown on line 2 for MESSAGE_SHOW_MS
void display_service(unsigned long now);       // refreshes the LCD every LCD_PERIOD_MS
