# Mecanum Wheel Robot firmware

Firmware for the Hawkridge mecanum wheel robot: ESP32-S3-DevKitC-1, two TB6612FNG motor drivers, four TT 1:48
gearmotors on 60 mm mecanum wheels and a 2S battery divider. The board runs its own Wi-Fi access point and serves a
joystick page, so the robot is driven from a phone browser (no internet, cloud or app). Written by Hawkridge from
`docs/firmware-spec.md`. Only the Espressif Arduino core is needed (no extra libraries). MIT licence (`LICENSE`).

The firmware is compile- and unit-tested and simulated; it has not yet run on a built robot.

## Files

| Path | What it is |
|---|---|
| `mecanum/mecanum.ino` | pins, ADC, PWM, NVS, Wi-Fi access point and web server; maps inputs and outputs only |
| `mecanum/mecanum_logic.h` | all behaviour: states, mixing, speed limit, trims, ramps, duty cap, battery checks, arming, tokens, link timeout, bench tests, console and web API |
| `mecanum/web_page.h` | the joystick page served at http://192.168.4.1/ (one HTML file, no internet needed) |
| `mecanum/config.h` | every constant and the setting defaults |
| `mecanum/pins.h` | ESP32-S3 pin map (same as `docs/wiring.svg`) |
| `host-tests/` | native unit tests (`make -C firmware/host-tests`), `mutate.sh`, and `serve_page.py` + `api_server.cpp` to try the page on a computer |
| `wokwi/` | Wokwi simulation (`diagram.json`, `wokwi.toml`) |
| `.github/workflows/firmware.yml` | CI: host tests, sanitizers, mutation check, compile for the ESP32-S3 |

## Build and flash

Battery switch off, USB cable in the board's **UART** port (not the one marked USB).

```
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.13
arduino-cli compile --fqbn esp32:esp32:esp32s3 firmware/mecanum
arduino-cli upload -p <port> --fqbn esp32:esp32:esp32s3 firmware/mecanum
```

Arduino IDE: add the URL above under Preferences > Additional boards manager URLs, install "esp32 by Espressif
Systems" 3.3.13, open `mecanum/mecanum.ino`, choose Tools > Board > esp32 > "ESP32S3 Dev Module", keep the default
settings (USB CDC On Boot: Disabled) and upload. Serial monitor: 115200 baud, newline. The port is a CP210x or CH343
USB-UART chip (`/dev/ttyUSB0`, `/dev/ttyACM0` or a COM port).

## Behaviour in short

- Boot: both drivers off (STBY LOW, duty 0) before anything else. The robot starts in `IDLE`, disarmed.
- Wi-Fi: there is no default password. Type `wifi <password>` (8-63 characters) on the serial console; the board then
  starts the access point `Mecanum-XXXX` and prints its name (never the password). `wifi off` removes it.
- Driving: join the access point, open http://192.168.4.1/, tick ARM and use the left stick (forwards / sideways)
  and the right pad (turn). The page sends a command every 50 ms. Only one phone can be armed at a time.
- Stops: STOP on the page or `stop` on the console (always accepted, brake at once). No valid command for 300 ms
  (phone out of range, page closed, screen off) stops and disarms the robot. Leaving or hiding the page sends a stop.
- Battery: the motor duty is capped so the TT motors see at most 6 V from the 2S pack. Under 4.0 V at the divider
  (switch off, USB only) the motors cannot run. Under 6.6 V at boot or under 6.4 V for 2 s the robot goes to
  `LOW_BATT` until reset. The 2S BMS between the pack and the robot is the hard limit.
- Status LED (on-board RGB): white breathing = no Wi-Fi password, blue breathing = idle, green = armed, green
  blinking = driving, cyan = bench test, red fast blink = low battery.

## Console commands (115200 baud, newline, max 72 characters)

| Command | What it does |
|---|---|
| `help`, `status`, `get` | command list; state, battery, duty limit, speed, armed, last stop reason; settings |
| `stop` | stop at once (any state) |
| `wheel <FL/FR/RL/RR> <pct> <ms>` | run one wheel, -100..100 %, 1..1000 ms (idle only, battery on) |
| `drive <fwd> <right> <turn> <ms>` | run the mixing with speed limit and trims, 1..2000 ms |
| `pattern square` | forward, right, back, left at 40 % (times speed limit and trims), 0.8 s each |
| `set <name> <value>`, `save` | change a setting (idle only), store all settings |
| `wifi <password>`, `wifi off` | set or remove the access point password (console only) |

Settings: `speed` 20..100 (default 60), `accel` 50..2000 %/s (300), `decel` 50..4000 %/s (600), `trim_fl`,
`trim_fr`, `trim_rl`, `trim_rr` 80..100 (100), `inv_fl`, `inv_fr`, `inv_rl`, `inv_rr` 0/1 (0). The web page has the
same bench tests and settings under "Test and settings".

## Tests

```
make -C firmware/host-tests                      # native unit tests, no board
bash firmware/host-tests/mutate.sh               # every seeded bug must make the tests fail
python3 firmware/host-tests/serve_page.py 8080   # the real page + robot logic on http://127.0.0.1:8080/
```

`serve_page.py` builds `api_server.cpp` (the same `mecanum_logic.h` the board runs, on your computer's clock) and
serves the page, so you can try the stick, ARM, STOP and the link timeout in a desktop browser. Nothing moves.

## Simulation (Wokwi)

`wokwi/diagram.json` has the ESP32-S3-DevKitC-1, a knob on the battery input (about 7.4 V at the start) and one LED
on each of the 12 driver inputs and on STBY. Build with `--output-dir firmware/build` (see `wokwi/wokwi.toml`), open
the folder in Wokwi for VS Code and type `wifi <password>` in the serial monitor. Wokwi has no TB6612FNG, no DC
gearmotor and no mecanum wheel, so the LEDs stand in for the driver inputs. Wokwi's Wi-Fi guide describes station
mode (joining its Wokwi-GUEST network), and reaching a web server inside the simulation needs its private gateway;
access-point mode is not described. The robot only runs as an access point, so the web page is tested with
`serve_page.py` instead.
