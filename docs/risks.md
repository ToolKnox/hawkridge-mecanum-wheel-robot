# Risks: what only a real build can show (design card O4, 2026-12-24)

| Id | Risk | Why it is open | What the guide / firmware does about it |
|---|---|---|---|
| R1 | Wheel hub position and shaft engagement | The 60 mm TT mecanum wheels are specified by diameter and width only (S21); where the hub or coupling sits and how deep it takes the 9 mm shaft is not drawn. The design assumes the innermost wheel part at least 2.8 mm from the motor (6.2 mm engagement); the 3 mm gauge sets about 3.0 mm (6.0 mm engagement) | First-build check 1; 3 mm gauge in step 4 (slide the 3 mm hex driver from the tool set between hub and motor, push the wheel against it, pull it out); `WHEEL_GAP` in `cad/params.py`; the check requires 1.15 mm to the button heads |
| R2 | Strafe drift and wheel load | Mecanum strafing needs equal grip on four wheels; a rigid chassis on four wheels rocks on an uneven floor; the static load split is 23/23/27/27 % (checked, front lighter) | Trims per wheel (80-100 %) in firmware; flat floor; first-build check 4 |
| R3 | Wheel hand mix-up | Sellers mark the hands L/R or A/B with different meanings | Guide step 4 uses the X pattern seen from above, not the letters; the geometry check ties the X pattern to the firmware mixing |
| R4 | Motor mount stiffness | Each TT motor hangs on two M3 screws and a 1.5 mm peg; the can end is not supported; PLA walls 5 mm thick | Peg groove locates it; first-build check 3; walls run into a full-length beam |
| R5 | TT motor variation | Clone TT motors differ in hole spacing, peg position and shaft length; geometry comes from one maker's model (S20b) | Groove and slots have 0.3 / 1.3 mm play; all values in `cad/params.py` |
| R6 | Motor current and the 7.5 A fuse | Stall current of the TT motor is not stated in S20; four stalled motors on a 2S pack may trip the BMS overcurrent cut or the fuse; TB6612 is 1 A continuous / 3 A peak per channel (S7) | Firmware 6 V duty cap, soft-start ramp, speed limit 60 % default; fuse protects wiring only |
| R7 | Pack variety and protection | 2S packs vary (51-70 mm long, 28-37 mm wide); packs rarely state a protection board | Separate 2S BMS row (S23, cuts at 2.9 V per cell, short and overcurrent) wired through mating SM-2P + XH-3P leads, pack never soldered; 1 mm deep battery recess 39 x 73 mm + strap; a short pack sits against the rear end of the recess |
| R8 | Wi-Fi joystick latency | Phone browsers throttle timers and Wi-Fi can drop packets; core `WebServer` handles one request at a time | 50 ms command period, 300 ms timeout -> stop; stale sequence numbers ignored; STOP button; disarm on page hide |
| R9 | Electrical noise | Four brushed motors with 20 kHz PWM near the ESP32 and its antenna | 100 nF across each motor; 100 nF on VBAT; firmware filters VBAT |
| R10 | Power path | Buck 5.0 V through a Schottky gives about 4.7 V at the 5V pin; USB and the 5V pin must not power the board together (S17a) | Guide step 7 measures 4.7 V; flash with the battery switch off (step 8) |
| R11 | ESP32-S3 clone differences | RGB pin (GPIO38 v1.1, GPIO48 on many clones), pre-soldered headers, board length | `RGB_PIN` constant; slots run 56.5 mm with 0.3 mm clearance |
| R12 | Dupont room under the deck | Plugs need about 16 mm below the deck; checked as a keep-out only | Keep-out box in `geometry_check.py`; 20 cm jumpers |
| R13 | Print estimates | Volume-based, no slicer on the build host | Guide says so; slice for real numbers |
| R14 | KCD11 cut-out | From a secondary source only (S8), as in O1/O2 | File to a snap fit |
| R15 | Speed and traction numbers | 0.63 m/s forwards is from the motor's no-load speed (S20); strafing is slower and depends on the floor | Speed limit setting; numbers are given as estimates in the guide/README |
