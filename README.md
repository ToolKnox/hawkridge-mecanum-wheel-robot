# Mecanum Wheel Robot - Phone-Driven Omnidirectional Platform

![CAD render of the assembled mecanum wheel robot: four mecanum wheels, ESP32-S3 board at the front, battery under its strap, motor drivers on the deck](renders/cover.png)

A four-wheel robot on mecanum wheels that drives forwards, sideways, diagonally and spins on the spot without any steering. You drive it from your phone's browser: the ESP32-S3 board runs its own Wi-Fi access point and serves a joystick page, so there is no app to install and no cloud. Four TT 1:48 gearmotors turn 60 mm mecanum wheels through two TB6612FNG drivers, powered by a 2S 7.4 V Li-ion pack through a 2S protection board (BMS). The robot is about 195 x 198 mm, 65 mm tall and about 610 g with a 2 x 18650 pack.

Designed by Hawkridge. The printed parts and firmware are new and have not yet been printed or built; the firmware is compile- and unit-tested and simulated. A Hawkridge original design.

## Install and build guide

The firmware is in `firmware/mecanum/` (written by Hawkridge, MIT licence; `firmware/README.md` lists every setting, console command and web API call). It compiles for the ESP32-S3 and passes its host unit tests in `firmware/host-tests/` (GitHub Actions runs both on every change), but it has not been run on a physical build yet. The print files (STL, already in print orientation) are in `print-files/`; the CadQuery source of every part is in `cad/` with all dimensions in `cad/params.py`, and STEP files of every part and of the whole robot are in `cad/out/step/`. Paths in the guide below are relative to this repository.

### What to check on your first build

1. Wheel spacing: each wheel must turn freely about 3 mm away from its motor (a 3 mm hex driver is the gauge,
   step 4), and must not touch the two screw heads on the motor. Wheels with a long hub may need the hub shortened or a thin washer.
2. Wheel hands: seen from above, the rollers on top of the four wheels must form an X (step 4). A wheel of the
   wrong hand makes the robot turn when it should strafe.
3. Motor fit: the TT motor's small peg must sit in the groove of its wall and the motor must not rock after the two
   screws are tight.
4. Strafe drift: strafing depends on equal grip at all four wheels. If the robot drifts or turns while strafing,
   check that all four wheels touch a flat floor and use the trim settings (step 9).
5. Battery fit: the pack must sit in the 1 mm deep battery recess (39 x 73 mm) and under the strap. Packs 67-70 mm
   long fill the recess; a shorter pack (about 51 mm) goes against the rear end of the recess with the strap pulled
   tight across it.
6. Fit of the rocker switch, the ESP32 header strips in their slots and the heat-set inserts (sizes vary by seller).

### What you need

All parts are in the Bill of Material. In short: an ESP32-S3-DevKitC-1 board, two TB6612FNG motor drivers, four TT
1:48 gearmotors, a set of four 60 mm mecanum wheels for TT motors (two left, two right), an MP1584EN buck converter
with a 1N5819 diode, a 2S 7.4 V Li-ion pack with an SM-2P plug and an XH-3P balance lead, a 2S protection board
(BMS) with an XH-3P lead pair, a 2S balance charger, an SM-2P plug pair,
an inline blade fuse holder with a 7.5 A fuse, a mini rocker switch, a 33 k and a 10 k resistor, five 100 nF
capacitors, eight M3 x 25 button head screws with eight M3 nuts, four M3 x 8 screws with four M3 heat-set inserts,
jumper wires, 20 AWG wire and a hook-and-loop strap.

### 1. Print the parts

Settings used for the estimates: PLA, 0.4 mm nozzle, 0.2 mm layers, 3 perimeters, 30 % infill, no supports. The
estimates come from the part volumes, not from a slicer; slice the files to get real numbers. The chassis lies on its
flat deck top; the three 1 mm deep recesses for the drivers, the buck converter and the battery print as short bridges.

