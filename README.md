# ROVERLYNX

Firmware for a two-wheel robot that drives by itself and avoids obstacles. It runs on an Arduino Uno with an L298N motor driver, an SG90 servo and an HC-SR04 ultrasonic sensor.

The robot drives forward, slows down when something is closer than 50 cm and stops at 25 cm. It then backs up, looks to both sides and turns to the side with more room. If both sides are blocked, it turns around. After power-up it never moves until it gets a start signal.

## Status

| Check | Result |
|---|---|
| Build | No warnings from the project code. 15,598 bytes flash (48%), 470 bytes RAM (22%) |
| Sonar, servo and both wheels, on the bench | Working |
| Floor, on battery: straight drive and 90° turns | Working |
| Floor, on battery: full autonomous run | **Not confirmed yet** |
| Floor, on battery: U-turn of about 180° | **Not confirmed yet** |

## Wiring

Everything is wired straight to the Uno, without a shield.

### Signals

| Part | Module pin | Uno pin |
|---|---|---|
| L298N, left motor | ENA | D5 |
| | IN1 | D7 |
| | IN2 | D8 |
| L298N, right motor | ENB | D6 |
| | IN3 | D4 |
| | IN4 | D2 |
| SG90 servo | Signal | D9 |
| HC-SR04 | Trig | D11 |
| | Echo | D12 |

- Remove the jumpers on ENA and ENB, otherwise the speed control does nothing.
- ENA and ENB must stay on D5 and D6. The servo library takes the timer that drives PWM on D9 and D10.

### Power

| From | To |
|---|---|
| Battery holder + (6 × 1.5 V = 9 V) | Switch, then L298N +12V |
| Battery holder − | L298N GND |
| L298N GND | Uno GND, servo GND, HC-SR04 GND |
| L298N +5V | Servo VCC |
| L298N +5V | Uno 5V, **only when running on battery** |
| Uno 5V | HC-SR04 VCC |

> **Never have USB and the battery on together while the L298N +5V → Uno 5V wire is in.** That would connect two 5 V supplies to each other.
>
> | Situation | USB | Battery | L298N +5V → Uno 5V wire |
> |---|---|---|---|
> | Upload, or test without motors | plugged in | OFF | in or out |
> | Test the motors with USB | plugged in | ON | **out** |
> | Drive on the floor | **unplugged** | ON | in |

## Build and upload

