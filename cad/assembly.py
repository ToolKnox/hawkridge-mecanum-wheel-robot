"""Assembly: printed parts + bought stand-ins + fasteners, in the assembly frame.

parts()       -> list of dicts: name, kind (printed|bought|fastener), shape (cq.Workplane), colour (r,g,b)
SCREWS        -> every screw with its axis and the parts that must each carry a hole of the given diameter on it
declared(a,b) -> reason when an overlap between parts a and b is intended (melt-in inserts, threads, shafts)
"""
from params import *
import chassis, bumper, bought as B

PLA_GREY = (0.28, 0.30, 0.33)
PLA_ORANGE = (0.93, 0.45, 0.12)
GOLD = (0.80, 0.65, 0.25)
STEEL = (0.55, 0.55, 0.58)
YELLOW = (0.95, 0.78, 0.15)

CORNERS = ("FL", "FR", "RL", "RR")


def _pt(name, p):
    """Point of the FR pose moved to corner `name` (same turns as bought.place)."""
    x, y, z = p
    if name == "FR":
        return (x, y, z)
    if name == "FL":
        return (-x, y, 2 * AXLE_Z - z)
    if name == "RL":
        return (-x, -y, z)
    if name == "RR":
        return (x, -y, 2 * AXLE_Z - z)


SCREWS = []
for c in CORNERS:
    for k, dz in (("lo", -TT_HOLE_SPREAD), ("hi", TT_HOLE_SPREAD)):
        p = _pt(c, (MOTOR_X_OUT, HALF_WB - TT_HOLE_BACK, AXLE_Z + dz))
        SCREWS.append(dict(name=f"motor {c} {k} M3x25 button", p=p, d=(1, 0, 0), size="M3x25 ISO 7380", length=25.0,
                           holes={f"motor_{c}": TT_HOLE_D, "chassis": M3_CLEAR}))
for e, tag in ((1, "front"), (-1, "rear")):
    for s in (1, -1):
        SCREWS.append(dict(name=f"bumper {tag} {'R' if s > 0 else 'L'} M3x8", p=(s * BOSS_XY[0], e * BOSS_XY[1], BOSS_Z0),
                           d=(0, 0, 1), size="M3x8 ISO 4762", length=8.0,
                           holes={f"bumper_{tag}": M3_CLEAR, "chassis": M3_INSERT_HOLE}))


def parts(wheel_angle=0.0, detailed=True):
    P = []
    add = lambda n, k, s, c: P.append(dict(name=n, kind=k, shape=s, colour=c))
    add("chassis", "printed", chassis.make(), PLA_GREY)
    add("bumper_front", "printed", bumper.make_placed(1), PLA_ORANGE)
    add("bumper_rear", "printed", bumper.make_placed(-1), PLA_ORANGE)
    for c in CORNERS:
        add(f"motor_{c}", "bought", B.motor(c), YELLOW)
        add(f"shaft_{c}", "bought", B.shaft(c), (0.85, 0.85, 0.85))
        add(f"wheel_{c}", "bought", B.wheel(c, wheel_angle, detailed), (0.12, 0.12, 0.13))
    add("esp32", "bought", B.esp32(), (0.10, 0.20, 0.45))
    add("driver_F", "bought", B.driver("F"), (0.55, 0.10, 0.45))
    add("driver_R", "bought", B.driver("R"), (0.55, 0.10, 0.45))
    add("buck", "bought", B.buck(), (0.10, 0.40, 0.25))
    add("battery", "bought", B.battery(), (0.15, 0.35, 0.80))
    add("rocker", "bought", B.rocker(), (0.85, 0.10, 0.10))
    add("bms", "bought", B.bms(), (0.12, 0.30, 0.60))
    for c in CORNERS:
        for k, dz in (("lo", -TT_HOLE_SPREAD), ("hi", TT_HOLE_SPREAD)):
            add(f"screw_motor_{c}{k}", "fastener", B.place(B.motor_screw_fr(dz), c), STEEL)
            add(f"nut_motor_{c}{k}", "fastener", B.place(B.motor_nut_fr(dz), c), STEEL)
    for e, tag in ((1, "front"), (-1, "rear")):
        for s in (1, -1):
            x, y = s * BOSS_XY[0], e * BOSS_XY[1]
            t = "R" if s > 0 else "L"
            add(f"insert_{tag}{t}", "fastener", B.m3_insert(x, y, BOSS_Z0, +1), GOLD)
            add(f"screw_bumper_{tag}{t}", "fastener", B.socket_screw_up(x, y, BOSS_Z0 - BUMP_FLANGE_T, BUMP_SCREW_L),
                STEEL)
    return P


def declared(a, b):
    """Reason when an overlap between a and b is intended, else None."""
    pair = {a, b}
    if any(n.startswith("insert_") for n in pair) and "chassis" in pair:
        return "heat-set insert melted into its pilot hole"
    if any(n.startswith("screw_") for n in pair) and any(n.startswith(("insert_", "nut_")) for n in pair):
        return "screw thread in insert/nut"
    for c in CORNERS:
        if pair == {f"shaft_{c}", f"wheel_{c}"}:
            return "wheel hub on the TT shaft"
    return None


if __name__ == "__main__":
    for p in parts():
        v = p["shape"].val()
        print(p["name"], p["kind"], v.isValid(), round(v.Volume(), 1))
