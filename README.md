# Wake-Up Kit

[![CI](https://github.com/odelia50872/Wake-Up-Kit/actions/workflows/ci.yml/badge.svg?branch=develop)](https://github.com/odelia50872/Wake-Up-Kit/actions/workflows/ci.yml)

An Arduino Uno wake-up station: an alarm clock with a gradual "sunrise" light, an I2C LCD,
and automatic water filling with a non-contact ultrasonic level sensor and a servo-tilted bottle.

## Features
- Clock kept with `millis()`, set over the serial port or from the PC with one script
- Alarm with a sunrise light that ramps up before it rings, snooze and auto-stop
- Automatic cup filling: measures the empty cup, tilts the bottle, stops at the target height
- Safety: fill timeout, sensor failure and cup-removed faults always return the bottle upright
- Settings (alarm, fill height, base distance) saved in EEPROM
- Non-blocking design: no `delay()` in the main loop, sensor echo measured by interrupt

## Hardware
| Part | Pin |
|---|---|
| HC-SR04 ECHO (INT0) | 2 |
| Alarm button (INT1) | 3 |
| Fill button | 4 |
| RGB LED red / green / blue (PWM) | 5 / 6 / 11 |
| HC-SR04 TRIG | 7 |
| Passive buzzer | 8 |
| Servo (bottle) | 9 |
| Potentiometer (fill height) | A0 |
| LCD 1602 I2C SDA / SCL | A4 / A5 |

The RGB LED is common anode by default. Set `RGB_COMMON_ANODE` in `config.h` for a common cathode LED.
If the LCD stays blank, change `LCD_I2C_ADDR` from `0x27` to `0x3F`.

## Controls
| Control | State | Action |
|---|---|---|
| Alarm button, short press | Alarm | Snooze |
| Alarm button, long press | Alarm / sunrise / snooze | Stop the alarm and start filling |
| Alarm button, long press | Clock | Turn the alarm on / off |
| Alarm button, long press | Fault | Clear the fault |
| Alarm button, any press | Filling | Abort filling |
| Fill button | Clock | Start filling |
| Knob | Any | Fill height (saved after it stays still for 3 s) |

## UART commands
Serial Monitor at **9600 baud**, line ending **Newline**. A bad command changes nothing and returns `ERR ...`.

| Command | Description |
|---|---|
| `HELP` | List the commands |
| `STATUS` | State, time, alarm, fill settings, level, fault and loop timing |
| `TIME HH:MM[:SS]` | Set the clock |
| `ALARM HH:MM` | Set and enable the alarm |
| `ALARM OFF` | Disable the alarm |
| `FILL` | Start filling (only from the clock state) |
| `STOP` | Stop the current action and return to the clock |
| `HEIGHT mm` | Fill height, 20..120 mm |
| `CAL` | Measure the base distance - run with **no cup** under the sensor |
| `RESET` | Clear a fault |

### Sync the clock from the PC
Close the Serial Monitor first, then in PowerShell:
```
.\tools\sync_time.ps1 -Port COM3
```

## Build and upload
Arduino IDE or Arduino CLI, board **Arduino Uno**, libraries **Servo** and **LiquidCrystal I2C**.
```
arduino-cli compile --fqbn arduino:avr:uno ./wake_up_kit
arduino-cli upload  --fqbn arduino:avr:uno -p COM3 ./wake_up_kit
```
Ready-made `.hex` files are attached to every [release](https://github.com/odelia50872/Wake-Up-Kit/releases).

## Simulation
Open the `wake_up_kit` folder in [Wokwi](https://wokwi.com). `diagram.json` wires every part
exactly as on the real board and `libraries.txt` lists the libraries Wokwi installs.

## Project structure
```
wake_up_kit/
  wake_up_kit.ino   setup() and loop() only
  config.h          pins and system constants
  hal.*             hardware access (Hardware Abstraction Layer)
  app.*             shared data, logging, settings, state transitions
  clock_alarm.*     clock, alarm schedule, sunrise light, buzzer
  fill_control.*    level sensing, median filter, valve, filling safety
  inputs.*          buttons and fill-height knob
  commands.*        UART commands
  display.*         LCD content
  parse_utils.*     bounded text parsers
tools/
  sync_time.ps1     sends the PC time to the board
```

## Development
- `main` holds releases, `develop` holds finished features, every change goes through a pull request
- CI checks that source files are ASCII only and compiles the sketch for Arduino Uno
- Pushing a `v*` tag builds the firmware and publishes a GitHub release
