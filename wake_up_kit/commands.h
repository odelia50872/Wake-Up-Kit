// commands.h - UART command interface (9600 baud). Type HELP in the Serial Monitor.
#pragma once
#include "app.h"

void commands_service();     // reads characters, runs a command at end of line
void printStatus();
