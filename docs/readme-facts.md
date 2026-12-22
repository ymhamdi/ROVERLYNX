# README facts

Every number and claim in the root `README.md` comes from a row of this table. If a fact is not here, it is not in the README.

**Labels**

| Label | Meaning |
|---|---|
| **build** | printed by the compiler |
| **code** | a value or count read from the source on `main` |
| **measured** | measured on the real robot, by its own firmware |
| **observed** | seen by a person on the real robot, with no log |
| **datasheet** | from the part's datasheet |

Checked on **2026-12-22**, branch `main` at `22e683f`, with arduino-cli 1.6.0, `arduino:avr` 1.8.8 and Servo 1.3.0.

## Build and code

| # | Fact | Value | Label | Source |
|---|---|---|---|---|
| B1 | Flash used | 19,802 of 32,256 bytes (61 %) | build | `arduino-cli compile --fqbn arduino:avr:uno --warnings all robot-firmware` |
| B2 | RAM used by globals | 545 of 2,048 bytes (26 %) | build | same command |
| B3 | Warnings from the project's code | 0 (plus 4 "unused parameter" warnings from Arduino's own `new.cpp`) | build | same command |
| B4 | Source size | 2,072 lines in 18 files | code | `cat robot-firmware/*.cpp robot-firmware/*.h robot-firmware/*.ino \| wc -l` |
| B5 | States in the state machine | 9: `WAIT_START`, `CRUISE`, `BACKUP`, `SCAN_LEFT`, `SCAN_RIGHT`, `TURN`, `U_TURN`, `STOPPED`, `TEST` | code | `Robot.h`, `enum class State` |
| B6 | Settings that can be changed over serial | 24 | code | `Settings.cpp`, `PARAMS` |
| B7 | Serial commands | 17: `g x tl tr tb rl rr ru s c d f l set p save h` | code | `Console.cpp`, `handleLine()` (16) and `readInput()` (`x`) |
| B8 | `delay()` calls in the robot code | 0. The longest pause is one sonar ping: `pulseIn` timeout 30 ms | code | `grep -c 'delay(' robot-firmware/*.cpp robot-firmware/*.ino`; `config.h` `SONAR_TIMEOUT_US` |
| B9 | Automated tests | none. Checks are the build, on-robot test commands and the block test | code | repo tree |
| B10 | Commits on `main` | 11, all by Youssef El Mhamdi (7 as "Youssef El Mhamdi", 4 merge commits as "Youssef Mhamdi") | code | `git log main` |

## Behaviour (values in `robot-firmware/config.h` unless noted)

