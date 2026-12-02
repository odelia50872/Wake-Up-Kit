// fill_control.h - Automatic cup filling: level sensing, median filter, valve (servo) control.
#pragma once
#include "app.h"

enum PrepPurpose : uint8_t { PREP_FILL, PREP_CAL };

void startFill(PrepPurpose purpose);           // FILL / CAL command, fill button, end of alarm
void valveClose();

// Per-state work
void fill_onEnterPrep();
void fill_onEnterFilling();
void fill_servicePrep(unsigned long now);      // ST_FILL_PREP
void fill_serviceFilling(unsigned long now);   // ST_FILLING

// Read-only values for the display and STATUS
uint16_t fill_surfaceDistMm();                 // filtered distance sensor -> surface
uint16_t fill_waterHeightMm();                 // water in the cup right now
uint16_t fill_targetHeightMm();                // fill height locked when filling started
