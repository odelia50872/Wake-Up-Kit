// fill_control.cpp - Automatic cup filling.
// The sensor looks down at the cup. Before filling it measures the empty cup bottom; the
// valve closes when the surface reaches (bottom distance - fill height).
#include "fill_control.h"
#include "display.h"

static PrepPurpose prepPurpose = PREP_FILL;

// Median filter: fixed-size ring buffer of the last readings
static uint16_t distanceSamples[MEDIAN_WINDOW];
static uint8_t  sampleCount = 0, nextSampleIdx = 0;
static uint8_t  sonarMisses = 0;

static uint16_t surfaceDistMm = 0;          // filtered distance sensor -> surface
static uint16_t cupBottomDistMm = 0;        // distance to the empty cup bottom
static uint16_t stopDistMm = 0;             // stop when level <= target
static uint16_t activeFillHeightMm = 0;     // fill height locked when filling starts
static uint8_t  servoAngleDeg = SERVO_UPRIGHT_DEG;
static unsigned long lastServoStepMs = 0;
static unsigned long lastFillReportMs = 0;

// ---------------- Read-only values ----------------
uint16_t fill_surfaceDistMm()  { return surfaceDistMm; }
uint16_t fill_targetHeightMm() { return activeFillHeightMm; }
uint16_t fill_waterHeightMm() {
  return (cupBottomDistMm > surfaceDistMm) ? cupBottomDistMm - surfaceDistMm : 0;
}

// ---------------- Median filter ----------------
static void samplesReset() { sampleCount = 0; nextSampleIdx = 0; }

static void samplesAdd(uint16_t distanceMm) {
  distanceSamples[nextSampleIdx] = distanceMm;
  nextSampleIdx = (nextSampleIdx + 1) % MEDIAN_WINDOW;          // bounded ring buffer
  if (sampleCount < MEDIAN_WINDOW) sampleCount++;
}

static uint16_t samplesMedian() {
  uint16_t sorted[MEDIAN_WINDOW];
  for (uint8_t nextIdx = 0; nextIdx < sampleCount; nextIdx++) sorted[nextIdx] = distanceSamples[nextIdx];
  for (uint8_t nextIdx = 1; nextIdx < sampleCount; nextIdx++) {   // insertion sort (max 5 items)
    uint16_t value = sorted[nextIdx];
    int8_t pos = nextIdx - 1;
    while (pos >= 0 && sorted[pos] > value) { sorted[pos + 1] = sorted[pos]; pos--; }
    sorted[pos + 1] = value;
  }
  return sorted[sampleCount / 2];
}

// Returns true when a new filtered distance is ready in surfaceDistMm.
// Too many missed echoes in a row -> sensor fault.
static bool readFilteredDistance(unsigned long now) {
  uint16_t distanceMm;
  SonarResult result = hal_sonarService(now, &distanceMm);
  if (result == SONAR_NONE) return false;
  if (result == SONAR_MISS) {
    if (++sonarMisses >= SONAR_MAX_MISSES) raiseFault(FAULT_SENSOR);
    return false;
  }
  sonarMisses = 0;
  samplesAdd(distanceMm);
  surfaceDistMm = samplesMedian();
  return true;
}

// The reading is (almost) the table distance -> nothing stands under the sensor
static bool isReadingTable() {
  return surfaceDistMm + CUP_MIN_MM > settings.baseDistMm;
}

// ---------------- Valve ----------------
void valveClose() {
  servoAngleDeg = SERVO_UPRIGHT_DEG;
  hal_valveSetAngle(servoAngleDeg);
  statusFlags &= ~FLAG_POURING;
}

static void stepValveTowardPour(unsigned long now) {
  if (servoAngleDeg >= SERVO_POUR_DEG) return;
  if (now - lastServoStepMs < SERVO_STEP_MS) return;
  lastServoStepMs = now;
  servoAngleDeg++;                              // tilt gradually
  hal_valveSetAngle(servoAngleDeg);
}

// ---------------- Starting a fill / calibration ----------------
void startFill(PrepPurpose purpose) {
  prepPurpose = purpose;
  enterState(ST_FILL_PREP);
}

