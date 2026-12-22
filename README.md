# ROVERLYNX

Firmware for a two-wheel robot that drives by itself and avoids obstacles. It runs on an Arduino Uno with an L298N motor driver, an SG90 servo and an HC-SR04 ultrasonic sensor.

While the robot drives, its head sweeps like a radar: 50° to each side, in five directions. The robot slows down when something ahead is closer than 75 cm and curves around it. Below 30 cm it turns on one standing wheel until the road ahead is free. It only drives backwards when it is stuck or almost touching something. After power-up it never moves until it gets a start signal. Once started, it drives until the battery is switched off.

## Status

| Check | Result |
|---|---|
| Build | No warnings from the project code. 19,802 bytes flash (61%), 545 bytes RAM (26%) |
| Sonar, servo and both wheels, on the bench | Working |
| Floor, on battery: straight drive and 90° turns | Working, checked with slower speeds than the current ones |
| Floor, on battery: driving by itself | Working with the previous version (30° sweep) |
| Current version: 50° sweep, no reverse, smoother steering | Checked in a simulated room only: 54 s without getting stuck, 13 light touches. **Not confirmed on the floor yet** |
| Driving on after a restart or a sonar dropout, with less motor power when the 5 V line drops | Checked on the board with simulated weak batteries. **Not confirmed on the floor yet** |
| Power test on a block, carbon AA batteries | Head alone: no restarts. Wheels alone: 2 restarts. Wheels and head together: 28. The batteries cannot supply the motors |

The sonar cannot see what is right beside the wheels, so the robot can still brush a corner with its side.

## Wiring

Everything goes through an Arduino Sensor Shield v5.0 that sits on the Uno.

### Signals

| Part | Module pin | Uno pin | Wire on this robot |
|---|---|---|---|
| L298N, left motor | ENA | D7 | white |
| | IN1 | D6 | grey |
| | IN2 | D5 | brown |
| L298N, right motor | ENB | D3 | purple |
| | IN3 | D4 | orange |
| | IN4 | D2 | blue |
| SG90 servo | Signal | D11 | the servo's own cable |
| HC-SR04 | Trig | D13 | orange |
| | Echo | D12 | |

- Remove the jumpers on ENA and ENB, otherwise the speed control does nothing.
- D7 has no PWM hardware, so `Motors.cpp` makes the PWM for ENA with Timer2. ENB must stay on D3, which belongs to the same timer.
- The servo library uses Timer1, so PWM does not work on D9 and D10.
- D13 is also the L light of the Uno, so the code must not use `LED_BUILTIN`.

### Power

| From | To |
|---|---|
| Battery holder + (6 × AA = 9 V) | Switch, then the L298N +12V and the DC jack of the Uno |
| Battery holder − | L298N GND and the DC jack of the Uno |
| L298N +5V (yellow wire) | A V pin on the shield |
| Shield V and G pins | Servo and HC-SR04 |

- Leave the SEL jumper on the shield in place and the shield's + screw terminal empty.
- Use **alkaline** AA batteries (LR6). Carbon batteries (R6P) are too weak for the motors: with them the 5 V line fell to 2.9 V during one drive.

> **Never have USB and the battery on together while the yellow L298N +5V wire is in.** That would connect two 5 V supplies to each other.
>
> | Situation | USB | Battery | Yellow wire |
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

1. Unplug USB, switch the battery ON and keep clear of the sonar for 3 seconds. The robot stays still.
2. Hold a flat hand about 5 cm in front of the sonar for 1 to 2 seconds, then take it away. The robot starts driving.
3. To stop it, lift it up and switch the battery OFF.

If the head shakes "no" every 2 seconds, the sonar does not answer. The robot stands still until it does, and then drives on by itself.

**Weak batteries:** when the 5 V line drops below 4.0 V, the motors get less power. If it still falls below about 2.7 V, the Uno restarts. The robot then rests for 2 seconds, so the batteries can recover, and drives on by itself with a little less power, **without a new hand wave**. The reset button does the same during a drive, and so does opening the serial port. Only switching the battery off or sending `x` ends a drive.

**Over USB:** send `g` to start and `x` to stop.

After an `x` the robot ignores the hand wave. Only `g`, a reset or a power cycle gets it going again.

