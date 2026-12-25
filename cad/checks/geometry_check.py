"""Geometry acceptance for mecanum-wheel-robot (originals rule 4). Re-runnable by the reviewer:

    cd cad && ../../../.tools/cq-venv/bin/python export.py && ../../../.tools/cq-venv/bin/python checks/geometry_check.py

Checks
 1. every STL in out/stl is manifold (vertices welded by exact position, every edge shared by exactly two
    triangles, consistent orientation, no degenerate triangles) and its bbox equals the CAD part's (tol 0.01 mm)
 2. assembly interference: pairwise intersection volume of every part; overlaps only where declared
 3. every screw has a hole on each listed part whose axis lies <= 0.05 mm from the screw axis, with the expected
    diameter (motor holes are checked on the TT motor stand-in, wall holes on the chassis)
 4. moving parts: the four wheels (9 rollers, so the shape repeats every 40 deg) sampled every 5 deg over one
    40 deg period (= every 5 deg of a full turn); no contact with anything but
    their own shaft; the full 60 x 31 wheel envelope keeps >= MOVE_CLR from every other part; the inner shaft stubs
    keep >= MOVE_CLR from the chassis slots and everything else
 5. roller pattern and drive math: the floor-contact roller of each placed wheel has the hand in params.WHEELS, the
    top rollers form an X seen from above, and the firmware-spec mixing (docs/firmware-spec.md section 5) driven
    through the roller constraints gives pure forward, pure right strafe and pure clockwise turn
 6. keep-outs: Dupont plugs under the ESP32 header slots; battery recess length/width for the pack range, and the
    driver/buck/battery stand-ins inside their recesses on the recess floor
 7. envelope: ground contacts = the four wheels only, ground clearance, print-bed fit, mass, centre of mass inside
    the wheel rectangle, static load per wheel, print estimates
 8. bed contact: each print shape (fresh CAD, tessellated) and each STL on disk; downward-facing triangles grouped by
    height. The largest downward face must lie at z = 0; for the chassis it must be the deck face (its xy extent ==
    the part's), so the part stands on the flat deck top and needs no supports
Writes checks/results.json (or results-mutation-<m>.json) and prints a summary. Exit code 1 on any failure.
MUTATE=hole|overlap|wheel|hand|slot|stops breaks the design on purpose; the check must then FAIL (self-test).
"""
import itertools
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CAD = os.path.dirname(HERE)
sys.path.insert(0, CAD)
os.chdir(CAD)

import cadquery as cq  # noqa: E402
from OCP.BRepAdaptor import BRepAdaptor_Surface  # noqa: E402
from OCP.BRepExtrema import BRepExtrema_DistShapeShape  # noqa: E402
import params  # noqa: E402
from params import *  # noqa: E402,F401
import assembly  # noqa: E402
import bought  # noqa: E402
import export  # noqa: E402
from geom import box, xcyl  # noqa: E402

TOL_BBOX = 0.01
TOL_AXIS = 0.05
VOL_EPS = 1e-3       # mm^3: below this an intersection is numerical contact
GROUND_MIN = 10.0    # every non-wheel part at least this far above the floor
COM_MARGIN = 20.0    # centre of mass at least this far inside the wheel-contact rectangle
LOAD_MIN = 0.18      # each wheel carries at least 18 % of the weight (rigid chassis, flat floor)
STEEL = 7.9e-3       # g/mm^3, fasteners
CHECK_PARTS = ("chassis", "bumper_front", "bumper_rear", "motor_FL", "motor_FR", "motor_RL", "motor_RR")
ANGLE_STEP = 5
ROLLER_PERIOD = 360 // ROLLERS   # 40 deg: the roller wheel repeats itself, so one period covers the full turn


def read_stl(path):
    data = open(path, "rb").read()
    tris = []
    if data[:5] == b"solid" and b"facet" in data[:400]:
        verts = [tuple(float(v) for v in line.split()[1:4]) for line in data.decode().splitlines()
                 if line.split()[:1] == ["vertex"]]
        tris = [verts[i:i + 3] for i in range(0, len(verts), 3)]
    else:
        n = struct.unpack("<I", data[80:84])[0]
        for i in range(n):
            v = struct.unpack("<12f", data[84 + 50 * i:84 + 50 * i + 48])
            tris.append([v[3:6], v[6:9], v[9:12]])
    return tris