void fill_onEnterPrep() {
  samplesReset();
  sonarMisses = 0;
}

void fill_onEnterFilling() {
  sonarMisses = 0;
  lastServoStepMs = stateEnterMs;
  lastFillReportMs = stateEnterMs;
  statusFlags |= FLAG_POURING;
}

static void finishCalibration() {
  settings.baseDistMm = surfaceDistMm;
  markSettingsChanged();
  char logMsg[64];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("CAL base distance = %u mm"), surfaceDistMm);
  logLine(logMsg);
  showMessage("Calibrated");
  enterState(ST_CLOCK);
}

// Refuses to fill when there is no cup or when there is no safe room above it
static bool isCupReadyToFill() {
  if (isReadingTable()) {
    statusFlags &= ~FLAG_CUP_PRESENT;
    logLine(F("FILL refused: no cup"));
    showMessage("No cup!");
    return false;
  }
  if (surfaceDistMm < MIN_SAFE_DIST_MM + FILL_HEIGHT_MIN_MM) {
    char logMsg[64];
    snprintf_P(logMsg, sizeof(logMsg), PSTR("FILL refused: object too close (%u mm)"), surfaceDistMm);
    logLine(logMsg);
    showMessage("Too close!");
    return false;
  }
  return true;
}

// Stop distance = cup bottom - fill height, but never closer than the safety ceiling
static void computeStopDistance() {
  if (cupBottomDistMm > settings.fillHeightMm + MIN_SAFE_DIST_MM) {
    stopDistMm = cupBottomDistMm - settings.fillHeightMm;
  } else {
    stopDistMm = MIN_SAFE_DIST_MM;
    logLine(F("FILL target clamped to safety ceiling"));
  }
}

static void beginPouring() {
  statusFlags |= FLAG_CUP_PRESENT;
  cupBottomDistMm = surfaceDistMm;
  activeFillHeightMm = settings.fillHeightMm;
  computeStopDistance();
  char logMsg[64];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("FILL start: bottom=%u mm target=%u mm height=%u mm"),
             cupBottomDistMm, stopDistMm, settings.fillHeightMm);
  logLine(logMsg);
  enterState(ST_FILLING);
}

static void handlePrepReading() {
  if (sampleCount < PREP_SAMPLES) return;       // wait for enough readings for a stable median
  if (prepPurpose == PREP_CAL) { finishCalibration(); return; }
  if (!isCupReadyToFill()) { enterState(ST_CLOCK); return; }
  beginPouring();
}

void fill_servicePrep(unsigned long now) {
  if (readFilteredDistance(now)) handlePrepReading();
}

// ---------------- While filling ----------------
static void finishFill() {
  unsigned long closeStartUs = micros();
  valveClose();                                 // react in the same pass
  unsigned long closeDurationUs = micros() - closeStartUs;
  char logMsg[64];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("FILL done: level=%u mm (valve closed in %lu us)"),
             surfaceDistMm, closeDurationUs);
  logLine(logMsg);
  showMessage("Cup is full");
  enterState(ST_CLOCK);
}

static void handleFillingReading() {
  if (isReadingTable()) { raiseFault(FAULT_CUP_REMOVED); return; }
  if (surfaceDistMm <= stopDistMm + STOP_MARGIN_MM) finishFill();
}

static void reportLevelIfDue(unsigned long now) {
  if (now - lastFillReportMs < STATUS_FILL_REPORT_MS) return;
  lastFillReportMs = now;
  char logMsg[48];
  snprintf_P(logMsg, sizeof(logMsg), PSTR("LEVEL water=%u mm of %u (servo %u deg)"),
             fill_waterHeightMm(), activeFillHeightMm, servoAngleDeg);
  logLine(logMsg);
}

void fill_serviceFilling(unsigned long now) {
  if (readFilteredDistance(now)) handleFillingReading();
  if (state != ST_FILLING) return;              // the reading may have ended the fill
  if (now - stateEnterMs > FILL_TIMEOUT_MS) { raiseFault(FAULT_TIMEOUT); return; }
  stepValveTowardPour(now);
  reportLevelIfDue(now);
}