| File | Qty | Orientation | Filament (est.) | Time (est.) |
|---|---|---|---|---|
| chassis.stl | 1 | deck top on the bed (upside down) | 102 g | 2 h 50 min |
| bumper.stl | 2 | front face on the bed | 14 g each | 25 min each |

The STL files are already in print orientation. STEP files of every part and of the whole robot are in this
repository for changes; all dimensions are in `cad/params.py`.

![Exploded view: deck with the electronics, motors and wheels pulled out to the sides, bumpers front and rear.](renders/exploded.png)

### 2. Set the heat-set inserts

The chassis takes four inserts from below, one in each bumper boss (two at the front, two at the rear). Press them
in square and flush with the insert tip at the temperature your insert maker recommends.

### 3. Mount the motors

Solder a 100 nF capacitor across the two terminals of each motor, then two 20 cm leads. Turn the chassis upside
down. Each motor goes on the outside of one of the four walls, gearbox end towards the nearest end of the robot,
with the small peg in the groove of the wall and the inner shaft stub in the slot. Push two M3 x 25 button head
screws from the wheel side through the motor and the wall, put an M3 nut into each hex pocket on the inner face of
the wall and tighten with a 2 mm hex key until the motor sits flat against the wall.

![One corner without its wheel: motor on its wall, two button heads on the wheel side, shaft out.](renders/detail-motor-mount.png)

### 4. Fit the wheels

Mecanum wheels come in two hands (marked L and R, or A and B). Fit them so that the rollers on top of the four wheels
form an X seen from above, every top roller pointing towards the middle of the robot: on the two front wheels the
top rollers run from the outer front corner to the inner rear, on the two rear wheels from the outer rear corner to
the inner front. Push each wheel onto its shaft until its hub is
about 3 mm from the motor: slide the 3 mm hex driver from the tool set between hub and motor, push the wheel against it, pull it out. Then fix it with the screw that came
with the wheel. Support the motor while you push.

![Top view: the top rollers of the four wheels form an X.](renders/detail-rollers-x.png)

### 5. Fit the bumpers

Screw a bumper under each end of the deck with two M3 x 8 screws into the inserts (2.5 mm hex key).

![Underside: motors on their walls, bumpers front and rear, free space under the ESP32 for the jumper plugs.](renders/detail-underside.png)

### 6. Prepare the deck

Snap the rocker switch into its cut-out (rear right). If your ESP32 board came with loose header strips, solder
them on first, pins pointing down (2 x 22 pins). Put the ESP32 board on the deck with its header strips down
through the two long slots, USB end to the front. Stick the front driver in the front-left recess, the rear driver
in the rear-left recess and the buck converter in the front-right recess with foam tape, header pins up. Stick the 2S
protection board (BMS) with foam tape on the deck to the right of the battery recess, between the strap slot and
the right edge, long side front to back, pads up. Thread the strap through the two slots beside the battery recess.

Prepare the BMS (it never gets soldered to the pack): solder the mating half of one SM-2P pair to B+ (red) and
B- (black). Cut an XH-3P lead from the pair that mates with the pack's balance plug and solder only its middle wire
to BM; cut the two outer wires short and cover them with heat shrink. Solder 20 AWG leads to P+ and P-.

Before anything else is connected to the buck converter: plug the pack into the BMS (SM-2P and XH-3P), connect BMS
P+ to the buck input through the fuse and the switch and BMS P- to the buck IN-, switch on and turn the trimmer
until the output reads 5.0 V on the multimeter. Switch off.

![Top deck: ESP32 board at the front, battery under its strap, BMS right of the battery, drivers on the left, buck and switch on the right.](renders/detail-top-deck.png)

### 7. Wire it

Feed the motor leads up through the slot on each side between the front and rear motors. The ESP32 header pins point
down under the deck: plug the jumpers onto them from below and lead them up through the slot next to the front
driver. Use 20 AWG wire from BMS P+ through the fuse and the switch to the VM pins of both drivers.

![Wiring diagram (also in this repository as docs/wiring.svg).](docs/wiring.png)