def stl_check(path):
    tris = read_stl(path)
    idx, faces = {}, []
    for t in tris:
        faces.append([idx.setdefault(v, len(idx)) for v in t])
    degenerate = sum(1 for f in faces if len(set(f)) < 3)
    edges = {}
    for f in faces:
        for a, b in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            edges.setdefault((min(a, b), max(a, b)), []).append((a, b))
    bad = sum(1 for e in edges.values() if len(e) != 2)
    misoriented = sum(1 for e in edges.values() if len(e) == 2 and e[0] == e[1])
    xs, ys, zs = zip(*idx.keys())
    bb = [min(xs), min(ys), min(zs), max(xs), max(ys), max(zs)]
    return dict(triangles=len(faces), vertices=len(idx), non_manifold_edges=bad, misoriented_edges=misoriented,
                degenerate=degenerate, bbox=[round(v, 4) for v in bb])


def cyl_axes(shape):
    out = []
    for f in shape.Faces():
        if f.geomType() != "CYLINDER":
            continue
        c = BRepAdaptor_Surface(f.wrapped).Cylinder()
        loc, d = c.Location(), c.Axis().Direction()
        out.append(dict(p=(loc.X(), loc.Y(), loc.Z()), d=(d.X(), d.Y(), d.Z()), r=c.Radius()))
    return out


def axis_distance(p0, d0, p1):
    v = [p1[i] - p0[i] for i in range(3)]
    t = sum(v[i] * d0[i] for i in range(3))
    return math.sqrt(sum((v[i] - t * d0[i]) ** 2 for i in range(3)))


def bb_overlap(a, b, m=0.0):
    return not (a.xmax < b.xmin - m or b.xmax < a.xmin - m or a.ymax < b.ymin - m or b.ymax < a.ymin - m or
                a.zmax < b.zmin - m or b.zmax < a.zmin - m)


def inter_vol(a, b):
    try:
        return a.intersect(b).Volume()
    except Exception:  # pragma: no cover
        return float("nan")


def dist(a, b):
    d = BRepExtrema_DistShapeShape(a.wrapped, b.wrapped)
    d.Perform()
    return d.Value()


def mixing(fwd, right, turn):
    """docs/firmware-spec.md section 5 (before normalisation): wheel rim speeds FL, FR, RL, RR."""
    return dict(FL=fwd + right + turn, FR=fwd - right - turn, RL=fwd - right + turn, RR=fwd + right - turn)


def turn_vec(name, v):
    """Direction vector of the FR pose turned to corner `name` (same turns as bought.place)."""
    x, y, z = v
    return {"FR": (x, y, z), "FL": (-x, y, -z), "RL": (-x, -y, z), "RR": (x, -y, -z)}[name]


