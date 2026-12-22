<div align="center">

# ROVERLYNX

### It looks around. It keeps rolling.

A two-wheel robot on an Arduino Uno. Its sonar head sweeps 50° to each side while it drives. It curves around what it sees, and it backs up only when it is stuck. When weak batteries make the Uno restart, it remembers the drive and keeps going.

[Quick start](#quick-start) · [Try it in 5 minutes](#try-it-in-5-minutes) · [Technical overview](docs/overview.md) · [Facts and sources](docs/readme-facts.md) · [Credits](#credits-and-ai-use)

</div>

<p align="center"><img src="assets/readme/hero.jpg" width="480" alt="The ROVERLYNX robot on a desk: a round wooden chassis with two yellow wheels, a 6 × AA battery holder at the back, an Arduino Uno with a sensor shield in the middle, the L298N motor driver, and the HC-SR04 sonar on a servo at the front"></p>

<div align="center">

**±50°** radar sweep in **5** directions · **0** `delay()` calls · **24** settings you can change live · **61 %** flash, **26 %** RAM on an Uno · drove on through **11** restarts in one minute¹

<sub>¹ Measured on the floor on 22 Dec 2026, with carbon AA batteries. Those batteries caused the restarts (§03, §04). Every number on this page has a source in <a href="docs/readme-facts.md">docs/readme-facts.md</a>.</sub>

</div>

---

## 40 seconds. Then nothing.

The robot rolls across the floor. Its head sweeps left and right, and it curves away from what it sees. Then, after about 40 seconds, it stops dead. The wheels are fine. The code builds.

### Now imagine finding out why.

- **There is no screen on the floor**, and no USB cable: the robot runs on batteries.
- **The batteries sag** every time a motor starts. Below about **2.7 V** the Uno restarts, and it forgets that it was driving.
- **The sonar sees ahead, not beside the wheels.**
- **The kit is wired its own way.** The left motor's speed pin sits on D7, which has no PWM.

**ROVERLYNX looks around while it drives, logs every drive in EEPROM, and drives on after a restart until you switch it off.**

This is what the robot wrote down over its next four drives, after the fix in §03:

```
Last drives and floor tests, oldest first:
- drove by itself for 20 s or a bit more, restarts 1, sonar lost 0, lowest 5V line 2.78 V
- drove by itself for 40 s or a bit more, restarts 3, sonar lost 0, lowest 5V line 2.75 V
- drove by itself for 10 s or a bit more, restarts 20, sonar lost 0, lowest 5V line 2.75 V
- drove by itself for 60 s or a bit more, restarts 11, sonar lost 0, lowest 5V line 2.75 V
```

<sub>Raw output of `l`, 22 Dec 2026. The third drive lasted longer than 10 s: before the fix in §04, each restart lost up to 10 s of the count.</sub>

---

## 01 · Look around. Keep rolling.

<p align="center"><img src="assets/readme/diagram-sweep.svg" width="100%" alt="Top view of the robot with five look directions: ahead, 25 degrees and 50 degrees to each side. Ahead it slows down from 75 cm and turns tightly at 30 cm; at 25 degrees it steers from 60 cm, hard at 28 cm; at 50 degrees it steers from 35 cm, hard at 18 cm"></p>

- **The head never stops.** It looks ahead, half left, left, half left, ahead, half right, right, half right, and starts again.
- **Every look updates the steering.** Each near thing pushes the robot away from it, harder when it is closer.
- **It keeps its side.** It changes the side it goes around something only if the other side has more than **15 cm** more room, so it does not swing left and right.

<table>
<tr>
<td width="50%" align="center"><img src="assets/readme/diagram-before-stop-look.svg" alt="Before: drive straight with the head fixed, stop at 25 cm, back up every time, look left and right standing still, turn on the spot with one wheel backwards"><br><b>Before</b><br><sub>The first version (commit <code>c64dad3</code>): stop, back up, look, turn.</sub></td>
<td width="50%" align="center"><img src="assets/readme/diagram-after-radar.svg" alt="Now: drive while the head sweeps plus or minus 50 degrees, slow down and curve away from 75 cm, turn on one standing wheel at 30 cm, roll on when 50 cm is free, back up only when stuck"><br><b>Now</b><br><sub>Look while driving, curve away, keep rolling.</sub></td>
</tr>
</table>

---

## 02 · Curve first. Reverse last.

<p align="center"><img src="assets/readme/diagram-steering.svg" width="100%" alt="Chart of wheel speed against steering strength: the outer wheel rises from 190 to 210, the inner wheel falls from 190 to 100, is held at 100, and stands still from 70 percent; it never goes below zero"></p>

While it drives, **no wheel ever runs backwards**. To steer, the inner wheel slows down, down to standing still. At 30 cm it turns on that standing wheel until it reads **50 cm free twice in a row**.

| Situation | What the robot does |
|---|---|
| Something ahead within 75 cm | slows down from 190 to 145 and curves away |
| Something ahead within 30 cm | turns on one standing wheel, pushing harder (up to 255) the longer it takes |
| Something at the side within 35 cm (18 cm: hard) | steers away from it |
| Front distance unchanged for 2.5 s, or under 8 cm twice | **backs up**, looks left and right, then turns |
| A tight turn longer than 4 s | **backs up**: no way out here |
| Both sides closer than 35 cm after backing up | turns around |

```mermaid
flowchart LR
  W["WAIT_START<br/>motors off"] -->|"g or hand wave"| C["CRUISE<br/>head sweeps, robot curves"]
  C -->|"ahead under 30 cm"| T["TURN<br/>on one standing wheel"]
  T -->|"50 cm free, twice"| C
  C -->|"stuck 2.5 s, or under 8 cm"| B["BACKUP<br/>the only reverse"]
  T -->|"longer than 4 s"| B
  B --> SL["SCAN_LEFT"] --> SR["SCAN_RIGHT"]
  SR -->|"one side open"| T
  SR -->|"both sides under 35 cm"| U["U_TURN"]
  U -->|"50 cm free, twice"| C
  C -->|"sonar silent"| W
  W -.->|"restart during a drive (after 2 s),<br/>or the sonar answers again"| C
  X["any state"] -->|"x"| S["STOPPED"]
  S -->|"g"| C
```

<sub>The state machine in <a href="robot-firmware/Robot.h"><code>Robot.h</code></a>. A ninth state, <code>TEST</code>, runs the test commands.</sub>

---

## 03 · Batteries sag. It drives on.

<p align="center"><img src="assets/readme/diagram-power.svg" width="100%" alt="The Uno's 5 V line: full power above 4.0 V, the motor limit drops between 4.0 and 2.7 V but never below PWM 110, the Uno restarts below 2.7 V. After a restart during a drive: a note in RAM, a 2 second rest, then the drive goes on with 35 PWM less. Measured: 4.95 V with nothing moving, 4.15 V with the head only, 2.75 V with the wheels"></p>

| | Before (commit `f21cd9b`) | Now |
|---|---|---|
| The Uno restarts during a drive | waits for a new hand wave: the robot "stops moving completely" | rests **2 s**, then drives on with **35** PWM less |
| The 5 V line drops below 4.0 V | nothing | the motor limit drops, never below PWM **110** |
| The program hangs | stays hung | the watchdog restarts the Uno after **1 s** |
| The sonar stops answering | waits for a new hand wave | stops, then drives on when the sonar answers again |

**On the floor:** in four drives with carbon AA batteries, the robot drove on through **1, 3, 20 and 11** restarts. Its owner saw it "kept moving with little pauses". The 5 V line still fell to **2.75 V**: the code works around weak batteries, but it does not fix them.

The note survives a restart because it sits in a part of RAM that the start-up code does not clear ([`Power.cpp`](robot-firmware/Power.cpp)). Switching the battery off clears it, so a normal power-up still waits for the start signal.

---

## 04 · No screen on the floor. A log in EEPROM.

Plug USB in after a drive and send `l`. The robot prints its last **16** drives: how long, how many restarts, how many sonar dropouts, and the lowest 5 V reading. The time count survives restarts too.

When the log showed restarts, a second tool found the cause. The **block test** ([`tools/blocktest`](robot-firmware/tools/blocktest/blocktest.ino)) runs on a block, with the wheels in the air. It runs the head and the wheels separately, and logs the restarts in each part:

<p align="center"><img src="assets/readme/plot-blocktest.svg" width="100%" alt="Block test with carbon AA batteries: nothing moves, 0 restarts, 4.95 V; head sweeps, 0, 4.15 V; wheels steady, 2 restarts, 2.75 V; wheels steering with the head, 28 restarts, 2.75 V; hard starts, not reached"></p>

**The head is not the problem. The batteries are.** Even wheels spinning freely in the air made the Uno restart. How to run the test: [docs/overview.md](docs/overview.md#power-test-on-a-block).

---

## 05 · Wired as it is.

<p align="center"><img src="assets/readme/diagram-wiring.svg" width="100%" alt="Wiring: the 6 × AA battery goes through a switch to the L298N +12V and to the Uno's DC jack. Six wires from the Uno to the L298N: ENA D7, IN1 D6, IN2 D5, ENB D3, IN3 D4, IN4 D2. The L298N 5V+ goes to a V pin of the shield. The servo on D11 and the sonar on D13 and D12 take power from the shield"></p>

- **The code follows the wiring.** Every pin is in one file, [`config.h`](robot-firmware/config.h).
- **D7 has no PWM hardware**, so [`Motors.cpp`](robot-firmware/Motors.cpp) makes its PWM with Timer2 interrupts, in step with ENB on D3. Both wheels get the same kind of signal.

| Situation | USB | Battery |
|---|---|---|
| Upload, bench tests | plugged in | **OFF** |
| Drive on the floor | **unplugged** | ON |

**Never have USB and the battery on together.** The L298N's 5V+ wire joins the two supplies. Every pin with its wire colour: [docs/overview.md](docs/overview.md#wiring).

---

## 06 · Tune it live.

**17** serial commands and **24** settings, at 115200 baud. The robot prints its state **5** times per second. This is what it says when you plug it in:

```
=== ROBOT BOOT ===
Built Dec 22 2026 11:54:35
If this appears while driving, the Uno reset: power problem
Settings: config.h (nothing saved in EEPROM)
Waiting for g or a hand wave. h = help
[STOPPED] front=400 L=0 R=0 mV=4913
```

<sub>`front`: distance ahead in cm (400 = nothing in range). `L`, `R`: motor PWM from -255 to 255. `mV`: the 5 V line.</sub>

| Command | What it does |
|---|---|
| `g` · `x` | start · emergency stop, works at any time |
| `d` | 10 sonar readings |
| `s` · `c` | sweep the head · center it |
| `l` | the drive log |
| `p` · `set <name> <value>` · `save` | list the settings · change one · keep them after power-off |

<details>
<summary><b>All commands and all 24 settings</b></summary>

See [docs/overview.md](docs/overview.md#serial-commands): the motor tests (`tl`, `tr`, `tb`, `rl`, `rr`, `ru`), the floor test (`f`), and every setting with its value, range and meaning.

</details>

---

## Quick start

Windows 11, [arduino-cli](https://arduino.github.io/arduino-cli/) 1.6.0, the robot connected by USB with the **battery OFF**.

```powershell
git clone https://github.com/ymhamdi/ROVERLYNX.git
cd ROVERLYNX
arduino-cli core update-index
arduino-cli core install arduino:avr
arduino-cli lib install Servo
arduino-cli board list
arduino-cli compile --fqbn arduino:avr:uno --warnings all robot-firmware
arduino-cli upload -p COM5 --fqbn arduino:avr:uno robot-firmware
```

Use the port that `board list` shows instead of `COM5`. The build prints four "unused parameter" warnings from Arduino's own `new.cpp`, none from this project. If the port is busy, close the Arduino IDE serial monitor.

### Try it in 5 minutes

`serial.ps1` opens the port, sends commands, prints the answers and **always closes by itself**. Opening the port restarts the Uno, so each step starts with the boot banner.

```powershell
$serial = "robot-firmware\tools\serial.ps1"
powershell -ExecutionPolicy Bypass -File $serial -Port COM5 -Send "d" -Seconds 5
```

1. **`d`, battery OFF.** Move your hand in front of the sonar. The 10 distances follow it.
2. **`-Send "s"`.** The head looks left, right, then ahead. It turns 50° each way.
3. **`-Send "p"`.** The 24 settings, each with its range.
4. **On the floor.** Unplug USB, switch the battery ON, wait 3 s. Hold your hand closer than 10 cm to the sonar for about a second, then take it away. Watch the head sweep while the robot curves around things. Switch the battery off to stop it.
5. **`-Send "x; l"`, battery OFF.** The last line is your drive: its time, its restarts and its lowest 5 V reading.

---

## Labelled honestly

| What you see | What it really is |
|---|---|
| The photo | the real robot, December 2026 |
| Diagrams in §01, §02, §03, §05 | drawn for this page from the values in `config.h` and the code. The steering chart is **computed** from `Robot::drive()`, not measured |
| Floor drives: restarts, 2.75 V | **measured** by the robot's own firmware and read with `l`. The 5 V reading is accurate to about ±10 % |
| Block test | **measured** once, carbon AA batteries, wheels in the air |
| "stops moving completely", "kept moving with little pauses" | **observed** by the owner, with no log |
| Simulation | **none on this page.** A simulator was used during development, but it is not in this repo, so its results are left out |

Everything measured on this page ran on the real robot. Nothing on this page is simulated or made up.

## Limits

- **Carbon AA batteries cannot run the motors.** They make the Uno restart even with the wheels in the air. Alkaline, NiMH or Li-ion cells should fix this, but **that is not tested yet**.
- **No automated tests.** The checks are the build, the robot's test commands and the block test.
- **The sonar cannot see beside the wheels**, so a box corner can still brush the robot's side.
- **During a drive, the reset button or opening the serial port also makes it drive on.** A very short battery off and on may too (not tested).
- **Not checked at the current turn speed:** the turn times of `rl`, `rr` and `ru`, and the U-turn on the floor.

---

## Credits and AI use

- **Built on:** the Arduino AVR core 1.8.8 (with its EEPROM library), the Servo library 1.3.0, and [arduino-cli](https://arduino.github.io/arduino-cli/) 1.6.0.
- **Hardware:** generic kit parts: an Arduino Uno clone, a Sensor Shield v5.0, an L298N, an SG90 servo, an HC-SR04 sonar and two TT gear motors.
- **AI use:** the firmware, the tools, the diagrams and this README were written with **Claude Code** (Anthropic), and tested by the team on the real robot. Every number was checked against the code or a log: [docs/readme-facts.md](docs/readme-facts.md).
- Not affiliated with or endorsed by Arduino.

## Team

**Youssef Mhamdi** · **Anis Messaoudi**

## Documentation

| Doc | What |
|---|---|
| [`docs/overview.md`](docs/overview.md) | Wiring with wire colours, power rules, build, every command and setting, the hardware checklist, the block test, troubleshooting |
| [`docs/readme-facts.md`](docs/readme-facts.md) | The source of every number on this page, with the raw robot logs |
| [`robot-firmware/config.h`](robot-firmware/config.h) | Every pin and default value |

## Layout

```
.
├── robot-firmware/   # the Arduino sketch: config.h, Robot, Motors, Sonar, Scanner, Power, Console, Settings, FloorLog
│   └── tools/        # serial.ps1 (a serial session that always ends), blocktest/ (power test on a block)
├── docs/             # overview.md (the technical details), readme-facts.md (the sources)
├── assets/readme/    # the images on this page
└── LICENSE           # MIT
```

License: [MIT](LICENSE).
