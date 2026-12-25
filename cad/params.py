"""Mecanum wheel robot: every dimension a builder may change, in mm.

Frame: x right, y forward, z up; origin on the ground under the middle of the robot.
Bought-part dimensions cite docs/sources.md (S-ids). Clearances are named *_CLR.
"""

# ---- printing / generic fits (docs/design-rules.md, shared by the originals run) ----
MIN_WALL = 1.6
SLIDE_CLR = 0.2           # sliding fit per side
LOOSE_CLR = 0.3           # loose locating fit per side (nut pockets, peg groove)
MOVE_CLR = 1.0            # minimum clearance around anything that turns
M3_CLEAR = 3.4            # ISO 273 medium (S10)
M3_INSERT_HOLE = 4.0      # heat-set insert M3 x 5.7 pilot hole (S11)
M3_INSERT_LEN = 5.7
M3_INSERT_OD = 4.4        # knurl OD of the stand-in; > hole = declared melt-in fit
INSERT_HOLE_DEPTH = 7.0
M3_HEAD_D = 5.5           # ISO 4762 M3 socket head
M3_HEAD_H = 3.0
M3_BH_D = 5.7             # ISO 7380-1 M3 button head dk max (S24)
M3_BH_H = 1.65            # ISO 7380-1 M3 button head k max (S24)
M3_NUT_AF = 5.5           # ISO 4032 M3 s (S25)
M3_NUT_T = 2.4            # ISO 4032 M3 m max (S25)
NUT_POCKET_AF = M3_NUT_AF + 2 * LOOSE_CLR    # 6.1
NUT_POCKET_DEPTH = 2.6

# ---- drive: TT 1:48 gearmotor, measured from the Adafruit 3777 model (S20, S20b) ----
# STEP frame of the motor: shaft along its y, body along its z (gearbox end +), height along its x.
TT_H = 22.4               # body height (STEP x +-11.2)
TT_T = 18.6               # body thickness along the shaft (STEP y +-9.3)
TT_GB_END = 11.2          # gearbox end beyond the axle (round corners r 4)
TT_TAB = (3.5, 1.4, 16.0) # locating tab: half width, half thickness, tip beyond the axle (d3 hole at 14)
TT_BODY_END = 36.8        # gearbox body end behind the axle (d22.3 round from 25.8)
TT_CAN_D = 19.9           # motor can, flats at STEP y -6.9 / +8.1
TT_CAN_END = 52.6
TT_TOTAL_BACK = 54.6      # rear nub tip behind the axle
TT_SHAFT_D = 5.4          # double flat 3.7 (S21)
TT_SHAFT_OUT = 9.0        # shaft beyond each body face (both sides)
TT_HOLE_D = 3.0           # two through-holes parallel to the shaft
TT_HOLE_BACK = 20.6       # behind the axle
TT_HOLE_SPREAD = 8.8      # +- across the height
TT_PEG_D = 4.0            # locating peg on the inner face (STEP -y), 1.5 proud, 11.25 behind the axle
TT_PEG_H = 1.5
TT_PEG_BACK = 11.25

# ---- wheels: 60 x 31 mm TT-fit mecanum wheel, 9 rollers at 45 degrees (S21) ----
WHEEL_D = 60.0
WHEEL_W = 31.0
ROLLERS = 9
ROLLER_D = 11.0           # visual only; the checks use the full 60 x 31 envelope
HUB_D = 40.0              # side plate diameter (visual)
AXLE_Z = WHEEL_D / 2.0                      # 30.0
HALF_WB = 62.0            # half wheelbase: front axles at y = +62, rear at -62 (motor tails 14.8 apart)

MOTOR_X_IN = 45.0         # inner (peg) face of the motor = outer face of the wall
MOTOR_X_OUT = MOTOR_X_IN + TT_T             # 63.6
MOTOR_X_MID = MOTOR_X_IN + TT_T / 2         # 54.3
WHEEL_GAP = 2.8           # motor outer face to the innermost part of the wheel (button heads need 1.65 + MOVE_CLR)
WHEEL_X0 = MOTOR_X_OUT + WHEEL_GAP          # 66.4
WHEEL_X1 = WHEEL_X0 + WHEEL_W               # 97.4
WHEEL_XC = (WHEEL_X0 + WHEEL_X1) / 2        # 81.9 (half track)