## Serial commands

115200 baud, one command per line.

| Command | What it does |
|---|---|
| `g` | Start driving |
| `x` | Emergency stop. Works at any time, even in the middle of a line |
| `tl` `tr` `tb` | Run the left, right or both motors forward for `testms` |
| `rl` `rr` `ru` | One turn on the spot: left, right or U-turn |
| `s` | Sweep the servo: left, right, center |
| `c` | Center the servo |
| `d` | Print 10 sonar readings |
| `f` | Run the whole floor test. **The robot drives** |
| `l` | Show the last drives and floor tests: how long, how many restarts and sonar dropouts, and the lowest 5 V reading |
| `set <name> <value>` | Change a setting, for example `set cruise 170` |
| `p` | Print all settings |
| `save` | Keep the settings after power-off |
| `h` | Help |

The robot also prints its state five times per second:

```
[CRUISE] front=123 L=190 R=190 mV=4950
```

`front` is the distance ahead in cm (400 means nothing in range). `L` and `R` are the motor speeds, from -255 to 255. `mV` is the 5 V line in millivolts.

On Windows, `robot-firmware/tools/serial.ps1` sends commands, prints the answers and always ends by itself. Opening the port resets the Uno, so every session starts with the boot banner.

```powershell
powershell -ExecutionPolicy Bypass -File robot-firmware\tools\serial.ps1 -Port COM5 -Send "x; d" -Seconds 5
```

## Settings

These values are in use on the robot. They are also the defaults in [config.h](robot-firmware/config.h).

| Name | Value | Meaning |
|---|---|---|
| `cruise` | 190 | Speed on a free road (PWM, 0 to 255) |
| `slow` | 145 | Speed at `stopcm`. Between `slowcm` and `stopcm` the speed changes gradually |
| `back` | 180 | Speed when backing up |
| `turn` | 210 | Speed of the outer wheel in a tight turn. Rises to 255 if the turn takes long |
| `slowcm` | 75 | Start slowing down and curving away below this distance |
| `stopcm` | 30 | Turn tightly below this distance |
| `sidecm` | 35 | Steer away from a side closer than this. If both sides are, it is a dead end |
| `edgecm` | 18 | Steer away as hard as possible from a side closer than this |
| `backms` | 400 | How long to back up |
| `turnms` | 450 | Length of `rl`, `rr` and the turns in the floor test. **Not checked at the current `turn` speed** |
| `uturnms` | 900 | Length of `ru`, and the shortest turn out of a dead end. **Not checked on the floor** |
| `testms` | 1000 | Length of `tl`, `tr`, `tb` and the straight part of the floor test |
| `invl` | 0 | Set to 1 if the left wheel runs backwards |
| `invr` | 0 | Set to 1 if the right wheel runs backwards |
| `ltrim` | 0 | Percent. -5 makes the left side 5% slower |
| `rtrim` | 0 | Percent. -5 makes the right side 5% slower |
| `minpwm` | 100 | Lowest speed at which the motors still turn |
| `rampms` | 400 | Time to speed up from 0 to 255 |
| `center` | -25 | Servo correction that makes the head look straight ahead |
| `ldeg` | 50 | How far the head turns to the left |
| `rdeg` | -50 | How far the head turns to the right |
| `settle` | 300 | Wait after a large servo move |
| `wave` | 0 | What the hand wave starts: 0 = drive, 1 = straight, 2 = turn left, 3 = turn right, 4 = U-turn |
| `auto` | 0 | 1 = run the floor test by itself after every power-up |

`save` writes the settings to the Uno's EEPROM. If you change a default in `config.h` and upload, the values in `config.h` are used again and the saved ones are ignored.

## Hardware checklist

Do these in order, and only go on when a step works. For steps 1 to 3 the robot stands on a block with its wheels in the air.

