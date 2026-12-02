// hal.cpp - Hardware Abstraction Layer implementation
#include "hal.h"
#include "config.h"
#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>

static Servo valveServo;
static LiquidCrystal_I2C lcd(LCD_I2C_ADDR, 16, 2);
static char lcdCache[2][17];          // last text written per row - avoid slow I2C rewrites

static const uint8_t SETTINGS_MAGIC = 0xA7;
static const int     SETTINGS_ADDR  = 0;

// ---------------------------------------------------------------------------
// Data shared with ISRs. 'volatile' = always read from memory.
// Multi-byte values (unsigned long) are NOT read atomically on an 8-bit AVR,
// so the main code copies them with interrupts disabled (see below).
// ---------------------------------------------------------------------------
static volatile unsigned long echoRiseUs  = 0;
static volatile unsigned long echoWidthUs = 0;
static volatile bool          echoReady   = false;

static volatile bool          btnDown        = false;
static volatile unsigned long btnDownMs      = 0;
static volatile bool          btnReleased    = false;
static volatile unsigned long btnHeldMs      = 0;
static volatile unsigned long btnLastEdgeMs  = 0;

// ---------------- ISRs: short - only timestamps and flags ----------------
static void isrEcho() {
  if (ECHO_PIN_REG & ECHO_PIN_MASK) {          // rising edge: echo started
    echoRiseUs = micros();
  } else {                                     // falling edge: echo ended
    echoWidthUs = micros() - echoRiseUs;
    echoReady = true;
  }
}

static void isrAlarmButton() {
  unsigned long nowMs = millis();
  if (nowMs - btnLastEdgeMs < BTN_DEBOUNCE_MS) return;   // ignore contact bounce
  btnLastEdgeMs = nowMs;
  bool isReleased = (BTN_PIN_REG & BTN_PIN_MASK);        // INPUT_PULLUP: LOW = pressed
  if (!isReleased) {
    if (!btnDown) { btnDown = true; btnDownMs = nowMs; }
  } else if (btnDown) {
    btnDown = false;
    btnHeldMs = nowMs - btnDownMs;
    btnReleased = true;
  }
}

// ---------------- init ----------------
void hal_init() {
  hal_lightSet(0, 0, 0);         // FIRST: LED off (no flash at power-up)
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BTN_ALARM, INPUT_PULLUP);
  pinMode(PIN_BTN_FILL, INPUT_PULLUP);
  digitalWrite(PIN_TRIG, LOW);

  valveServo.attach(PIN_SERVO);
  valveServo.write(SERVO_UPRIGHT_DEG);

  lcd.init();
  lcd.backlight();
  lcdCache[0][0] = lcdCache[1][0] = '\0';

  attachInterrupt(digitalPinToInterrupt(PIN_ECHO), isrEcho, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_ALARM), isrAlarmButton, CHANGE);
  hal_lightSet(0, 0, 0);
}

// ---------------- outputs ----------------
// Each colour: 0 = off .. 255 = full. For a common-anode LED the pin level is inverted:
// the colour lights when the pin is LOW, so "off" means writing 255 (HIGH).
static void writeColour(uint8_t pin, uint8_t level) {
  analogWrite(pin, RGB_COMMON_ANODE ? 255 - level : level);
}

void hal_lightSet(uint8_t red, uint8_t green, uint8_t blue) {
  writeColour(PIN_LED_RED, red);
  writeColour(PIN_LED_GREEN, green);
  writeColour(PIN_LED_BLUE, blue);
}

void hal_buzzerOn(unsigned int freqHz) { tone(PIN_BUZZER, freqHz); }
void hal_buzzerOff()                   { noTone(PIN_BUZZER); }

void hal_valveSetAngle(uint8_t deg) { valveServo.write(deg); }

void hal_lcdLine(uint8_t row, const char* text) {
  if (row > 1) return;
  char paddedText[17];
  snprintf(paddedText, sizeof(paddedText), "%-16s", text);   // bounded: max 16 chars + '\0'
  if (strcmp(paddedText, lcdCache[row]) == 0) return;    // unchanged -> skip I2C traffic
  strcpy(lcdCache[row], paddedText);
  lcd.setCursor(0, row);
  lcd.print(paddedText);
}

