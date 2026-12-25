"""Stand-ins for bought parts, built from datasheet / maker-model dimensions (docs/sources.md S-ids).

Each returns a cadquery Workplane in the assembly frame. Masses (MASS_G) are typical values for the mass budget and
the centre-of-mass check only.
"""
import math
import cadquery as cq
from params import *
from geom import box, zcyl, xcyl, ycyl, hex_x

MASS_G = dict(motor=30.6, wheel=45.0, esp32=9.0, driver=2.0, buck=3.0, battery=102.0, rocker=2.0, fuse=6.0,
              wires=25.0, strap=3.0, bms=3.0)


def _place(shape, name):
    """FR is the base pose; the other corners are the real motor turned, not mirrored."""
    if name == "FR":
        return shape
    if name == "FL":     # 180 deg about the y axis through the axle height
        return shape.rotate((0, 0, AXLE_Z), (0, 1, AXLE_Z), 180)
    if name == "RL":     # 180 deg about z
        return shape.rotate((0, 0, 0), (0, 0, 1), 180)
    if name == "RR":
        return _place(shape, "FL").rotate((0, 0, 0), (0, 0, 1), 180)
    raise KeyError(name)


def place(shape, name):
    return _place(shape, name)


def axle_point(name):
    sx, sy, _ = WHEELS[name]
    return (sx, sy * HALF_WB, AXLE_Z)


def motor_fr():
    """TT motor in the FR pose (S20b, measured): motor frame x -> robot z, y -> robot x, z -> robot y."""
    xm, ya, z = MOTOR_X_MID, HALF_WB, AXLE_Z
    gb = box(MOTOR_X_IN, MOTOR_X_OUT, ya - 25.8, ya + TT_GB_END, z - TT_H / 2, z + TT_H / 2)
    gb = gb.edges("|X and >Y").fillet(4.0)
    low = ycyl(xm, z, ya - TT_BODY_END, ya - 25.8 + 0.01, 22.3).intersect(
        box(xm - 8.1, MOTOR_X_OUT, ya - TT_BODY_END, ya - 25.8 + 0.01, z - 12, z + 12))
    can = ycyl(xm, z, ya - TT_CAN_END, ya - TT_BODY_END + 0.01, TT_CAN_D).intersect(
        box(xm - 6.9, xm + 8.1, ya - TT_CAN_END, ya - TT_BODY_END + 0.01, z - 11, z + 11))
    nub = ycyl(xm, z, ya - TT_TOTAL_BACK, ya - TT_CAN_END + 0.01, 2.0)
    tab = box(xm - TT_TAB[1], xm + TT_TAB[1], ya + TT_GB_END - 0.01, ya + TT_TAB[2], z - TT_TAB[0], z + TT_TAB[0])
    tab = tab.cut(xcyl(ya + 14.0, z, xm - 2, xm + 2, 3.0))
    peg = xcyl(ya - TT_PEG_BACK, z, MOTOR_X_IN - TT_PEG_H, MOTOR_X_IN + 0.01, TT_PEG_D)
    m = gb.union(low).union(can).union(nub).union(tab).union(peg)
    for dz in (-2.0, 2.0):   # solder tabs on the outer side of the can
        zz = z + (5.0 if dz > 0 else -5.0)
        m = m.union(box(xm + 8.1 - 0.01, xm + 8.5, ya - 49.0, ya - 47.0, zz - 3.0, zz + 3.0))
    for dz in (-TT_HOLE_SPREAD, TT_HOLE_SPREAD):
        m = m.cut(xcyl(ya - TT_HOLE_BACK, z + dz, MOTOR_X_IN - 2, MOTOR_X_OUT + 1, TT_HOLE_D))
    # the shaft passes through the gearbox: leave its bore so the separate shaft body does not overlap
    m = m.cut(xcyl(ya, z, MOTOR_X_IN - 2, MOTOR_X_OUT + 1, TT_SHAFT_D))
    return m


def motor(name):
    return place(motor_fr(), name)


def shaft(name):
    s = xcyl(HALF_WB, AXLE_Z, MOTOR_X_MID - TT_T / 2 - TT_SHAFT_OUT, MOTOR_X_MID + TT_T / 2 + TT_SHAFT_OUT,
             TT_SHAFT_D)
    return place(s, name)


def wheel_envelope(name):
    """Full swept volume of the turning wheel (60 x 31 cylinder) - used by the clearance checks."""
    return place(xcyl(HALF_WB, AXLE_Z, WHEEL_X0, WHEEL_X1, WHEEL_D), name)