| # | Fact | Value | Label | Source |
|---|---|---|---|---|
| C1 | Head sweep | 5 directions: ahead, ±25°, ±50° | code | `SCAN_LEFT_DEG` 50, `SCAN_RIGHT_DEG` -50; `Scanner::look()` halves them for ±1 |
| C2 | Sweep order | ahead, half left, left, half left, ahead, half right, right, half right | code | `Robot.cpp`, `SWEEP` = {0, 1, 2, 1, 0, -1, -2, -1} |
| C3 | Distances | slow down below 75 cm, tight turn below 30 cm, steer from a side below 35 cm (hard below 18 cm), half-side looks 60 / 28 cm, turn until 50 cm free, back up below 8 cm | code | `SLOW_CM`, `STOP_CM`, `SIDE_CM`, `EDGE_CM`, `HALF_SIDE_CM`, `HALF_EDGE_CM`, `CLEAR_CM`, `TOO_CLOSE_CM` |
| C4 | Speeds (PWM 0–255) | cruise 190, slow 145, back up 180, turn 210 rising to 255 | code | `CRUISE_SPEED`, `SLOW_SPEED`, `BACK_SPEED`, `TURN_SPEED`; `Robot::updateTurn()` |
| C5 | No reverse while driving | the inner wheel slows down to a stop, never backwards | code | `Robot::drive()` |
| C6 | When it reverses | only in `BACKUP`: front unchanged for 2.5 s, almost touching (< 8 cm) twice, or a turn longer than 4 s | code | `STUCK_MS`, `TOO_CLOSE_CM`, `LONGEST_TURN_MS`; `Robot::updateCruise()`, `updateTurn()` |
| C7 | Start signal | `g`, or a hand closer than 10 cm for at least 0.8 s, then further than 20 cm | code | `WAVE_NEAR_CM`, `WAVE_HOLD_MS`, `WAVE_CLEAR_CM` |
| C8 | Power limit | below 4.0 V on the 5V line the motor limit drops; never below PWM 110; rises 1 step every 40 ms | code | `POWER_LOW_MV`, `POWER_MIN_PWM`, `POWER_RAISE_MS`; `Power.cpp` |
| C9 | After a restart during a drive | rests 2 s, then drives on with 35 PWM less per restart, no hand wave | code | `RESTART_REST_MS`, `POWER_RESTART_STEP`; `Robot::begin()` |
| C10 | Watchdog | restarts the Uno if the program hangs for 1 s | code | `Power.cpp`, `wdt_enable(WDTO_1S)` |
| C11 | Drive log | last 16 drives or floor tests in EEPROM: time (10 s steps), restarts, sonar dropouts, lowest 5V; the time count survives restarts (since `e775595`) | code | `FloorLog.cpp`, `ENTRY_COUNT` |
| C12 | Telemetry | 5 lines per second at 115200 baud | code | `TELEMETRY_MS` 200, `SERIAL_BAUD` |
| C19 | "Nothing in range" in the telemetry | `front=400` | code | `config.h`, `SONAR_FAR_CM` 400 |
| C13 | Uno restart voltage | about 2.7 V | measured + datasheet | extended fuse read from this board: `0xFD` (probe sketch, 2026-12-21, not in the repo) = brown-out level 2.7 V typical in the ATmega328P datasheet |
| C14 | Steering curve on a free road | outer wheel 190 → 210; inner wheel 190 → 100 at about 47 %, held at 100, then 0 from 70 %; never negative | code (computed) | `Robot::drive()` with `CRUISE_SPEED`, `TURN_SPEED`, `MIN_PWM` |
| C15 | Speed control on D7 | D7 has no hardware PWM; Timer2 interrupts switch it in step with ENB on D3 (Timer2 at about 980 Hz) | code | `Motors.cpp`, `writeEnable()`, `TIMER2_OVF_vect`, `TIMER2_COMPA_vect` |
| C16 | Keeps its side | changes the side it goes around something only if the other side has more than 15 cm more room | code | `Robot.cpp`, `SIDE_MARGIN_CM`, `chooseSide()` |
| C17 | End of a tight turn | two readings in a row of at least 50 cm ahead | code | `Robot::updateTurn()`, `clearCount_`, `CLEAR_CM` |
| C18 | Accuracy of the 5 V reading | about ±10 %: the internal reference is 1.0 to 1.2 V | datasheet | ATmega328P datasheet, internal bandgap reference; comment in `FloorLog.cpp` |
| H1 | First version | slow down at 50 cm, stop at 25 cm, back up, look left and right standing still, turn on the spot with one wheel backwards | code | `git show c64dad3:README.md`; `c64dad3:robot-firmware/config.h` (`SLOW_CM` 50, `STOP_CM` 25); `c64dad3:robot-firmware/Robot.cpp` (`setSpeeds(-turnSpeed, turnSpeed)`) |
| H2 | Before the power code (commit `f21cd9b`) | a restart or a silent sonar ended in `WAIT_START`, waiting for a new hand wave; no motor limit; no watchdog | code | `git show f21cd9b:robot-firmware/Robot.cpp` (`stopIfSilent()`, "a hand wave works again once the sonar does"); no `Power.cpp` in `git ls-tree f21cd9b` |

## Wiring and hardware