# ---- chassis: one printed part, deck on top, walls hang down (prints deck-top-down) ----
DECK_Z0 = 42.0            # underside (motor top at 41.2)
DECK_T = 3.0
DECK_TOP = DECK_Z0 + DECK_T                 # 45.0
DECK_HALF_W = WHEEL_X0 - 2.0                # 64.4: 2 mm from the wheel envelope
DECK_Y0, DECK_Y1 = -95.0, 95.0
DECK_CORNER = 8.0
WALL_X0 = 40.0            # inner face of the motor wall / beam
WALL_X1 = MOTOR_X_IN      # 45.0
WALL_Z0 = 14.0            # motor-wall bottom (nut pocket 3.7 mm above it)
WALL_Y = (-28.0, 8.0)     # motor wall span relative to the axle, towards the middle (-) and outwards (+)
BEAM_Z0 = 36.0            # rest of the wall: 6 mm beam under the deck
BEAM_Y = 92.0
CROSS_RIB_Y = (15.0, 17.0)   # two cross ribs at y = +-(15..17) between the beams
SHAFT_SLOT_W = TT_SHAFT_D + 2 * 1.3         # 8.0: 1.3 mm radial clearance for the turning inner shaft stub
PEG_GROOVE_W = TT_PEG_D + 2 * LOOSE_CLR     # 4.6
PEG_GROOVE_DEPTH = 2.0

# ---- bumpers (front and rear, one file) on deck bosses with heat-set inserts ----
BOSS_D = 8.0
BOSS_Z0 = DECK_Z0 - INSERT_HOLE_DEPTH       # 35.0
BOSS_XY = (22.0, 86.0)    # bosses at (+-22, +-86)
BUMP_FLANGE = (25.0, 81.0, 96.0)            # half width, y0, y1 (front bumper)
BUMP_FLANGE_T = 3.0
BUMP_FACE = (60.0, 96.0, 99.0)              # half width, y0, y1
BUMP_FACE_Z = (18.0, DECK_Z0 - 0.5)
BUMP_RIB_X = (12.0, 36.0)                   # ribs under the flange / behind the face
BUMP_SCREW_L = 8.0

# ---- controller: ESP32-S3-DevKitC-1 v1.1 (S17) on the deck, USB end to the front ----
ESP_L = 62.74
ESP_W = 25.4
ESP_PCB_T = 1.6
ESP_PIN_EDGE = 1.27
ESP_PIN_FIRST = 8.00
ESP_PINS = 22
ESP_ANT = 6.3
ESP_HDR_PLASTIC = 2.5
ESP_PIN_BELOW = 6.0
ESP_USB_Y1 = 84.0          # USB end of the board
ESP_SLOT_CLR = 0.3

# ---- on the deck ----
TB_POCKETS = {"F": (-52.0, -31.0, 52.0, 73.0), "R": (-52.0, -31.0, -73.0, -52.0)}   # TB6612 carriers (S7)
BUCK_POCKET = (30.0, 53.0, 52.0, 71.0)      # MP1584EN 22 x 17 x 4 (S18) + 0.5 per side
# Driver, buck and battery sit in recesses cut into the deck top: the deck top stays one flat face,
# which is the bed face of the chassis print (no raised rims or stops, no supports).
POCKET_DEPTH = 1.0                          # recess depth; 2.0 mm of the 3 mm deck stays under it
BATTERY = (70.0, 37.0, 21.0)                # 2S 18650 protected pack, largest listed size (S22), long side along y
BATTERY_XY = (0.0, -35.0)
BATTERY_POCKET = (-19.5, 19.5, -71.5, 1.5)  # recess 39 x 73 mm (the same 73 mm as the earlier end stops)
STRAP_SLOT = (2.5, 13.0)
STRAP_SLOTS = [(23.5, -35.0), (-23.5, -35.0)]
# 2S BMS (battery protection, originals rule 8): HX-2S-D01 type board
# 41 x 16 x 3.5 mm (S23: JZK B09VGH38Y5 bullets), long side along y, on foam tape on the deck top right of the battery.
BMS = (16.0, 41.0, 3.5)                     # x, y, z (board + parts)
BMS_XY = (44.0, -39.5)                      # x 36..52, y -60..-19
BMS_TAPE = 1.0
SWITCH_CUTOUT = (9.2, 14.0)                 # KCD11 mini rocker (S8)
SWITCH_XY = (32.0, -78.0)
WIRE_SLOTS = [((-60.0, -48.0), (-5.0, 5.0)),    # left motor leads up
              ((48.0, 60.0), (-5.0, 5.0)),      # right motor leads up
              ((-28.0, -21.0), (36.0, 48.0)),   # driver logic jumpers down to the ESP32 pins
              ((21.0, 28.0), (52.0, 64.0)),     # buck 5 V lead down to the ESP32 5V pin
              ((22.0, 27.0), (-12.0, -2.0))]   # battery lead to the switch / fuse

# ---- print settings used for the estimates (docs/design-rules.md) ----
PLA_DENSITY = 1.24
PERIMETER_T = 1.2
INFILL = 0.30
FLOW_MM3_S = 8.0

WHEELS = {  # name: (x sign, y sign, roller hand); hand +1: contact roller axis along (+x, +y) (X pattern on top)
    "FL": (-1, 1, 1), "FR": (1, 1, -1), "RL": (-1, -1, -1), "RR": (1, -1, 1)}