def _roller_axes(hand, angle):
    """(centre, unit axis) of each roller, FR pose (axle along x at y = HALF_WB, z = AXLE_Z)."""
    rc = WHEEL_D / 2 - ROLLER_D / 2
    out = []
    for k in range(ROLLERS):
        phi = math.radians(-90.0 + angle + k * 360.0 / ROLLERS)
        a = phi + math.pi / 2           # rotation that takes the bottom (contact) position to this one
        c = (WHEEL_XC, HALF_WB + rc * math.cos(phi), AXLE_Z + rc * math.sin(phi))
        d = (1 / math.sqrt(2), hand * math.cos(a) / math.sqrt(2), hand * math.sin(a) / math.sqrt(2))
        out.append((c, d))
    return out


def wheel(name, angle=0.0, detailed=True):
    """Mecanum wheel with the roller hand of params.WHEELS. Turning the FR-pose model into place (180 deg about y
    or z) keeps the line of the floor-contact roller axis, so the model is built with the corner's own hand."""
    sx, sy, hand = WHEELS[name]
    if not detailed:
        return wheel_envelope(name)
    h0 = hand
    env = xcyl(HALF_WB, AXLE_Z, WHEEL_X0, WHEEL_X1, WHEEL_D)
    w = xcyl(HALF_WB, AXLE_Z, WHEEL_X0, WHEEL_X0 + 2.5, HUB_D)
    w = w.union(xcyl(HALF_WB, AXLE_Z, WHEEL_X1 - 2.5, WHEEL_X1, HUB_D))
    w = w.union(xcyl(HALF_WB, AXLE_Z, WHEEL_X0 + 2.4, WHEEL_X1 - 2.4, 16.0))
    L = WHEEL_W * math.sqrt(2) + 4
    for c, d in _roller_axes(h0, angle):
        p = cq.Vector(c[0] - d[0] * L / 2, c[1] - d[1] * L / 2, c[2] - d[2] * L / 2)
        r = cq.Workplane("XY").add(cq.Solid.makeCylinder(ROLLER_D / 2, L, p, cq.Vector(*d)))
        w = w.union(r.intersect(env))
    w = w.cut(xcyl(HALF_WB, AXLE_Z, WHEEL_X0 - 1, WHEEL_X1 + 1, TT_SHAFT_D))
    return place(w, name)


def contact_roller_axis(name):
    """Unit axis (x, y) of the roller touching the floor, for the guide / firmware sign check."""
    sx, sy, hand = WHEELS[name]
    return (1 / math.sqrt(2), hand / math.sqrt(2))


def esp32():
    """ESP32-S3-DevKitC-1 v1.1 (S17), built along x as in the drawing, then turned so the USB end faces +y."""
    x1 = ESP_USB_Y1
    x0 = x1 - ESP_L
    y0, y1 = -ESP_W / 2, ESP_W / 2
    z0 = DECK_TOP
    b = box(x0, x1, y0, y1, z0, z0 + ESP_PCB_T)
    b = b.union(box(x0 - ESP_ANT, x0 - ESP_ANT + 25.5, -9, 9, z0 + ESP_PCB_T, z0 + ESP_PCB_T + 3.1))
    for (ux0, ux1) in ((1.9, 10.1), (15.3, 23.5)):
        b = b.union(box(x1 - 6.3, x1 - 1.03, y0 + ux0, y0 + ux1, z0 + ESP_PCB_T, z0 + ESP_PCB_T + 3.2))
    xf = x1 - ESP_PIN_FIRST
    xl = xf - (ESP_PINS - 1) * 2.54
    for r in (y0 + ESP_PIN_EDGE, y1 - ESP_PIN_EDGE):
        b = b.union(box(xl - 1.27, xf + 1.27, r - 1.27, r + 1.27, z0 - ESP_HDR_PLASTIC, z0 + 0.01))
        b = b.union(box(xl - 0.32, xf + 0.32, r - 0.32, r + 0.32, z0 - ESP_HDR_PLASTIC - ESP_PIN_BELOW,
                        z0 - ESP_HDR_PLASTIC + 0.01))
    return b.rotate((0, 0, 0), (0, 0, 1), 90)


def esp_slots():
    """Two deck slots (x0, x1, y0, y1) for the header spacer strips, in the assembly frame."""
    yf = ESP_USB_Y1 - ESP_PIN_FIRST
    yl = yf - (ESP_PINS - 1) * 2.54
    rows = (ESP_W / 2 - ESP_PIN_EDGE, -(ESP_W / 2 - ESP_PIN_EDGE))
    return [(r - 1.27 - ESP_SLOT_CLR, r + 1.27 + ESP_SLOT_CLR, yl - 1.27 - ESP_SLOT_CLR, yf + 1.27 + ESP_SLOT_CLR)
            for r in rows]


