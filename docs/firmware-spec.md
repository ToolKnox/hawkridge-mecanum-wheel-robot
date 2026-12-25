# Mecanum wheel robot: firmware specification

Status: design spec for the firmware card. The firmware card writes the code from this file only (no other mecanum
or robot-car code is read). Licence: MIT. Board: ESP32-S3-DevKitC-1 v1.1 (ESP32-S3-WROOM-1, N8R2/N8R8/N16R8 all
fine), FQBN `esp32:esp32:esp32s3` (arduino-cli, Espressif Arduino core `esp32:esp32`, the version already in the
shared toolchain, 3.3.13; pin it in the compile log and in `.github/workflows/firmware.yml`). Libraries: core only
(`WiFi`, `WebServer`, `Preferences`, `esp_task_wdt`, LEDC); the on-board RGB LED uses the core's `rgbLedWrite()`.
Sources: docs/sources.md S17/S17a/S17b (board), S7/S7a (driver), S20 (TT motor), S21 (wheels), S22 (pack).

The robot is driven from a phone: the board runs its own Wi-Fi access point and serves a joystick page. Nothing
needs the internet, a cloud or an app store app.

## 1. Pin map (single source: `cad/wiring.py`, checked against this table)

| GPIO | Signal | Connects to | Mode |
|---|---|---|---|
| GPIO1 | `VBAT` | divider 33 k (top, from switched battery) / 10 k (to GND), 100 nF to GND | ADC1_CH0, 11 dB, VBAT = mV x 43 / 10 |
| GPIO4 | `F_AIN1` | front driver AIN1 (front-left motor) | OUTPUT |
| GPIO5 | `F_AIN2` | front driver AIN2 (front-left motor) | OUTPUT |
| GPIO6 | `F_PWMA` | front driver PWMA (front-left speed) | LEDC 20 kHz, 10 bit |
| GPIO7 | `F_BIN1` | front driver BIN1 (front-right motor) | OUTPUT |
| GPIO15 | `F_BIN2` | front driver BIN2 (front-right motor) | OUTPUT |
| GPIO16 | `F_PWMB` | front driver PWMB (front-right speed) | LEDC 20 kHz, 10 bit |
| GPIO17 | `R_AIN1` | rear driver AIN1 (rear-left motor) | OUTPUT |
| GPIO18 | `R_AIN2` | rear driver AIN2 (rear-left motor) | OUTPUT |
| GPIO8 | `R_PWMA` | rear driver PWMA (rear-left speed) | LEDC 20 kHz, 10 bit |
| GPIO9 | `R_BIN1` | rear driver BIN1 (rear-right motor) | OUTPUT |
| GPIO10 | `R_BIN2` | rear driver BIN2 (rear-right motor) | OUTPUT |
| GPIO11 | `R_PWMB` | rear driver PWMB (rear-right speed) | LEDC 20 kHz, 10 bit |
| GPIO12 | `STBY` | STBY of both drivers (one wire to each) | OUTPUT, LOW at boot (200 k pull-down in each driver, S7a) |
| GPIO38 | `RGB` | on-board addressable RGB LED (v1.1; many clones use GPIO48: constant `RGB_PIN`) | status colour |

Pins avoided on purpose: strapping pins GPIO0, GPIO3, GPIO45, GPIO46 (S17b); GPIO19/20 (native USB); GPIO35-37
(octal PSRAM on R8 modules); GPIO43/44 (USB-UART console); GPIO47/48 (1.8 V on R8V/R16V chips). VBAT is on ADC1,
which keeps working while Wi-Fi is on.