def apply_mutation():
    m = os.environ.get("MUTATE", "")
    orig = assembly.parts
    if m == "hole":       # one motor screw 0.1 mm off its holes
        s = assembly.SCREWS[0]
        s["p"] = (s["p"][0], s["p"][1] + 0.1, s["p"][2])
    elif m == "overlap":  # battery sunk 0.5 mm into the deck
        def parts(wheel_angle=0.0, detailed=True):
            P = orig(wheel_angle, detailed)
            for p in P:
                if p["name"] == "battery":
                    p["shape"] = p["shape"].translate((0, 0, -0.5))
            return P
        assembly.parts = parts
    elif m == "wheel":    # wheel sits 1 mm closer to the motor: must fail the moving clearance to the button heads
        params.WHEEL_X0 -= 1.0
        params.WHEEL_X1 -= 1.0
        params.WHEEL_XC -= 1.0
        bought.WHEEL_X0, bought.WHEEL_X1, bought.WHEEL_XC = params.WHEEL_X0, params.WHEEL_X1, params.WHEEL_XC
    elif m == "hand":     # front-left wheel of the wrong hand: roller pattern / drive math must fail
        params.WHEELS["FL"] = (-1, 1, -1)
    elif m == "stops":    # package version: raised battery stops (+4.0) and driver/buck rims (+1.6) on the deck top
        import chassis
        orig_make = chassis.make

        def make_with_stops():
            body = orig_make()
            for (x0, x1, y0, y1) in list(TB_POCKETS.values()) + [BUCK_POCKET]:
                w, h = 1.6, 1.6
                ring = box(x0 - w, x1 + w, y0 - w, y1 + w, DECK_TOP - 0.5, DECK_TOP + h)
                body = body.union(ring.cut(box(x0, x1, y0, y1, DECK_TOP - 2, DECK_TOP + h + 1)))
            for (x0, x1, y0, y1) in [(-14.0, 14.0, 1.5, 3.5), (-14.0, 14.0, -73.5, -71.5)]:
                body = body.union(box(x0, x1, y0, y1, DECK_TOP - 0.5, DECK_TOP + 4.0))
            return body
        chassis.make = make_with_stops
    elif m == "slot":     # ESP32 header slots 0.8 mm narrower (clearance is 0.3 per side): spacer must hit the deck
        import chassis
        orig_slots = bought.esp_slots
        chassis.bought.esp_slots = lambda: [(a + 0.4, b - 0.4, c + 0.4, d - 0.4) for (a, b, c, d) in orig_slots()]
    return m


