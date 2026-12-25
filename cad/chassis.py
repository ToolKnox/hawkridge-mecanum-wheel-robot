"""Chassis = the deck and everything that hangs under it: four motor walls with shaft slots, peg grooves, screw holes
and nut pockets, two long beams, two cross ribs, four bumper bosses with insert holes; on top the driver and buck
recesses and the battery recess (1 mm deep, the deck top stays flat); through the deck the ESP32 header slots, wire slots, strap slots and the switch cut-out.

Modelled in the assembly frame. Prints deck-top-down (rotated 180 deg about x): every wall, rib and boss then grows
up from the bed, the nut pockets open sideways with a vertex on top, the shaft and peg slots open at the top.
"""
from params import *
from geom import box, zcyl, xcyl, plate_outline, hex_x
import bought


def motor_wall_cuts(s, e):
    """Cuts for the motor of side s (x sign) and end e (y sign), built for the right side and mirrored by s."""
    ya = e * HALF_WB
    cuts = []
    x_in, x_out = (WALL_X0, WALL_X1) if s > 0 else (-WALL_X1, -WALL_X0)
    # inner shaft stub: slot from the wall bottom up to the axle, round top
    cuts.append(box(x_in - 1, x_out + 1, ya - SHAFT_SLOT_W / 2, ya + SHAFT_SLOT_W / 2, WALL_Z0 - 1, AXLE_Z))
    cuts.append(xcyl(ya, AXLE_Z, x_in - 1, x_out + 1, SHAFT_SLOT_W))
    # peg groove on the motor side of the wall
    yp = ya - e * TT_PEG_BACK
    gx0, gx1 = (WALL_X1 - PEG_GROOVE_DEPTH, WALL_X1 + 1) if s > 0 else (-WALL_X1 - 1, -WALL_X1 + PEG_GROOVE_DEPTH)
    cuts.append(box(gx0, gx1, yp - PEG_GROOVE_W / 2, yp + PEG_GROOVE_W / 2, WALL_Z0 - 1, AXLE_Z))
    cuts.append(xcyl(yp, AXLE_Z, gx0, gx1, PEG_GROOVE_W))
    # two screw holes + nut pockets (pocket on the inner face)
    yh = ya - e * TT_HOLE_BACK
    for dz in (-TT_HOLE_SPREAD, TT_HOLE_SPREAD):
        cuts.append(xcyl(yh, AXLE_Z + dz, x_in - 1, x_out + 1, M3_CLEAR))
        if s > 0:
            cuts.append(hex_x(yh, AXLE_Z + dz, WALL_X0 - 1, WALL_X0 + NUT_POCKET_DEPTH, NUT_POCKET_AF))
        else:
            cuts.append(hex_x(yh, AXLE_Z + dz, -WALL_X0 - NUT_POCKET_DEPTH, -WALL_X0 + 1, NUT_POCKET_AF))
    return cuts


def recess(x0, x1, y0, y1):
    """Pocket cut POCKET_DEPTH into the deck top (prints as a short bridge 1 mm above the bed)."""
    return box(x0, x1, y0, y1, DECK_TOP - POCKET_DEPTH, DECK_TOP + 1)


def make():
    hw = DECK_HALF_W
    body = plate_outline(-hw, hw, DECK_Y0, DECK_Y1, DECK_CORNER, DECK_Z0, DECK_TOP)
    for s in (1, -1):
        xa, xb = (WALL_X0, WALL_X1) if s > 0 else (-WALL_X1, -WALL_X0)
        body = body.union(box(xa, xb, -BEAM_Y, BEAM_Y, BEAM_Z0, DECK_Z0 + 0.5))
        for e in (1, -1):
            y0, y1 = sorted((e * (HALF_WB + WALL_Y[0]), e * (HALF_WB + WALL_Y[1])))
            body = body.union(box(xa, xb, y0, y1, WALL_Z0, DECK_Z0 + 0.5))
    for e in (1, -1):
        y0, y1 = sorted((e * CROSS_RIB_Y[0], e * CROSS_RIB_Y[1]))
        body = body.union(box(-WALL_X0 - 0.5, WALL_X0 + 0.5, y0, y1, BEAM_Z0, DECK_Z0 + 0.5))
    for sx in (1, -1):
        for sy in (1, -1):
            body = body.union(zcyl(sx * BOSS_XY[0], sy * BOSS_XY[1], BOSS_Z0, DECK_Z0 + 0.5, BOSS_D))
    # ---- cuts ----
    # on top: driver, buck and battery recesses (nothing stands above DECK_TOP)
    for (x0, x1, y0, y1) in list(TB_POCKETS.values()) + [BUCK_POCKET, BATTERY_POCKET]:
        body = body.cut(recess(x0, x1, y0, y1))
    for s in (1, -1):
        for e in (1, -1):
            for c in motor_wall_cuts(s, e):
                body = body.cut(c)
    for sx in (1, -1):
        for sy in (1, -1):
            body = body.cut(zcyl(sx * BOSS_XY[0], sy * BOSS_XY[1], BOSS_Z0 - 1, DECK_Z0, M3_INSERT_HOLE))
    for (x0, x1, y0, y1) in bought.esp_slots():
        body = body.cut(box(x0, x1, y0, y1, DECK_Z0 - 1, DECK_TOP + 1))
    for (xs, ys) in WIRE_SLOTS:
        body = body.cut(box(xs[0], xs[1], ys[0], ys[1], DECK_Z0 - 1, DECK_TOP + 1))
    for (x, y) in STRAP_SLOTS:
        w, l = STRAP_SLOT
        body = body.cut(box(x - w / 2, x + w / 2, y - l / 2, y + l / 2, DECK_Z0 - 1, DECK_TOP + 1))
    sw, sl = SWITCH_CUTOUT
    body = body.cut(box(SWITCH_XY[0] - sw / 2, SWITCH_XY[0] + sw / 2, SWITCH_XY[1] - sl / 2, SWITCH_XY[1] + sl / 2,
                        DECK_Z0 - 1, DECK_TOP + 1))
    return body


if __name__ == "__main__":
    s = make().val()
    bb = s.BoundingBox()
    print("chassis valid", s.isValid(), "volume", round(s.Volume(), 1), "bbox",
          [round(v, 2) for v in (bb.xmin, bb.xmax, bb.ymin, bb.ymax, bb.zmin, bb.zmax)])