Driver channels: front driver A = front-left (FL), B = front-right (FR); rear driver A = rear-left (RL), B =
rear-right (RR). "Forward" for a motor is IN1 = HIGH, IN2 = LOW and must turn its wheel so the robot would move
forwards; `INV_FL`, `INV_FR`, `INV_RL`, `INV_RR` (0/1) flip one motor whose leads are swapped (left and right motors
face opposite ways, so expect the guide's direction check to need some of them, or a lead swap). Brake = IN1 = IN2 =
HIGH with PWM full; coast = PWM 0. "Stop" in this spec means brake all four for `BRAKE_MS`, then coast and `STBY`
LOW.

## 2. Safe defaults

- First lines of `setup()`, before Serial, Wi-Fi or ADC: `STBY` LOW, all four PWM channels attached at duty 0, all
  INx LOW.
- Motors only turn in `DRIVE` (fresh joystick commands from the armed client) and `TEST` (bench commands with a
  time limit). Every other state forces stop + `STBY` LOW on entry and in every loop.
- Motor voltage cap: TT motors are 3-6 V parts (S20) on a 2S pack (6.0-8.4 V). Duty limit
  `duty_max = min(1023, floor(1023 x V_MOTOR_MAX / VBAT))` with `V_MOTOR_MAX = 6.0 V`, recomputed every 100 ms from
  the filtered VBAT. If VBAT reads below 4.0 V (divider fault, or USB only), `duty_max = 0`, arming and tests are
  refused with `ERR vbat`.
- Low battery: VBAT < 6.6 V at boot -> `LOW_BATT`. VBAT < 6.4 V for 2 s in any state -> `LOW_BATT` (stop, stays
  until reset). The 2S BMS between the pack and the robot (guide step 8) is the hard limit; this is the soft one.
- Link loss: in `DRIVE`, no valid drive command for `CMD_TIMEOUT_MS = 300` -> stop at once (no ramp), disarm,
  reason `link`. A client that disconnects is the same as a lost link.
- Watchdog: task watchdog on the control task, 1 s timeout, panic = reset; after a reset the robot is in `IDLE`,
  disarmed. Arming never survives a reset.
- Stored settings (NVS via `Preferences`): speed limit, trims, motor inversions, ramp rates, the Wi-Fi password.
  Writes only on `save` and `wifi` (never in the control loop).

## 3. Timing and inputs

- Control loop: fixed period `LOOP_MS = 5` (200 Hz), non-blocking. Web handling runs in its own task (section 8)
  and never blocks the control step. No `delay()` outside `setup()`.
- VBAT: read every 100 ms, exponential filter alpha = 1/8.
- All timers use `uint32_t` and `now - start >= interval` (correct across the `millis()` wrap).

## 4. States

| State | Entry | Motors | RGB | Leaves to |
|---|---|---|---|---|
| `IDLE` | boot, disarm, stop, link loss, end of a test | off, STBY LOW | blue breathing 1 Hz (no Wi-Fi password: white breathing) | `arm` from a client -> `ARMED`; `drive`/`wheel`/`pattern` bench command -> `TEST`; VBAT low -> `LOW_BATT` |
| `ARMED` | `arm` accepted | off until a non-zero command, STBY LOW | green solid | non-zero drive command -> `DRIVE`; `disarm`/`stop` -> `IDLE`; no command for `CMD_TIMEOUT_MS` -> `IDLE` (reason `link`) |
| `DRIVE` | non-zero command while armed | mixing + ramp (section 5), STBY HIGH | green blink 4 Hz | all-zero command and wheels ramped to 0 -> `ARMED`; `stop`/`disarm` -> `IDLE`; timeout -> `IDLE` (reason `link`) |
| `TEST` | bench command in `IDLE` | the command, ramped, then stop | cyan | end of its time -> `IDLE`; `stop` -> `IDLE` |
| `LOW_BATT` | section 2 | stop | red blink 8 Hz | none (switch off, charge) |

Priority inside one loop: stop request (web STOP, console `stop`) > low battery > link timeout > state logic. A stop
request brakes at once (no ramp).

## 5. Drive math: mixing, normalisation, limits, ramp

Inputs from the joystick: `fwd` (+ = forwards), `right` (+ = strafe to the right), `turn` (+ = clockwise seen from
above), each an integer -100..100 (%). Wheel order FL, FR, RL, RR. The wheels are mounted so the rollers on top form
an X seen from above (FL and RR one hand, FR and RL the other; `cad/params.py` `WHEELS`). For that layout:

```
FL = fwd + right + turn
FR = fwd - right - turn
RL = fwd - right + turn
RR = fwd + right - turn
```

(`cad/checks/geometry_check.py` check 5 drives these four rim speeds through the roller constraints of the CAD
wheels and gets pure forward, pure right strafe and pure clockwise turn.)

1. Normalise: `m = max(|FL|, |FR|, |RL|, |RR|)`; if `m > 100`, scale all four by `100 / m` (keeps the direction).
2. Speed limit: multiply by `SPEED_PCT / 100` (tuning value, default 60).
3. Trim: multiply each wheel by its `TRIM_xx / 100` (80..100, default 100) to correct a drift the builder measures.
4. Ramp: each wheel's output moves towards its target by at most `ACCEL_PCT_S x LOOP_MS / 1000` when the magnitude
   grows and `DECEL_PCT_S x LOOP_MS / 1000` when it shrinks (defaults 300 and 600 %/s). A sign change passes through
   0 (it is a shrink to 0, then a growth). Stop requests and timeouts skip the ramp.
5. Output: sign -> INx (after `INV_xx`), magnitude -> duty = round(|pct| x duty_max / 100). A wheel at 0 % coasts.
   STBY HIGH while any wheel output is non-zero in `DRIVE`/`TEST`.

Expected speed at `SPEED_PCT = 100` and the 6 V cap: TT 1:48 about 200 rpm at 6 V no load (S20), 60 mm wheel ->
about 0.63 m/s forwards; strafing is slower (roller losses).

## 6. Arming and the drive command

- One client drives at a time. `POST /api/arm` in `IDLE` returns `{"token":"<8 hex>"}` (random from
  `esp_random()`) and enters `ARMED`; while armed, a second `arm` gets `ERR busy`.
- `GET /api/drive?f=<fwd>&r=<right>&t=<turn>&s=<seq>&k=<token>`: integers -100..100, `seq` 0..65535 increasing
  (mod 65536; an older or repeated `seq` is ignored, so a late packet cannot undo a newer one). Wrong token: `ERR
  token`, ignored. Out of range: `ERR range`, ignored (does not refresh the timeout).
- The page sends a drive command every `CMD_PERIOD_MS = 50` while armed (also when the stick is centred, as a
  keep-alive with zeros) and `stop` when the page is hidden, unloaded or the STOP button is pressed.
- `POST /api/disarm?k=<token>` -> `IDLE`. `POST /api/stop` (no token) is accepted from any client in every state.

## 7. Bench tests (no phone needed for the stick, used by the guide's first start)

Accepted only in `IDLE` (`ERR busy` otherwise), refused with `ERR vbat` below 4.0 V; each ends in `IDLE`:

- `wheel <FL|FR|RL|RR> <pct> <ms>`: one wheel, pct -100..100, ms 1..1000 (direction check per wheel).
- `drive <fwd> <right> <turn> <ms>`: the mixing of section 5 (with speed limit and trims), ms 1..2000.
- `pattern square`: forward, right, back, left at 40 %, `PATTERN_LEG_MS = 800` each, with ramps (a strafe check
  on the floor). Total under 4 s.

## 8. Wi-Fi access point and web page

- AP SSID `Mecanum-XXXX` (last 2 MAC bytes, hex). There is no default password: the AP starts only after the
  builder has set one with the console command `wifi <password>` (8-63 printable ASCII characters, stored in NVS).
  `wifi off` clears it. The board prints the AP name (never the password) when the AP starts.
- Page at `http://192.168.4.1/` served from flash (one HTML file with inline JS and CSS, no external resources),
  sized for a phone held sideways: a left thumb stick (`fwd`, `right`), a right horizontal slider that springs back
  to the middle (`turn`), ARM switch, a large STOP button, speed limit slider, and a status line (state, VBAT,
  `duty_max`, commands per second, last stop reason). A Test panel offers `wheel`, `drive` and `pattern square`
  (section 7) and the settings (section 10) with Save.
- HTTP API (JSON replies, same rules as the console): `GET /api/status`, `POST /api/arm`, `GET /api/drive`,
  `POST /api/disarm`, `POST /api/stop`, `POST /api/cmd` with body `wheel ...|drive ...|pattern square|save`,
  `POST /api/set` with `name=value` (IDLE only).
- The web server runs in its own task on core 0; the control loop on core 1. Both use the robot object under one
  mutex; the control step never waits on the network.

## 9. Serial console (USB-UART port, 115200 baud, newline-terminated, max `CONSOLE_LINE_MAX = 72` characters)

| Command | Reply |
|---|---|
| `help` | command list |
| `status` | `state=<S> vbat=<V.VV> duty_max=<n> speed=<pct> armed=<0/1> reason=<last stop reason>` |
| `wheel ...` / `drive ...` / `pattern square` | section 7; `OK` / `ERR range` / `ERR busy` / `ERR vbat` |
| `stop` | `OK` (always accepted) |
| `set <name> <value>` / `get` | settings (section 10), range-checked; `OK` / `ERR range` / `ERR ?` |
| `save` | stores settings in NVS |
| `wifi <password>` / `wifi off` | `OK` (restarts the AP) / `ERR len` |

Accepted in `IDLE` only, except `help`, `status`, `get` and `stop` (always). Unknown or over-long lines: `ERR ?`.
The password is never echoed or printed. (72 characters: `wifi ` plus a 63-character password needs 68.)

## 10. Constants (one `config.h`; starred values are settings changeable at run time and stored by `save`)

`LOOP_MS 5`, `V_MOTOR_MAX_MV 6000`, `VBAT_LOW_BOOT_MV 6600`, `VBAT_LOW_RUN_MV 6400`, `VBAT_LOW_FILTER_MS 2000`,
`VBAT_FAULT_MV 4000`, `VBAT_DIV_NUM 43`, `VBAT_DIV_DEN 10`, `CMD_TIMEOUT_MS 300`, `CMD_PERIOD_MS 50`, `BRAKE_MS 50`,
`WHEEL_TEST_MAX_MS 1000`, `DRIVE_TEST_MAX_MS 2000`, `PATTERN_LEG_MS 800`, `PATTERN_PCT 40`, `CONSOLE_LINE_MAX 72`,
`PWM_HZ 20000`, `PWM_BITS 10`, `RGB_PIN 38`; settings: `SPEED_PCT* 60` (20..100), `ACCEL_PCT_S* 300` (50..2000),
`DECEL_PCT_S* 600` (50..4000), `TRIM_FL* TRIM_FR* TRIM_RL* TRIM_RR* 100` (80..100), `INV_FL* INV_FR* INV_RL*
INV_RR* 0` (0/1). Do not name constants `PATH_MAX` or `LINE_MAX` (newlib defines both).

## 11. Tests the firmware card must provide (host, native, no board)

1. Logic in hardware-free headers (e.g. `mecanum_logic.h`): mixing, normalisation, speed limit, trims, ramp,
   duty cap, low-battery filter, state machine `tick(now_ms, inputs) -> outputs`, arm/token/sequence rules, console
   parser. The `.ino` only maps pins, ADC, LEDC, Wi-Fi, web server and NVS.
2. Mixing: the three unit commands give the four wheel signs of section 5 (forward: + + + +; right: + - - +;
   clockwise: + - + -); diagonals (fwd = right = 100) drive only FL and RR; normalisation keeps ratios and caps at
   100; a table of at least 20 random commands against an independent reference formula.
3. Ramp: rise time 0 -> 100 % at 300 %/s within one loop of 333 ms; a sign change passes through 0; stop and
   timeout skip the ramp.
4. Safety: no motor output in `IDLE`/`ARMED` with zero command/`LOW_BATT`; timeout at exactly 300 ms after the last
   valid command (299 ms still driving); stale `seq`, wrong token and out-of-range values do not refresh the timeout;
   a second client cannot arm; `stop` works without a token in every state; bench limits (1000 / 2000 ms, IDLE
   only); duty cap at 6.4 / 7.4 / 8.4 V and refusal below 4.0 V; low battery with the 2 s filter.
5. Parser and web rules: limits, busy states, over-long lines, negative and out-of-range numbers, password length
   and that the password is never printed.
6. `millis()` wrap: arm and drive across 0xFFFFFF00 -> 0x00000100 with `uint32_t` timers; the timeout still fires.
7. A mutation script (sed) proving at least 8 seeded bugs make the tests fail (e.g. one mixing sign, normalisation
   by sum instead of max, ramp skipped on sign change, timeout `>` vs `>=`, stale seq accepted, token not checked,
   duty cap inverted, stop priority below link timeout).
8. Compile log for `esp32:esp32:esp32s3` with the pinned core version; Wokwi `diagram.json` + `wokwi.toml`.

## 12. Simulation (Wokwi)

`board-esp32-s3-devkitc-1`, one potentiometer on the VBAT input (scaled so mid travel reads about 7.4 V), LEDs on
the 12 driver inputs and on STBY. Wokwi has no TB6612FNG, no DC gearmotor and no mecanum wheel; say so in the
simulation notes. The web page can be tested in Wokwi's Wi-Fi gateway only if the firmware card finds it works with
AP mode; otherwise state that the page is tested with the host tests and a desktop browser against a host build of
the request handler.

## 13. Implementation decisions (2026-12-24)

The pin map, states, mixing, limits and commands above are implemented as written. Where the spec left a choice:

1. Bench tests and settings are also accepted from the web page (`/api/cmd`, `/api/set`, as section 8 lists). The
   console needs USB, and USB must not be plugged in while the battery is on (guide step 8), so the guide's wheel,
   strafe and trim checks use the page. The Wi-Fi password stays console-only: `wifi ...` from the web gives `ERR ?`.
2. USB only (VBAT under 4.0 V) is not a low battery: the robot stays in `IDLE` so the password can be set, while arming
   and bench tests answer `ERR vbat`. If VBAT falls under 4.0 V in `DRIVE` or `TEST` (pack switched off), the robot
   stops with reason `vbat`.
3. The 2 s low-battery hold runs on the filtered VBAT (alpha 1/8 every 100 ms). A step from 7.4 V to 6.3 V takes about
   1.8-1.9 s of filter before the hold starts, so `LOW_BATT` comes 3.9 s after the step (measured on the host build;
   host test bound 4.5 s).
4. `pattern square` legs are drive commands of 40 % through the mixing with speed limit and trims (the joystick path),
   so trims tuned with the pattern carry over to driving. `wheel` ignores speed limit and trims (a direction check)
   but applies `INV_xx`.
5. "Stop" brakes for `BRAKE_MS` only when a wheel was turning; a stop or disarm while nothing turns just disarms. The
   end of a bench test is a stop with reason `test`. Stop reasons: `boot`, `stop`, `link`, `disarm`, `lowbatt`,
   `vbat`, `test`.
6. Extra replies: `ERR seq` (repeated or older `seq`, ignored), `ERR disarmed` (drive or disarm while not armed).
   `seq` is newer when `(seq - last) mod 65536` is 1..32767; the first command after `arm` sets the base.
7. Console: CR and LF both end a line and empty lines are ignored (no reply for CR+LF). Over-long lines give one
   `ERR ?` at their end and are discarded; the line buffer is wiped after every line.
8. The web task reads `millis()` after taking the robot mutex, and so does the control step, so a command time stamp is
   never later than the next control step's clock.
9. `GET /api/status` also returns the four wheel outputs in %, valid drive commands per second and all settings.
10. The page sends `stop` with `navigator.sendBeacon` on `pagehide` and when it is hidden, disarms itself when a status
    poll shows the robot no longer armed, and sets the speed slider with `set speed` (works in `IDLE` only).
11. The on-board LED is dimmed to `RGB_BRIGHT` 40/255. ADC attenuation is set for GPIO1 only.
12. Wokwi: the Wokwi Wi-Fi guide describes station mode on its own network only (incoming connections need its
    private gateway), so the page is tested in headless Chromium against `firmware/host-tests/serve_page.py`, a host
    build of `Robot::api()` (report O4-firmware.md).