You need [arduino-cli](https://arduino.github.io/arduino-cli/). Run these commands from the top folder of this repo:

```sh
# once
arduino-cli core update-index
arduino-cli core install arduino:avr
arduino-cli lib install Servo

# find the port of the Uno, COM5 in the examples below
arduino-cli board list

# build, then upload
arduino-cli compile --fqbn arduino:avr:uno --warnings all robot-firmware
arduino-cli upload -p COM5 --fqbn arduino:avr:uno robot-firmware
```

- Built with arduino-cli 1.6.0, `arduino:avr` 1.8.8 and Servo 1.3.0.
- With `--warnings all` you will see four "unused parameter" warnings. They come from Arduino's own `new.cpp`.
- If the port is busy, close the Arduino IDE serial monitor.

## Start and stop

**On the floor:**

1. Switch the battery ON and keep clear of the sonar for 3 seconds. The robot stays still.
2. Hold a flat hand about 5 cm in front of the sonar for 1 to 2 seconds, then take it away. The robot starts driving.
3. To stop it, lift it up and switch the battery OFF.

**Over USB:** send `g` to start and `x` to stop.

After an `x` the robot ignores the hand wave. Only `g`, a reset or a power cycle gets it going again.

## Serial commands

115200 baud, one command per line.

| Command | What it does |
|---|---|
| `g` | Start driving |
| `x` | Emergency stop. Works at any time, even in the middle of a line |
| `tl` `tr` `tb` | Run the left, right or both motors forward for `testms` |
| `rl` `rr` `ru` | One turn: left, right or U-turn |
| `s` | Sweep the servo: left, right, center |
| `c` | Center the servo |
| `d` | Print 10 sonar readings |
| `f` | Run the whole floor test. **The robot drives** |
| `l` | Show how far the last floor tests got, and the lowest 5 V reading |
| `set <name> <value>` | Change a setting, for example `set cruise 150` |
| `p` | Print all settings |
| `save` | Keep the settings after power-off |
| `h` | Help |

The robot also prints its state five times per second:

```
[CRUISE] front=123 L=160 R=160
```

`front` is the distance ahead in cm (400 means nothing in range). `L` and `R` are the motor speeds, from -255 to 255.

On Windows, `robot-firmware/tools/serial.ps1` sends commands, prints the answers and always ends by itself. Opening the port resets the Uno, so every session starts with the boot banner.

```powershell
powershell -ExecutionPolicy Bypass -File robot-firmware\tools\serial.ps1 -Port COM5 -Send "x; d" -Seconds 5
```

## Settings

These values are in use on the robot. They are also the defaults in [config.h](robot-firmware/config.h).

| Name | Value | Meaning |
|---|---|---|
| `cruise` | 160 | Speed on a free road (PWM, 0 to 255) |
| `slow` | 115 | Speed when something is closer than `slowcm` |
| `back` | 130 | Speed when backing up |
| `turn` | 150 | Speed when turning on the spot |
| `slowcm` | 50 | Slow down below this distance |
| `stopcm` | 25 | Stop below this distance |
| `sidecm` | 30 | A side closer than this is blocked |
| `backms` | 400 | How long to back up |
| `turnms` | 450 | Turn of about 90°, checked on the floor |
| `uturnms` | 900 | Turn of about 180°, **not checked on the floor yet** |
| `testms` | 1000 | Length of `tl`, `tr`, `tb` and the straight part of the floor test |
| `invl` `invr` | 0, 0 | Set to 1 if that wheel runs backwards |
| `ltrim` `rtrim` | 0, 0 | Percent. -5 makes that side 5% slower |
| `minpwm` | 90 | Lowest speed at which the motors still turn |
| `rampms` | 500 | Time to speed up from 0 to 255 |
| `center` | -25 | Servo correction that makes the head look straight ahead |
| `ldeg` `rdeg` | 30, -30 | How far the head turns when it looks to the sides |
| `settle` | 300 | Wait after a servo move |
| `wave` | 0 | What the hand wave starts: 0 = drive, 1 = straight, 2 = turn left, 3 = turn right, 4 = U-turn |
| `auto` | 0 | 1 = run the floor test by itself after every power-up |

`save` writes the settings to the Uno's EEPROM. If you change a default in `config.h` and upload, the values in `config.h` are used again and the saved ones are ignored.

## Hardware checklist

Do these in order, and only go on when a step works. For steps 1 to 3 the robot stands on a block with its wheels in the air.

1. **Board and sonar.** USB in, battery OFF. The boot banner appears. Send `d` and move your hand in front of the sonar: the distance must follow it.
2. **Servo.** The servo gets its power from the L298N, so: L298N +5V → Uno 5V wire **out**, USB in, battery ON. Send `s`, then `c`. The head must look left, right and then straight ahead. Correct it with `set center <value>`. Do not force the head by hand.
3. **Motors.** Same setup as step 2. Send `tl` and `tr`. The correct wheel must turn forward. If it runs backwards, use `set invl 1` or `set invr 1`.
4. **Floor test.** This works without a USB cable:
   1. Send `set auto 1`, `set testms 2000` and `save`.
   2. Battery OFF, unplug USB and check that every light on the Uno goes dark. Put the L298N +5V → Uno 5V wire in.
   3. Put the robot on the floor with 1.5 m free in front, and switch the battery ON. The L light on the Uno blinks and the head looks around. About 10 seconds after power-up **the robot drives**.
   4. It drives straight for 2 seconds, then turns left once and right once. Correct a curve with `ltrim` or `rtrim`, and the size of the turns with `turnms`.
   5. Battery OFF, plug USB in and send `x` at once, because the test starts again. Then send `l` to see how far it got.
   6. When you are happy, send `set auto 0`, `set testms 1000` and `save`.
5. **Full run.** Start the robot with the hand wave and let it meet a wall, a box and a dead end.

## Troubleshooting

| What you see | Likely cause |
|---|---|
| The boot banner appears while the motors run | The Uno lost power for a moment. This is a power problem, not a code problem: use fresh batteries and check the GND and 5 V wires |
| Nothing happens on the floor | The Uno did not restart, for example because the battery was switched on before USB was unplugged. Switch everything off until the lights are dark, then switch the battery ON |
| The wheels do not turn, but the head moves | Battery OFF or weak, ENA/ENB jumpers or wires. On this robot the D5 and D6 wires once touched each other at the L298N |
| Only one wheel turns | Refit that side's wires at the L298N (ENA/IN1/IN2 or ENB/IN3/IN4) |
| `STOPPED: sonar does not answer` | Check the Trig, Echo, 5 V and GND wires of the HC-SR04. The robot refuses to drive without it |

The 5 V line drops to about 4.0 V during the floor test, measured by the Uno itself (accurate to about 10%). The Uno keeps running, but there is not much margin, so change the batteries early.

## Code

| File | Job |
|---|---|
| `robot-firmware.ino` | `setup()` and `loop()` |
| `config.h` | All pins and defaults |
| `Robot` | The state machine: `WAIT_START`, `CRUISE`, `BACKUP`, `SCAN_LEFT`, `SCAN_RIGHT`, `TURN`, `U_TURN`, `STOPPED`, `TEST` |
| `Motors` | Speed ramp, trim, direction and braking |
| `Sonar` | Distance readings and the median filter |
| `Scanner` | The servo that turns the head |
| `Console` | Serial commands and telemetry |
| `Settings` | Settings that can be changed and saved |
| `FloorLog` | Remembers the last 16 floor tests in EEPROM |

The code never uses `delay()`. The longest pause is one sonar ping with nothing in range, about 30 ms.

## License

[MIT](LICENSE)