// ---------------- ultrasonic (non-blocking) ----------------
static bool          pingOutstanding = false;
static unsigned long lastPingMs = 0;

// Result of the previous ping: the echo width measured by the ISR, converted to mm
static SonarResult readPendingEcho(uint16_t* distMm) {
  bool echoDone;
  unsigned long pulseWidthUs;
  noInterrupts();                   // atomic copy of shared multi-byte data
  echoDone = echoReady;
  pulseWidthUs = echoWidthUs;
  interrupts();

  if (!echoDone || pulseWidthUs >= SONAR_ECHO_TIMEOUT_US) return SONAR_MISS;
  unsigned long distanceMm = (pulseWidthUs * 10UL) / 58UL;          // sound: ~5.8 us per mm (round trip)
  if (distanceMm < SONAR_MIN_VALID_MM || distanceMm > SONAR_MAX_VALID_MM) return SONAR_MISS;
  *distMm = (uint16_t)distanceMm;
  return SONAR_OK;
}

// 10 us pulse on TRIG starts a new measurement; the ISR catches the echo
static void triggerPing(unsigned long nowMs) {
  noInterrupts();
  echoReady = false;
  interrupts();
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  pingOutstanding = true;
  lastPingMs = nowMs;
}

SonarResult hal_sonarService(unsigned long nowMs, uint16_t* distMm) {
  if (pingOutstanding && (nowMs - lastPingMs < SONAR_PERIOD_MS)) return SONAR_NONE;
  SonarResult sonarResult = pingOutstanding ? readPendingEcho(distMm) : SONAR_NONE;
  triggerPing(nowMs);
  return sonarResult;
}

void hal_sonarStop() { pingOutstanding = false; }   // saves CPU when level is not needed

// ---------------- inputs ----------------
static bool longFired = false;

ButtonEvent hal_alarmButtonEvent(unsigned long nowMs, unsigned long* pressStartMs) {
  bool isDown, wasReleased;
  unsigned long pressedAtMs, holdDurationMs;
  noInterrupts();
  isDown = btnDown;  pressedAtMs = btnDownMs;
  wasReleased = btnReleased;  holdDurationMs = btnHeldMs;
  btnReleased = false;
  interrupts();

  *pressStartMs = pressedAtMs;
  if (wasReleased) {
    bool longAlreadyReported = longFired;
    longFired = false;
    if (!longAlreadyReported && holdDurationMs < BTN_LONG_PRESS_MS) return BTN_SHORT;
    return BTN_NONE;                       // long press was already reported
  }
  if (isDown && !longFired && (nowMs - pressedAtMs >= BTN_LONG_PRESS_MS)) {
    longFired = true;
    return BTN_LONG;
  }
  return BTN_NONE;
}

bool hal_fillButtonPressed(unsigned long nowMs) {
  static bool stableLevel = HIGH, lastRawLevel = HIGH;
  static unsigned long lastChangeMs = 0;
  bool rawLevel = digitalRead(PIN_BTN_FILL);
  if (rawLevel != lastRawLevel) { lastRawLevel = rawLevel; lastChangeMs = nowMs; }
  if ((nowMs - lastChangeMs) >= BTN_DEBOUNCE_MS && rawLevel != stableLevel) {
    stableLevel = rawLevel;
    return stableLevel == LOW;                  // report the press edge only
  }
  return false;
}

int hal_potRead() { return analogRead(PIN_POT); }

// ---------------- EEPROM ----------------
bool hal_settingsLoad(Settings* settings) {
  EEPROM.get(SETTINGS_ADDR, *settings);
  return settings->magic == SETTINGS_MAGIC;
}

void hal_settingsSave(const Settings* settings) {
  Settings toSave = *settings;
  toSave.magic = SETTINGS_MAGIC;
  EEPROM.put(SETTINGS_ADDR, toSave);        // put() only rewrites bytes that changed
}