| ESP32 pin | Goes to |
|---|---|
| GPIO1 | middle of the 33 k / 10 k divider |
| GPIO4 | front driver AIN1 |
| GPIO5 | front driver AIN2 |
| GPIO6 | front driver PWMA |
| GPIO7 | front driver BIN1 |
| GPIO15 | front driver BIN2 |
| GPIO16 | front driver PWMB |
| GPIO17 | rear driver AIN1 |
| GPIO18 | rear driver AIN2 |
| GPIO8 | rear driver PWMA |
| GPIO9 | rear driver BIN1 |
| GPIO10 | rear driver BIN2 |
| GPIO11 | rear driver PWMB |
| GPIO12 | STBY of both drivers |

| Power | Goes to |
|---|---|
| Battery SM-2P plug (+ / -) | BMS B+ / B- (through the mating SM-2P half) |
| Battery XH-3P balance lead, middle wire | BMS BM (through the mating XH-3P lead) |
| BMS P+ | fuse holder, then the rocker switch |
| Switched battery + | VM of both drivers, buck IN+, top of the 33 k resistor |
| Buck OUT+ | 1N5819 anode; the cathode (banded end) goes to the ESP32 5V pin |
| ESP32 3V3 | VCC of both drivers |
| BMS P-, buck IN- and OUT- | ESP32 GND, GND of both drivers, bottom of the 10 k resistor |
| Front driver AO1, AO2 / BO1, BO2 | front-left motor / front-right motor |
| Rear driver AO1, AO2 / BO1, BO2 | rear-left motor / rear-right motor |

The divider is a 33 k resistor from the switched battery + to GPIO1 and a 10 k resistor from GPIO1 to GND, with a
100 nF capacitor next to the 10 k. Insulate it with heat shrink. Before the first battery start, check with the
multimeter that the switch cuts battery + and that the ESP32 5V pin reads about 4.7 V with the switch on.

### 8. Battery safety

The pack connects only through the 2S protection board (BMS): it cuts the power on overcharge, when a cell drops to
about 2.9 V, on overcurrent and on a short. Plug the pack in through the SM-2P and XH-3P pairs; never solder to the
pack, and never connect anything to the pack's minus except BMS B-. The 7.5 A fuse protects the wiring against a
short. To charge: switch the robot off, unplug both pack leads and charge the pack outside the robot on the 2S
balance charger (XH-3P plug, 8.4 V end voltage), never unattended. Switch the robot off after use. The firmware
stops the motors when the pack stays below 6.4 V for 2 seconds; the BMS is the hard limit. Never plug USB into the
ESP32 while the battery switch is on: the board takes power from USB or from its 5V pin, not both.

### 9. Flash and first start

**Flash the firmware.** Battery switch off. Plug a USB cable into the ESP32 port marked UART (not the one marked
USB). Install the Espressif ESP32 core 3.3.13: in the Arduino IDE add
`https://espressif.github.io/arduino-esp32/package_esp32_index.json` under Preferences > Additional boards manager
URLs, install "esp32 by Espressif Systems" 3.3.13, open `firmware/mecanum/mecanum.ino` from this repository,
choose Tools > Board > esp32 > "ESP32S3 Dev Module" with the default settings and upload. With arduino-cli:

```
arduino-cli core install esp32:esp32@3.3.13
arduino-cli compile --fqbn esp32:esp32:esp32s3 firmware/mecanum
arduino-cli upload -p <port> --fqbn esp32:esp32:esp32s3 firmware/mecanum
```

**Set the Wi-Fi password.** There is no default password, so the robot has no Wi-Fi until you set one. Open the
serial monitor at 115200 baud with "newline" line endings and type `wifi ` followed by a password of 8 to 63
characters, for example `wifi my-robot-pass`. The board answers `OK` and prints the access point name
`Mecanum-XXXX` (never the password). The on-board LED changes from white breathing to blue breathing.
LED stays dark: your board uses GPIO48, set RGB_PIN 48 in firmware/mecanum/config.h and upload again (the console `OK` still confirms the password). `status` shows
the battery as below 4 V on USB alone; that is expected, the motors cannot run on USB. Unplug the USB cable.

