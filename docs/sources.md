# Sources for bought-part dimensions and rules

Hawkridge keeps saved copies of these pages with SHA-256 sums (fetched 2026-12-24; copies marked O2 are
byte-identical to the files saved for the line maze robot).
Only bought parts and rules are taken from these; every printed part, the firmware spec and the wiring are our own.
S-ids shared with O1/O2 keep their numbers. No file from these sources is shipped with the project.

| Id | What we use | Source (page) | File, sha256 (first 12) |
|---|---|---|---|
| S7 | TB6612FNG carrier 0.60 x 0.80 in, 4.5-13.5 V motor supply, 1 A continuous / 3 A peak per channel | Pololu product 713 specs, https://www.pololu.com/product/713/specs | pololu-tb6612-carrier.html, 71bed2165f36 |
| S7a | TB6612FNG: STBY low = standby (200 k pull-down); VCC 2.7-5.5 V; PWM up to 100 kHz | Toshiba datasheet, https://www.pololu.com/file/0J86/TB6612FNG.pdf (p. 2-4) | TB6612FNG.pdf, 792552cb4fbd |
| S8 | KCD11 mini rocker: cut-out 9-9.1 x 13.7-14 mm (secondary source, O1 risk R6) | https://grabcad.com/library/rocker-switch-kcd1-11-2pin-15mm-x-10-5mm-1 | kcd1-11-grabcad.html, 8db1e0630a3e |
| S10 | ISO 273 clearance hole M3 3.4 (medium) | https://kernelcad.com/blog/metric-clearance-holes/ | iso273-kernelcad.html, 42f10bec1159 |
| S11 | M3 heat-set insert pilot hole 4.0 mm | CNC Kitchen, https://www.cnckitchen.com/blog/are-our-heat-set-insert-datasheets-wrong | cnckitchen-insert-holes.html, 0562c87968f9 |
| S17 | ESP32-S3-DevKitC-1 v1.1: PCB 62.74 x 25.40, header rows 1.27 in from the long edges, last pin 8.00 from the USB end, 2 x 22 pins | Espressif drawings, https://dl.espressif.com/dl/schematics/esp_idf/DXF_ESP32-S3-DevKitC-1_V1.1_20220429.pdf , https://dl.espressif.com/dl/schematics/PCB_ESP32-S3-DevKitC-1_V1.1_20220429.pdf | esp32-s3-devkitc-1-v1.1-dims.pdf, 9d092400db6f ; esp32-s3-devkitc-1-v1.1-pcb.pdf, 3f67160841a5 |
| S17a | DevKitC-1 v1.1: RGB LED on GPIO38; GPIO35-37 used by octal PSRAM; USB, 5V pin and 3V3 pin power are mutually exclusive | https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html | esp32-s3-devkitc-1-user-guide-v1.1.html, 6f286cda1e32 |
| S17b | ESP32-S3: strapping pins GPIO0/3/45/46; ADC1_CH0 = GPIO1; GPIO47/48 at 1.8 V on R8V/R16V chips; ADC atten 3 range 0-2900 mV | https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf | esp32-s3-datasheet.pdf, 2d5a7cb7fd55 |
| S18 | MP1584EN buck module: 4.5-28 V in, 3 A max, 22 x 17 x 4 mm | https://electrodragon.com/product/tiny-dc-step-adj-power-module | mp1584en-module-electrodragon.html, f6943b538c01 |
| S20 | TT gearmotor 1:48: 3-6 V, 150 mA no load, about 200 rpm at 6 V, stall torque 0.8 kg.cm at 6 V, body 70 x 22 x 18 mm, 30.6 g | Adafruit 3777 product sheet, https://media.digikey.com/pdf/Data%20Sheets/Adafruit%20PDFs/3777_Web.pdf (p. 1) | tt-motor-3777-adafruit.pdf, 537868761fc3 |
| S20b | TT gearmotor geometry measured from the maker's 3D model: body 22.4 high x 18.6 thick, gearbox end 11.2 (tab to 16.0) beyond the axle, body to 36.8, can d19.9 to 52.6, nub to 54.6 behind it; shaft d5.4 out 9.0 on both sides; two d3.0 through-holes parallel to the shaft 20.6 behind the axle at +-8.8; locating peg d4.0 x 1.5 on one face, 11.25 behind the axle; 1:1 outline print | Adafruit CAD model, https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/3777%20TT%20Motor ; outline https://adafru.it/BQ4 | tt-motor-3777.step, 12e0fa545760 ; tt-motor-outline-adafruit.pdf, 3e7f7585769e |
| S21 | Mecanum wheel for TT motors: 60 mm diameter, 30.62-31 mm wide, 9 rollers at 45 degrees, left and right hands (marked L/R), TT shaft coupling | DFRobot FIT0765/FIT0766, https://www.dfrobot.com/product-2268.html + Mouser overview PDF; BC Robotics 60 mm pair ("Width 31mm, Diameter 60mm, fits all TT style motors"); NexMach 60 x 31 mm TT | mecanum-60-dfrobot-fit0765.html, edf1c526a8e0 ; mecanum-60-dfrobot-fit0765-overview.pdf, fd2c4b10d926 ; mecanum-60-bcrobotics.html, 343cc7f134a5 ; mecanum-60-nexmach.html, 9b6bdae312e2 |
| S22 | 2S 7.4 V 18650 packs with protection board: 67 x 37 x 21 mm, 99 g, 5 A continuous, PCB protection (Tenergy); about 69.5 x 37 x 19 mm, 105 g, protection board, SM-2P output (Hiwonder) | https://power.tenergy.com/AT-7.4-2600mAh-5A-batterypack ; https://openelab.io/nl/products/hiwonder-7-4v-2200mah-10c | battery-2s-18650-tenergy.html, 2699379a9d8e ; battery-2s-18650-hiwonder.html, 8ab6e2ed84d7 |
| S23 | 2S BMS HX-2S-D01 type: over-discharge 2.9 V +-0.05 per cell, overcharge 4.25 V, max working current 8 A, short-circuit protection, 41 x 16 x 3.5 mm, pads B+/B-/BM/P+/P- | amazon.com JZK B09VGH38Y5 bullets (read 2026-12-25); AliExpress 3256807318485228 title "HX-2S-D01 8A 2S 7.4V" (read 2026-12-25) | amz-spec.json record B09VGH38Y5 |
| S24 | ISO 7380-1 M3 button head: dk max 5.70, k max 1.65 | ISO 7380-1:2022 sample (Table 1), https://cdn.standards.iteh.ai/samples/78699/a175805085534f98983d6c8aa583a5b0/ISO-7380-1-2022.pdf | iso7380-1-2022-sample.pdf, 7c44c23beefa |
| S25 | ISO 4032 M3 nut: s 5.50, m max 2.40 | ISO 4032:1999 sample (table 1), https://cdn.standards.iteh.ai/samples/26382/0f8d850e82f741f5b13e5ed78b236426/ISO-4032-1999.pdf | iso4032-1999-sample.pdf, 71a1fa370935 |

Assumed, not from a maker drawing (marked in `cad/params.py` and `docs/risks.md`): the wheel's innermost part (hub or
coupling) 2.8 mm from the motor face and its shaft engagement (6.2 mm), the roller and side-plate sizes of the
visual wheel model, TT shaft flats (not modelled; round 5.4 mm), TB6612 clone size, ESP32-S3 module antenna overhang
(6.3 mm, secondary pages), battery pack size range (67-70 x 37 x 19-21 mm), bought-part masses in the mass budget
(wheel 45 g).