| # | Fact | Value | Label | Source |
|---|---|---|---|---|
| W1 | Pins | ENA D7, IN1 D6, IN2 D5, ENB D3, IN3 D4, IN4 D2, servo D11, Trig D13, Echo D12 | code | `config.h`, `PIN_*` |
| W2 | Power path | battery → switch → L298N +12V and the Uno DC jack; L298N 5V+ → a V pin of the shield; servo and sonar powered from the shield | observed | measured pin by pin and checked on photos, 2026-12 |
| W3 | Parts | Arduino Uno clone (CH340 USB chip), Sensor Shield v5.0, L298N, SG90 servo, HC-SR04, two TT gear motors, 6 × AA holder | observed | the robot and its photos |
| W4 | D13 is also the L light | the Uno board connects its L LED to D13 | datasheet | Arduino Uno Rev3 schematic |

## Measured on the robot

| # | Fact | Value | Label | Source |
|---|---|---|---|---|
| M1 | Floor drives with the power code (oldest first) | 20 s+ / 1 restart · 40 s+ / 3 · 10 s+ / 20 · 60 s+ / 11; sonar lost 0 in all; lowest 5V 2.78 / 2.75 / 2.75 / 2.75 V | measured | `l` on 2026-12-22, raw output below. The time of the 3rd drive is too short: before commit `e775595` each restart lost up to 10 s |
| M2 | The robot kept moving through those restarts | "kept moving with little pauses" | observed | the owner, 2026-12-22 |
| M3 | Before the power code it stopped for good | "it stops moving completely after 40 s barely" | observed | the owner, 2026-12-22; the code at `f21cd9b` waited for a hand wave after any restart |
| M4 | Block test, carbon AA batteries | nothing moves: 0 restarts, 4.95 V · head only: 0, 4.15 V · wheels only (in the air): 2, 2.75 V · wheels + head: 28, 2.75 V, not finished · hard starts: not reached | measured | `tools/blocktest`, `r` on 2026-12-22, raw output below |
| M5 | Sonar on the bench | 38–39 cm, 10 readings in a row | measured | `d` on 2026-12-22 |
| M6 | Batteries used for M1 and M4 | 6 × AA, labelled "CARBON BATTERY" (R6P) | observed | photo of the battery holder, 2026-12 |
| M7 | Earlier floor test (Dec 2–3, older code) | straight drive and quarter turns, 4 runs finished | observed + measured | the floor-test log `l` at the time; the previous README "Status" table |
| M8 | Driving with the 50° sweep | "they are good", then "it's all good" apart from the restarts | observed | the owner, 2026-12-21 and 2026-12-22 |

## Not used in the README

| What | Why |
|---|---|
| Simulated-room results (for example "54 s, 14 m, 13 light touches" in the previous README) | The simulator ran on the Uno from a scratch folder. It is not in this repo, so nobody can re-run it. |
| "The 5 V line fell to 2.9 V" (previous README) | Superseded by M1 (2.75 V). |
| `turnms`, `uturnms` as turn angles | Never checked at the current turn speed. |

## Raw output

### M1: `l` on 2026-12-22

```
Last drives and floor tests, oldest first:
- drove by itself for 20 s or a bit more, restarts 1, sonar lost 0, lowest 5V line 2.78 V
- drove by itself for 40 s or a bit more, restarts 3, sonar lost 0, lowest 5V line 2.75 V
- drove by itself for 10 s or a bit more, restarts 20, sonar lost 0, lowest 5V line 2.75 V
- drove by itself for 60 s or a bit more, restarts 11, sonar lost 0, lowest 5V line 2.75 V
```

### M4: block test `r` on 2026-12-22

```
Power test: interrupted (battery off or x)
part                        time  restarts  lowest 5V  finished
1 nothing moves            10 s  0         4.95 V     yes
2 head sweeps              30 s  0         4.15 V     yes
3 wheels steady            30 s  2         2.75 V     yes
4 wheels steer + head      30 s  28         2.75 V     no
5 wheel kicks, hard start  20 s  0         -        no
```