**Check each wheel.** Put the robot on a box so the wheels are off the ground. Switch the battery on. Join the
`Mecanum-XXXX` Wi-Fi with your phone and open http://192.168.4.1/ (hold the phone sideways). The status line shows the
battery voltage (6.6-8.4 V). Open "Test and settings" and run the wheel test for FL with 30 % and 500 ms: the
front-left wheel must turn for half a second the way it turns when the robot drives forwards (the top of the wheel
moves towards the front). Repeat for FR, RL and RR. A wheel that turns the wrong way: set its `inv_` value to 1 (for
example `inv_fr` = 1, Set) or swap its two motor leads. A wheel that does not turn: check its driver wires against
the table in step 7. Press "Save settings" when all four are right.

**Check strafing on the floor.** Put the robot on a flat, hard floor with 1 m of space around it and press "Pattern
square": it drives forwards, right, backwards and left for 0.8 seconds each at 40 % of the speed limit. If it turns instead of moving
sideways, a wheel has the wrong hand (step 4). If it drifts while it moves sideways, lower the `trim_` value (80-100)
of the wheels on the side that runs ahead, run the pattern again and save.

**Drive.** Tick ARM (the LED turns green), then move the left stick to drive forwards, backwards and sideways
(diagonally too) and slide the right pad to turn on the spot. Let go and the robot stops. The red STOP button stops it
at once. The speed slider (20-100 %, default 60 %) works while ARM is off. If the phone loses the connection, the page
is closed or the screen turns off, the robot stops within 0.3 seconds and disarms; tick ARM again to drive on. Only
one phone can drive at a time. When the LED blinks red fast, the battery is low: switch off and charge the pack.

Never plug USB into the ESP32 while the battery switch is on (step 8).

## Bill of Material and build guide (PDF)

- **Bill of Material (web page):** [open in the browser](https://toolknox.github.io/hawkridge-mecanum-wheel-robot/bill-of-material.html) - click straight through to each part.
- More Hawkridge builds: [browse every project with its parts list](https://toolknox.github.io/?utm_source=github&utm_medium=readme&utm_campaign=mecanum-wheel-robot)
- [Bill of Material (PDF)](docs/Mecanum%20Wheel%20Robot%20-%20Phone-Driven%20Omnidirectional%20Platform%20-%20Bill%20of%20Material.pdf) - every part to buy, with shop links.
- [Build Guide (PDF)](docs/Mecanum%20Wheel%20Robot%20-%20Phone-Driven%20Omnidirectional%20Platform%20-%20Build%20Guide.pdf)

## Repository contents

- `firmware/` - Hawkridge's own ESP32-S3 firmware (MIT, `firmware/LICENSE`): the sketch `mecanum/` (`mecanum.ino`, `config.h` with the settings, `pins.h` with the pin map, `mecanum_logic.h` with the wheel mixing, ramps, safe stop, battery check, serial console and web API, `web_page.h` with the phone joystick page), host unit tests, a mutation check and a host build of the web API with `serve_page.py` in `host-tests/`, a Wokwi simulation in `wokwi/` and a README with every command.
- `print-files/` - the 2 print files (STL, 3 prints): the chassis and the bumper (print two).
- `cad/` - CadQuery source of every part and the assembly (`params.py` holds every dimension), the geometry check in `checks/`, and the exported STL and STEP files in `out/`.
- `renders/` - CAD renders of the assembled robot.
- `docs/` - this build guide as Markdown and PDF, the Bill of Material PDF, the wiring diagram (SVG and PNG), the firmware specification, the design rules, the sources for bought-part dimensions and the list of risks only a real build can show.
- `.github/workflows/firmware.yml` - the firmware check (host tests, sanitizer run, mutation check, web API host build and ESP32-S3 compile).

## Licence

Designed by Hawkridge. Printed parts, CAD, STL/STEP files, renders and documents: Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0), see `LICENSE.md`. Firmware in `firmware/`: MIT licence (`firmware/LICENSE`).