def driver(key):
    """TB6612FNG carrier 0.60 x 0.80 in (S7), headers soldered pins up, long side along y."""
    x0, x1, y0, y1 = TB_POCKETS[key]
    ZF = DECK_TOP - POCKET_DEPTH   # recess floor
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    w, l = 15.24, 20.32
    b = box(cx - w / 2, cx + w / 2, cy - l / 2, cy + l / 2, ZF, ZF + 1.6)
    for xx in (cx - w / 2 + 1.27, cx + w / 2 - 1.27):
        b = b.union(box(xx - 1.27, xx + 1.27, cy - l / 2 + 0.3, cy + l / 2 - 0.3, ZF + 1.6, ZF + 10.1))
    return b


def buck():
    """MP1584EN module 22 x 17 x 4 mm (S18)."""
    x0, x1, y0, y1 = BUCK_POCKET
    ZF = DECK_TOP - POCKET_DEPTH   # recess floor
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    b = box(cx - 11, cx + 11, cy - 8.5, cy + 8.5, ZF, ZF + 1.2)
    b = b.union(box(cx - 3.5, cx + 3.5, cy - 3.5, cy + 3.5, ZF + 1.2, ZF + 4.0))
    b = b.union(box(cx + 5, cx + 9.5, cy - 7.5, cy - 3.0, ZF + 1.2, ZF + 4.0))
    return b


def battery():
    L, W, H = BATTERY
    x, y = BATTERY_XY
    ZF = DECK_TOP - POCKET_DEPTH   # battery recess floor
    return box(x - W / 2, x + W / 2, y - L / 2, y + L / 2, ZF, ZF + H)


def bms():
    """2S BMS board 16 x 41 x 3.5 mm (S23) on foam tape (BMS_TAPE) on the deck top; tape included in the stand-in."""
    W, L, H = BMS
    x, y = BMS_XY
    return box(x - W / 2, x + W / 2, y - L / 2, y + L / 2, DECK_TOP, DECK_TOP + BMS_TAPE + H)


def rocker():
    x, y = SWITCH_XY
    cw, cl = SWITCH_CUTOUT
    body = box(x - cw / 2 + 0.1, x + cw / 2 - 0.1, y - cl / 2 + 0.1, y + cl / 2 - 0.1, DECK_Z0 - 12, DECK_TOP)
    bezel = box(x - 5.25, x + 5.25, y - 7.5, y + 7.5, DECK_TOP, DECK_TOP + 2)
    return body.union(bezel).union(box(x - 3.5, x + 3.5, y - 5.5, y + 5.5, DECK_TOP + 2, DECK_TOP + 5))


def m3_insert(x, y, z_entry, into=-1):
    z_end = z_entry + into * M3_INSERT_LEN
    t = zcyl(x, y, z_entry, z_end, M3_INSERT_OD)
    return t.cut(zcyl(x, y, min(z_entry, z_end) - 1, max(z_entry, z_end) + 1, 3.0))


def socket_screw_up(x, y, z_seat, length):
    """ISO 4762 M3: head below z_seat, shank up."""
    return zcyl(x, y, z_seat, z_seat + length, 3.0).union(zcyl(x, y, z_seat - M3_HEAD_H, z_seat, M3_HEAD_D))


def motor_screw_fr(dz):
    """ISO 7380 M3 x 25 button head: head on the motor's wheel-side face, shank through motor and wall."""
    y, z = HALF_WB - TT_HOLE_BACK, AXLE_Z + dz
    s = xcyl(y, z, MOTOR_X_OUT - 25.0, MOTOR_X_OUT, 3.0)
    return s.union(xcyl(y, z, MOTOR_X_OUT, MOTOR_X_OUT + M3_BH_H, M3_BH_D))


def motor_nut_fr(dz):
    """ISO 4032 M3 nut seated at the bottom of its wall pocket (pocket opens on the wall's inner face)."""
    y, z = HALF_WB - TT_HOLE_BACK, AXLE_Z + dz
    xb = WALL_X0 + NUT_POCKET_DEPTH
    n = hex_x(y, z, xb - M3_NUT_T, xb, M3_NUT_AF)
    return n.cut(xcyl(y, z, xb - M3_NUT_T - 1, xb + 1, 3.0))
