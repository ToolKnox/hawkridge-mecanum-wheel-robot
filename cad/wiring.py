"""Wiring diagram generator (our own SVG) + pin-map single source.

Run: python3 cad/wiring.py   -> docs/wiring.svg ; checks docs/firmware-spec.md pin table == PINS and the build guide
pin table == PINS (when those files exist). Exit code 1 on a mismatch.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# ESP32-S3-DevKitC-1 GPIO -> (signal, module, module pin)
PINS = {
    "GPIO1": ("VBAT", "Battery divider", "mid-point of 33k / 10k"),
    "GPIO4": ("F_AIN1", "Front driver", "AIN1"),
    "GPIO5": ("F_AIN2", "Front driver", "AIN2"),
    "GPIO6": ("F_PWMA", "Front driver", "PWMA"),
    "GPIO7": ("F_BIN1", "Front driver", "BIN1"),
    "GPIO15": ("F_BIN2", "Front driver", "BIN2"),
    "GPIO16": ("F_PWMB", "Front driver", "PWMB"),
    "GPIO17": ("R_AIN1", "Rear driver", "AIN1"),
    "GPIO18": ("R_AIN2", "Rear driver", "AIN2"),
    "GPIO8": ("R_PWMA", "Rear driver", "PWMA"),
    "GPIO9": ("R_BIN1", "Rear driver", "BIN1"),
    "GPIO10": ("R_BIN2", "Rear driver", "BIN2"),
    "GPIO11": ("R_PWMB", "Rear driver", "PWMB"),
    "GPIO12": ("STBY", "Both drivers", "STBY"),
    "GPIO38": ("RGB", "on-board RGB LED", "-"),
}
ORDER = ["GPIO1", "GPIO38", "GPIO4", "GPIO5", "GPIO6", "GPIO7", "GPIO15", "GPIO16", "GPIO12",
         "GPIO17", "GPIO18", "GPIO8", "GPIO9", "GPIO10", "GPIO11"]
POWER = [
    ("Battery SM-2P plug (+ / -)", "2S BMS", "B+ / B- (through the mating SM-2P lead)"),
    ("Battery XH-3P balance lead, middle wire", "2S BMS", "BM (through the mating XH-3P lead)"),
    ("2S BMS P+", "Fuse holder (7.5 A blade fuse)", "in"),
    ("Fuse out", "Rocker switch", "in"),
    ("Rocker switch out (VBAT_SW)", "Front + rear driver", "VM"),
    ("Rocker switch out (VBAT_SW)", "Buck converter", "IN+"),
    ("Rocker switch out (VBAT_SW)", "Battery divider", "top of 33k (to GPIO1)"),
    ("Buck OUT+ (set to 5.0 V)", "Schottky diode 1N5819", "anode; cathode to ESP32 5V pin"),
    ("ESP32 3V3", "Front + rear driver", "VCC"),
    ("2S BMS P-", "all modules", "GND (one common ground; never battery - directly)"),
    ("Front driver AO1/AO2, BO1/BO2", "Front-left, front-right motor", "terminals, 100 nF across each motor"),
    ("Rear driver AO1/AO2, BO1/BO2", "Rear-left, rear-right motor", "terminals, 100 nF across each motor"),
]


def check_spec():
    spec = open(os.path.join(ROOT, "docs", "firmware-spec.md"), encoding="utf-8").read()
    rows = re.findall(r"^\|\s*(GPIO\d+)\s*\|\s*`?(\w+)`?\s*\|", spec, re.M)
    got = {p: s for p, s in rows}
    want = {p: v[0] for p, v in PINS.items()}
    if got != want:
        print("PIN MAP MISMATCH spec vs wiring.py", sorted(set(got.items()) ^ set(want.items())))
        return False
    print("pin map: firmware-spec.md == wiring.py (", len(want), "pins )")
    return True


def check_guide():
    guide = open(os.path.join(ROOT, "docs", "build-guide.md"), encoding="utf-8").read()
    rows = dict(re.findall(r"^\|\s*(GPIO\d+)\s*\|\s*([^|]+)\|", guide, re.M))
    key = {"Front driver": lambda mp: "front driver " + mp, "Rear driver": lambda mp: "rear driver " + mp,
           "Both drivers": lambda mp: "STBY of both drivers", "Battery divider": lambda mp: "divider"}
    bad = []
    for pin, (sig, mod, mp) in PINS.items():
        if mod == "on-board RGB LED":
            continue
        want = key[mod](mp)
        if want not in rows.get(pin, ""):
            bad.append((pin, want, rows.get(pin)))
    extra = sorted(set(rows) - set(PINS))
    print("guide pin table:", "OK" if not bad and not extra else (bad, extra))
    return not bad and not extra


def svg():
    W, H = 1400, 960
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
         'font-family="Helvetica, Arial, sans-serif" font-size="13">',
         f'<rect width="{W}" height="{H}" fill="#ffffff"/>']

    def box(x, y, w, h, title, fill):
        o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="8" fill="{fill}" stroke="#333" stroke-width="1.5"/>')
        o.append(f'<text x="{x + w / 2}" y="{y + 20}" text-anchor="middle" font-weight="bold">{title}</text>')

    def wire(x1, y1, x2, y2, col, mx):
        o.append(f'<path d="M{x1},{y1} H{mx} V{y2} H{x2}" fill="none" stroke="{col}" stroke-width="2.2"/>')
        o.append(f'<circle cx="{x1}" cy="{y1}" r="3.5" fill="{col}"/><circle cx="{x2}" cy="{y2}" r="3.5" fill="{col}"/>')

    ex, ey, ew, eh = 430, 110, 250, 660
    box(ex, ey, ew, eh, "ESP32-S3-DevKitC-1", "#e3f1f6")
    pin_y = {}
    right = [p for p in ORDER if PINS[p][1] in ("Front driver", "Rear driver", "Both drivers")]
    for i, p in enumerate(right):
        y = ey + 60 + i * 34 + (20 if PINS[p][1] != "Front driver" else 0) + (20 if PINS[p][1] == "Rear driver" else 0)
        pin_y[p] = y
        o.append(f'<text x="{ex + ew - 8}" y="{y + 4}" text-anchor="end">{PINS[p][0]} {p}</text>')
    pin_y["GPIO1"] = ey + 60
    o.append(f'<text x="{ex + 8}" y="{ey + 64}">GPIO1 VBAT</text>')
    o.append(f'<text x="{ex + 8}" y="{ey + eh - 130}" font-size="12">GPIO38: RGB LED on the board</text>')
    for lbl, y in (("5V (from diode)", ey + eh - 70), ("3V3 (out)", ey + eh - 45), ("GND", ey + eh - 20)):
        o.append(f'<text x="{ex + ew / 2}" y="{y + 4}" text-anchor="middle">{lbl}</text>')

    # divider (left)
    box(60, 120, 290, 100, "Battery divider", "#eeeeee")
    o.append('<text x="70" y="160">VBAT_SW - 33k - GPIO1 - 10k - GND</text>')
    o.append('<text x="70" y="182">100 nF from GPIO1 to GND</text>')
    o.append('<text x="70" y="204">8.4 V full gives 1.95 V at GPIO1</text>')
    wire(350, 170, ex, pin_y["GPIO1"], "#555555", mx=400)

    # drivers (right)
    for key, title, y0 in (("Front driver", "Front driver (TB6612FNG)", 110), ("Rear driver", "Rear driver (TB6612FNG)", 410)):
        dx, dw, dh = 860, 250, 270
        box(dx, y0, dw, dh, title, "#f3e3f0")
        mine = [p for p in right if PINS[p][1] == key]
        for i, p in enumerate(mine):
            y = y0 + 50 + i * 30
            o.append(f'<text x="{dx + 10}" y="{y + 4}">{PINS[p][2]}</text>')
            wire(ex + ew, pin_y[p], dx, y, "#7a2a8a", mx=700 + 14 * i + (0 if key == "Front driver" else 7))
        ys = y0 + 50 + 6 * 30
        o.append(f'<text x="{dx + 10}" y="{ys + 4}">STBY</text>')
        wire(ex + ew, pin_y["GPIO12"], dx, ys, "#c06000", mx=800 + (0 if key == "Front driver" else 10))
        for i, s in enumerate(["VM: VBAT_SW", "VCC: 3V3", "GND"]):
            o.append(f'<text x="{dx + dw - 10}" y="{y0 + 50 + i * 30 + 4}" text-anchor="end">{s}</text>')
        side = ("front-left", "front-right") if key == "Front driver" else ("rear-left", "rear-right")
        for i, (pins, mot) in enumerate((("AO1/AO2", side[0]), ("BO1/BO2", side[1]))):
            my = y0 + 160 + i * 60
            box(1170, my - 25, 190, 50, f"{mot} motor", "#fff4cc")
            o.append(f'<path d="M{dx + dw},{my} H1170" stroke="#333" stroke-width="2.2" fill="none"/>')
            o.append(f'<text x="{dx + dw - 10}" y="{my + 4}" text-anchor="end">{pins}</text>')
            o.append(f'<text x="1265" y="{my + 18}" text-anchor="middle" font-size="11">100 nF across the terminals</text>')

    # power path (bottom)
    py = 860
    box(20, py - 45, 170, 90, "2S 7.4 V pack", "#dddddd")
    o.append(f'<text x="28" y="{py + 8}" font-size="11">SM-2P + XH-3P leads,</text>')
    o.append(f'<text x="28" y="{py + 26}" font-size="11">never soldered</text>')
    box(215, py - 45, 140, 90, "2S BMS", "#cfe0f5")
    o.append(f'<text x="223" y="{py + 6}" font-size="11">B+ / B- from SM-2P</text>')
    o.append(f'<text x="223" y="{py + 22}" font-size="11">BM from XH-3P middle</text>')
    o.append(f'<text x="223" y="{py + 38}" font-size="11">P- = common GND</text>')
    box(380, py - 45, 120, 90, "Fuse 7.5 A", "#f6e1e1")
    o.append(f'<text x="388" y="{py + 24}" font-size="11">in: BMS P+</text>')
    box(525, py - 45, 130, 90, "Rocker switch", "#f6d0d0")
    box(690, py - 45, 170, 90, "Buck 5.0 V (MP1584EN)", "#d8eedf")
    box(900, py - 45, 150, 90, "Diode 1N5819", "#eeeeee")
    for a, b in ((190, 215), (355, 380), (500, 525), (655, 690), (860, 900)):
        o.append(f'<path d="M{a},{py} H{b}" stroke="#c00000" stroke-width="3" fill="none"/>')
    o.append(f'<path d="M1050,{py} H1090 V{ey + eh - 70} H{ex + ew}" stroke="#c00000" stroke-width="3" fill="none"/>')
    o.append(f'<text x="1096" y="{ey + eh - 50}" font-size="11" fill="#c00000">to ESP32 5V</text>')
    o.append(f'<path d="M675,{py} V{py - 75} H1385 V{410 + 50} H1110" stroke="#c00000" stroke-width="3" fill="none"/>')
    o.append(f'<path d="M1385,{410 + 50} V{110 + 50} H1110" stroke="#c00000" stroke-width="3" fill="none"/>')
    o.append(f'<text x="1380" y="{py - 83}" text-anchor="end" font-size="11" fill="#c00000">VBAT_SW to both driver VM pins and to the divider top</text>')
    o.append(f'<text x="30" y="{py + 80}" font-size="12">20 AWG from the pack through the BMS, fuse and switch to the driver VM pins; '
             'the TT motor leads (28 AWG) as supplied. Charge with both pack leads unplugged.</text>')
    o.append('<text x="30" y="40" font-size="20" font-weight="bold">Mecanum wheel robot - wiring</text>')
    o.append('<text x="30" y="64" font-size="12">Pin map is the single source for firmware-spec.md and the build guide. '
             'All grounds meet at the ESP32 GND. No mains anywhere. Flash with the battery switch off.</text>')
    o.append("</svg>")
    path = os.path.join(ROOT, "docs", "wiring.svg")
    open(path, "w").write("\n".join(o))
    print("wrote", path)


if __name__ == "__main__":
    svg()
    ok = True
    if os.path.exists(os.path.join(ROOT, "docs", "build-guide.md")):
        ok &= check_guide()
    if os.path.exists(os.path.join(ROOT, "docs", "firmware-spec.md")):
        ok &= check_spec()
    sys.exit(0 if ok else 1)