def main():
    res, fail = dict(ok=True), []
    res["mutation"] = apply_mutation()

    # 1. STL manifold + bbox (the STL files on disk vs the CAD built now)
    shapes, _ = export.printed_shapes()
    st = {}
    for fname, r in shapes.items():
        cad_bb = [round(v, 4) for v in export.tight_bbox(r["shape"])]
        s = stl_check(os.path.join(CAD, "out", "stl", f"{fname}.stl"))
        s["cad_bbox"] = cad_bb
        s["bbox_max_dev"] = round(max(abs(a - b) for a, b in zip(s["bbox"], cad_bb)), 5)
        s["ok"] = (s["non_manifold_edges"] == 0 and s["misoriented_edges"] == 0 and s["degenerate"] == 0
                   and s["bbox_max_dev"] <= TOL_BBOX)
        if not s["ok"]:
            fail.append(f"stl {fname}")
        st[fname] = s
    res["stl"] = st

    # 2. interference (wheels with rollers, angle 0)
    P = assembly.parts()
    solids = {p["name"]: p["shape"].val() for p in P}
    kinds = {p["name"]: p["kind"] for p in P}
    boxes = {n: s.BoundingBox() for n, s in solids.items()}
    inter = []
    for a, b in itertools.combinations(sorted(solids), 2):
        if not bb_overlap(boxes[a], boxes[b]):
            continue
        v = inter_vol(solids[a], solids[b])
        if v > VOL_EPS or v != v:
            why = assembly.declared(a, b)
            inter.append(dict(a=a, b=b, volume_mm3=round(v, 4), declared=why))
            if not why:
                fail.append(f"interference {a}/{b} {v:.4f}")
    res["interference"] = inter

    # 3. screw holes
    axes = {n: cyl_axes(solids[n]) for n in CHECK_PARTS}
    sc = []
    for s in assembly.SCREWS:
        row = dict(screw=s["name"], size=s["size"], parts={})
        for part, dia in s["holes"].items():
            cands = [c for c in axes[part] if abs(abs(sum(c["d"][i] * s["d"][i] for i in range(3))) - 1) < 1e-6
                     and abs(2 * c["r"] - dia) < 1e-3]
            best = min((axis_distance(s["p"], s["d"], c["p"]) for c in cands), default=None)
            ok = best is not None and best <= TOL_AXIS
            row["parts"][part] = dict(hole_d=dia, axis_offset=None if best is None else round(best, 5), ok=ok)
            if not ok:
                fail.append(f"hole {s['name']} on {part}")
        sc.append(row)
    res["screws"] = sc

    # 4. moving parts
    corners = assembly.CORNERS
    travel = []
    for c in corners:
        others = {n: o for n, o in solids.items() if n not in (f"wheel_{c}", f"shaft_{c}")}
        for ang in range(0, ROLLER_PERIOD, ANGLE_STEP):
            w = bought.wheel(c, ang).val()
            wb = w.BoundingBox()
            hits = [(n, round(inter_vol(w, o), 4)) for n, o in others.items()
                    if bb_overlap(wb, boxes[n]) and inter_vol(w, o) > VOL_EPS]
            travel.append(dict(angle=ang, wheel=c, hits=hits))
            if hits:
                fail.append(f"wheel {c} at {ang} hits {hits}")
    wclear, sclear = {}, {}
    for c in corners:
        env = bought.wheel_envelope(c).val()
        near = {n: o for n, o in solids.items() if n not in (f"wheel_{c}", f"shaft_{c}")
                and bb_overlap(env.BoundingBox(), boxes[n], 6.0)}
        dmin = {n: round(dist(env, o), 3) for n, o in near.items()}
        wclear[c] = dmin
        for n, d in dmin.items():
            if d < MOVE_CLR - 1e-6:
                fail.append(f"wheel {c} envelope clearance to {n} {d} < {MOVE_CLR}")
        sh = solids[f"shaft_{c}"]
        near = {n: o for n, o in solids.items() if n not in (f"wheel_{c}", f"shaft_{c}", f"motor_{c}")
                and bb_overlap(sh.BoundingBox(), boxes[n], 6.0)}
        ds = {n: round(dist(sh, o), 3) for n, o in near.items()}
        sclear[c] = ds
        for n, d in ds.items():
            if d < MOVE_CLR - 1e-6:
                fail.append(f"shaft {c} clearance to {n} {d} < {MOVE_CLR}")
    res["moving"] = dict(wheel_samples=len(travel), angle_step_deg=ANGLE_STEP, sampled_period_deg=ROLLER_PERIOD,
                         wheel_collisions=[t for t in travel if t["hits"]], wheel_envelope_min_distance=wclear,
                         shaft_min_distance=sclear)

    # 5. roller pattern + drive math
    pattern, cons = {}, {}
    for c in corners:
        hand = params.WHEELS[c][2]
        rc = WHEEL_D / 2 - ROLLER_D / 2
        low = top = None
        for ang in (0.0, 180.0 / ROLLERS):   # one of the two poses has a roller exactly at the bottom / top
            placed = [(assembly._pt(c, ctr), turn_vec(c, d)) for ctr, d in bought._roller_axes(hand, ang)]
            for r in placed:
                if abs(r[0][2] - (AXLE_Z - rc)) < 1e-6 and abs(abs(r[0][1]) - HALF_WB) < 1e-6:
                    low = r
                if abs(r[0][2] - (AXLE_Z + rc)) < 1e-6 and abs(abs(r[0][1]) - HALF_WB) < 1e-6:
                    top = r
        a = low[1]
        sgn = 1 if a[0] >= 0 else -1
        a_xy = (sgn * a[0], sgn * a[1])
        t = top[1]
        sgn = 1 if t[0] >= 0 else -1
        t_xy = (sgn * t[0], sgn * t[1])
        sx, sy, want_hand = WHEELS[c]  # the design table (unmutated copy kept in params at import time)
        pattern[c] = dict(contact_axis_xy=[round(v, 3) for v in a_xy], top_axis_xy=[round(v, 3) for v in t_xy],
                          contact_roller_centre_z=round(low[0][2], 3))
        cons[c] = a_xy
    # top rollers form an X: each top roller line points at the robot centre (through its own corner diagonal)
    # FL top roller runs (1, -1) = "\\", FR (1, 1) = "/", RL "/", RR "\\": y sign == x sign * y sign of the corner
    x_ok = all(pattern[c]["top_axis_xy"][1] * WHEELS[c][0] * WHEELS[c][1] > 0 for c in corners)
    # drive math: rim speeds from the spec mixing -> body velocity via the roller constraints
    import numpy as np
    pos = {c: (WHEELS[c][0] * WHEEL_XC, WHEELS[c][1] * HALF_WB) for c in corners}
    A = []
    for c in corners:
        ax, ay = cons[c]
        x, y = pos[c]
        # (v_point - u d) . a = 0, d = (0, 1); v_point = (vx - w y, vy + w x), w counter-clockwise
        A.append((ax, ay, -ax * y + ay * x, ay))
    A = np.array(A)
    drive = {}
    for label, cmd, want in (("forward", (1, 0, 0), "vy"), ("strafe_right", (0, 1, 0), "vx"),
                             ("turn_cw", (0, 0, 1), "-w")):
        u = mixing(*cmd)
        b = np.array([A[i, 3] * u[c] for i, c in enumerate(corners)])
        sol, resid, _, _ = np.linalg.lstsq(A[:, :3], b, rcond=None)
        vx, vy, w = sol
        err = float(np.linalg.norm(A[:, :3] @ sol - b))
        if want == "vy":
            ok = vy > 0.5 and abs(vx) < 1e-6 and abs(w) < 1e-9
        elif want == "vx":
            ok = vx > 0.5 and abs(vy) < 1e-6 and abs(w) < 1e-9
        else:
            ok = w < 0 and abs(vx) < 1e-6 and abs(vy) < 1e-6
        ok = bool(ok and err < 1e-6)
        drive[label] = dict(vx=round(vx, 4), vy=round(vy, 4), w_ccw=round(w, 6), residual=round(err, 8), ok=ok)
        if not ok:
            fail.append(f"drive math {label} {drive[label]}")
    res["rollers"] = dict(pattern=pattern, top_x_pattern=x_ok, drive=drive)
    if not x_ok:
        fail.append("top rollers do not form an X")

    # 6. keep-outs
    keep = {}
    for i, (x0, x1, y0, y1) in enumerate(bought.esp_slots()):
        zone = box(x0 - 1.5, x1 + 1.5, y0 - 1.5, y1 + 1.5, DECK_Z0 - 16.0, DECK_Z0).val()   # Dupont plugs + bend
        hits = [n for n, o in solids.items() if n != "esp32" and bb_overlap(zone.BoundingBox(), boxes[n])
                and inter_vol(zone, o) > VOL_EPS]
        keep[f"dupont_row_{i}"] = hits
        if hits:
            fail.append(f"dupont keep-out {i} hit by {hits}")
    bx0, bx1, by0, by1 = BATTERY_POCKET
    keep["battery_recess_mm"] = [round(bx1 - bx0, 2), round(by1 - by0, 2), POCKET_DEPTH]
    keep["battery_range_ok"] = bool(67.0 <= (by1 - by0) - 2.0 and BATTERY[0] <= by1 - by0 and BATTERY[1] <= bx1 - bx0)
    if not keep["battery_range_ok"]:
        fail.append("battery recess size")
    floor = DECK_TOP - POCKET_DEPTH
    seat = {}
    for n, (x0, x1, y0, y1) in (("driver_F", TB_POCKETS["F"]), ("driver_R", TB_POCKETS["R"]), ("buck", BUCK_POCKET),
                                ("battery", BATTERY_POCKET)):
        b = boxes[n]
        ok = (b.xmin >= x0 - 1e-6 and b.xmax <= x1 + 1e-6 and b.ymin >= y0 - 1e-6 and b.ymax <= y1 + 1e-6
              and abs(b.zmin - floor) < 1e-6)
        seat[n] = dict(inside=ok, side_gaps=[round(b.xmin - x0, 2), round(x1 - b.xmax, 2), round(b.ymin - y0, 2),
                                             round(y1 - b.ymax, 2)], z=round(b.zmin, 3))
        if not ok:
            fail.append(f"{n} not seated in its recess")
    keep["recess_seats"] = seat
    res["keep_outs"] = keep

    # 7. envelope, ground, bed, mass, centre of mass, wheel loads
    allbb = cq.Compound.makeCompound(list(solids.values())).BoundingBox()
    lows = {n: round(boxes[n].zmin, 3) for n in solids}
    contacts = sorted(n for n, z in lows.items() if z < 1e-3)
    lowest_other = min((z, n) for n, z in lows.items() if n not in contacts)
    env = dict(footprint_x=round(allbb.xmax - allbb.xmin, 3), footprint_y=round(allbb.ymax - allbb.ymin, 3),
               height=round(allbb.zmax - allbb.zmin, 3), ground_contacts=contacts,
               lowest_non_contact=dict(part=lowest_other[1], z=lowest_other[0]))
    env["ok"] = (contacts == sorted(f"wheel_{c}" for c in corners) and lowest_other[0] >= GROUND_MIN
                 and abs(allbb.zmin) < 1e-6)
    if not env["ok"]:
        fail.append("envelope")
    bed = {}
    for fname, r in shapes.items():
        bb = export.tight_bbox(r["shape"])
        bed[fname] = bb[3] - bb[0] <= 220 and bb[4] - bb[1] <= 220
        if not bed[fname]:
            fail.append(f"bed {fname}")
    env["bed_fit_220"] = bed
    res["envelope"] = env

    est, total_g = {}, 0.0
    for fname, r in shapes.items():
        V = r["shape"].Volume() / 1000.0
        A_ = r["shape"].Area() / 100.0
        shell = min(V, A_ * PERIMETER_T / 10.0)
        used = shell + (V - shell) * INFILL
        g = used * PLA_DENSITY
        est[fname] = dict(qty=r["qty"], solid_cm3=round(V, 2), est_filament_g_each=round(g, 1),
                          est_print_min_each=round(used * 1000.0 / FLOW_MM3_S / 60.0))
        total_g += g * r["qty"]
    src = {"chassis": "chassis", "bumper_front": "bumper", "bumper_rear": "bumper"}
    pts = []
    for n, s in solids.items():
        k = kinds[n]
        if k == "printed":
            m = est[src[n]]["est_filament_g_each"]
        elif k == "fastener":
            m = s.Volume() * STEEL
        else:
            key = n.split("_")[0]
            if key == "shaft":
                continue
            m = bought.MASS_G[key]
        cc = s.Center()
        pts.append((m, cc.x, cc.y, cc.z))
    pts.append((bought.MASS_G["wires"], 0.0, 0.0, DECK_TOP + 3))
    pts.append((bought.MASS_G["fuse"], 28.0, 20.0, DECK_TOP + 5))
    pts.append((bought.MASS_G["strap"], BATTERY_XY[0], BATTERY_XY[1], DECK_TOP + BATTERY[2]))
    M = sum(p[0] for p in pts)
    com = [sum(p[0] * p[i] for p in pts) / M for i in (1, 2, 3)]
    margins = [WHEEL_XC - abs(com[0]), HALF_WB - abs(com[1])]
    # rigid chassis on four equal springs: load share of wheel i = 1/4 + x_c x_i / (4 b^2) + y_c y_i / (4 a^2)
    loads = {c: 0.25 + com[0] * WHEELS[c][0] * WHEEL_XC / (4 * WHEEL_XC ** 2) +
             com[1] * WHEELS[c][1] * HALF_WB / (4 * HALF_WB ** 2) for c in corners}
    res["estimates"] = dict(settings=f"PLA {PLA_DENSITY} g/cm3, {PERIMETER_T} mm perimeters/skins, {int(INFILL * 100)}% "
                                     f"infill, {FLOW_MM3_S} mm3/s average; volume-based, no slicer on this host",
                            parts=est, printed_g=round(total_g, 1), total_mass_g=round(M, 1),
                            com_mm=[round(v, 2) for v in com], com_margins_mm=[round(m, 2) for m in margins],
                            wheel_load_share={c: round(v, 3) for c, v in loads.items()})
    if min(margins) < COM_MARGIN:
        fail.append(f"centre of mass margin {min(margins):.1f} < {COM_MARGIN}")
    if min(loads.values()) < LOAD_MIN:
        fail.append(f"wheel load share {min(loads.values()):.3f} < {LOAD_MIN}")

    # 8. bed contact (print orientation)
    import tempfile
    bedc = {}

    def down_groups(tris):
        g = {}
        for a, b, c in tris:
            u = [b[i] - a[i] for i in range(3)]
            v = [c[i] - a[i] for i in range(3)]
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            ln = math.sqrt(sum(q * q for q in n))
            if ln < 1e-12 or n[2] / ln > -0.9999:
                continue
            z = round((a[2] + b[2] + c[2]) / 3, 3) + 0.0
            e = g.setdefault(z, dict(area=0.0, bb=[1e9, 1e9, -1e9, -1e9]))
            e["area"] += ln / 2
            for p in (a, b, c):
                e["bb"] = [min(e["bb"][0], p[0]), min(e["bb"][1], p[1]), max(e["bb"][2], p[0]), max(e["bb"][3], p[1])]
        return g

    for fname, r in shapes.items():
        pbb = export.tight_bbox(r["shape"])
        tmp = os.path.join(tempfile.gettempdir(), f"bedcheck-{os.getpid()}-{fname}.stl")
        cq.exporters.export(r["shape"], tmp, tolerance=0.02, angularTolerance=0.1)
        for src_name, path in (("cad", tmp), ("stl_file", os.path.join(CAD, "out", "stl", f"{fname}.stl"))):
            tris = read_stl(path)
            zmin = min(p[2] for t_ in tris for p in t_)
            g = down_groups(tris)
            zl, big = max(g.items(), key=lambda kv: kv[1]["area"])
            span_ok = (abs(big["bb"][0] - pbb[0]) < 0.05 and abs(big["bb"][2] - pbb[3]) < 0.05 and
                       abs(big["bb"][1] - pbb[1]) < 0.05 and abs(big["bb"][3] - pbb[4]) < 0.05)
            ok = abs(zl - zmin) < 1e-3 and abs(zmin) < 1e-3 and (span_ok or fname != "chassis")
            bedc[f"{fname}/{src_name}"] = dict(
                bed_contact_mm2=round(g.get(min(g), {}).get("area", 0.0), 1) if abs(min(g) - zmin) < 1e-3 else 0.0,
                largest_down_face=dict(z=zl, area_mm2=round(big["area"], 1), xy_bbox=[round(v, 2) for v in big["bb"]]),
                downward_faces_by_z=[[z, round(e["area"], 1)] for z, e in sorted(g.items())],
                largest_is_full_extent=span_ok, ok=ok)
            if not ok:
                fail.append(f"bed contact {fname} ({src_name}): largest downward face at z={zl}, not the bed face")
        os.remove(tmp)
    res["bed_contact"] = bedc

    res["ok"] = not fail
    res["failures"] = fail
    out_name = "results.json" if not res["mutation"] else f"results-mutation-{res['mutation']}.json"
    with open(os.path.join(HERE, out_name), "w") as f:
        json.dump(res, f, indent=1)
    print("STL:", {k: (v["ok"], v["triangles"], v["bbox_max_dev"]) for k, v in st.items()})
    print("interference (all):", [(i["a"], i["b"], i["volume_mm3"], i["declared"]) for i in inter])
    print("screws:", [(r["screw"], {p: d["axis_offset"] for p, d in r["parts"].items()}) for r in sc])
    print("wheel samples", len(travel), "collisions", len(res["moving"]["wheel_collisions"]))
    print("wheel envelope min distances", {c: min(d.values()) for c, d in wclear.items()},
          "shaft min", {c: min(d.values()) for c, d in sclear.items()})
    print("rollers", json.dumps(res["rollers"]))
    print("keep-outs", keep)
    print("envelope", env)
    print("estimates", json.dumps(res["estimates"]))
    print("bed contact", {k: (v["ok"], v["bed_contact_mm2"], v["downward_faces_by_z"]) for k, v in bedc.items()})
    print("RESULT", "PASS" if res["ok"] else "FAIL", fail)
    sys.exit(0 if res["ok"] else 1)


if __name__ == "__main__":
    main()