1. **Board and sonar.** USB in, battery OFF. The boot banner appears. Send `d` and move your hand in front of the sonar: the distance must follow it.
2. **Servo.** Same setup. Send `s`, then `c`. The head must look left, right and then straight ahead, and turn freely all the way. Correct it with `set center <value>`. Do not force the head by hand.
3. **Motors.** Send `set wave 1` and `save`. Unplug USB, switch the battery ON and give the start signal by hand. Both wheels must turn forward for 1 second. Battery OFF, plug USB in, and use `set invl 1` or `set invr 1` for a wheel that runs backwards. Then send `set wave 0` and `save`.
4. **Floor test.** This works without a USB cable:
   1. Send `set auto 1`, `set testms 2000` and `save`.
   2. Battery OFF, unplug USB and check that every light on the Uno goes dark.
   3. Put the robot on the floor with 1.5 m free in front, and switch the battery ON. The head looks around. About 10 seconds after power-up **the robot drives**.
   4. It drives straight for 2 seconds, then turns left once and right once. Correct a curve with `ltrim` or `rtrim`, and the size of the turns with `turnms`.
   5. Battery OFF, plug USB in and send `x` at once, because the test starts again. Then send `l` to see how far it got.
   6. When you are happy, send `set auto 0`, `set testms 1000` and `save`.
5. **Full run.** Start the robot with the hand wave and let it meet a wall, a box and a dead end. Afterwards, `l` shows how low the 5 V line fell.

## Troubleshooting

| What you see | Likely cause |
|---|---|
| The boot banner appears while the motors run, or `l` shows restarts | The Uno lost power for a moment. This is a power problem, not a code problem: use fresh alkaline batteries and check the GND and 5 V wires. The power test on a block shows the cause |
| Nothing happens on the floor | The Uno did not restart, for example because the battery was switched on before USB was unplugged. Switch everything off until the lights are dark, then switch the battery ON |
| The wheels do not turn, but the head moves | Battery OFF or weak, ENA/ENB jumpers still on, or a loose ENA or ENB wire |
| Only one wheel turns | Refit that side's wires at the L298N (ENA/IN1/IN2 or ENB/IN3/IN4) |
| The head shakes "no", or `sonar does not answer` | Check the Trig, Echo, V and G wires of the HC-SR04. On this robot it was a loose wire |
| `Stuck: backing up` again and again | The wheels slip or the batteries are weak, or something is blocking the robot below or beside the sonar |

The Uno measures its own 5 V line, accurate to about 10%.

## Power test on a block

If `l` shows restarts, this test shows what causes them. It runs the head and the wheels separately, and for each part it logs the restarts and the lowest 5 V reading. A restart does not end the test.

1. USB in, battery OFF. Upload the test:
   ```powershell
   powershell -ExecutionPolicy Bypass -File robot-firmware\tools\blocktest\upload.ps1 -Port COM5
   ```
2. Send `a` to arm it.
3. Unplug USB and put the robot on a block with both wheels in the air. Switch the battery ON and give the start signal by hand. The head looks left, right and ahead, and the test runs for about 2½ minutes:

   | Part | Time | What moves |
   |---|---|---|
   | 1 | 10 s | Nothing |
   | 2 | 30 s | The head sweeps |
   | 3 | 30 s | Both wheels, steadily |
   | 4 | 30 s | The wheels steer while the head sweeps, like driving |
   | 5 | 20 s | The wheels start at full power, again and again |

4. When the head shakes three times, it has finished. Battery OFF, USB in, send `r` for the results.
5. Upload the robot program again.

With good batteries, no part should show a restart.

## Code

| File | Job |
|---|---|
| `robot-firmware.ino` | `setup()` and `loop()` |
| `config.h` | All pins and defaults |
| `Robot` | The state machine: `WAIT_START`, `CRUISE`, `BACKUP`, `SCAN_LEFT`, `SCAN_RIGHT`, `TURN`, `U_TURN`, `STOPPED`, `TEST`. Also the radar sweep and the steering |
| `Motors` | PWM, speed ramp, trim, direction and braking |
| `Power` | Measures the 5 V line, limits the motor power, and remembers a drive through a restart |
| `Sonar` | Distance readings and the median filter |
| `Scanner` | The servo that turns the head |
| `Console` | Serial commands and telemetry |
| `Settings` | Settings that can be changed and saved |
| `FloorLog` | Remembers the last 16 drives and floor tests in EEPROM |
| `tools/serial.ps1` | Serial session that always ends by itself |
| `tools/blocktest/` | The power test on a block |

The code never uses `delay()`. The longest pause is one sonar ping with nothing in range, about 30 ms.

## License

[MIT](LICENSE)
