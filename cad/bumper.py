"""Bumper (front; the rear one is the same part turned 180 deg about z): a flange under the two deck bosses, a front
face in front of the wheels, two ribs under the flange and two gussets behind the face.

Prints front face down on the bed: the flange, ribs and gussets then grow straight up (no supports); the two
screw holes in the flange are horizontal 3.4 mm holes.
"""
from params import *
from geom import box, zcyl


def make():
    hw, fy0, fy1 = BUMP_FLANGE
    z1 = BOSS_Z0
    z0 = z1 - BUMP_FLANGE_T
    fw, gy0, gy1 = BUMP_FACE
    b = box(-hw, hw, fy0, gy0 + 0.5, z0, z1)
    face = box(-fw, fw, gy0, gy1, BUMP_FACE_Z[0], BUMP_FACE_Z[1])
    face = face.edges("|Y").fillet(3.0)
    b = b.union(face)
    for s in (1, -1):
        x = s * BUMP_RIB_X[0]
        b = b.union(box(x - 1.2, x + 1.2, fy0 + 2.0, gy0 + 0.5, BUMP_FACE_Z[0] + 4.0, z0 + 0.5))
        x = s * BUMP_RIB_X[1]
        b = b.union(box(x - 1.2, x + 1.2, gy0 - 6.0, gy0 + 0.5, BUMP_FACE_Z[0] + 4.0, BUMP_FACE_Z[1]))
    for s in (1, -1):
        b = b.cut(zcyl(s * BOSS_XY[0], BOSS_XY[1], z0 - 1, z1 + 1, M3_CLEAR))
    return b


def make_placed(end):
    b = make()
    return b if end > 0 else b.rotate((0, 0, 0), (0, 0, 1), 180)


if __name__ == "__main__":
    s = make().val()
    bb = s.BoundingBox()
    print("bumper valid", s.isValid(), "volume", round(s.Volume(), 1), "bbox",
          [round(v, 2) for v in (bb.xmin, bb.xmax, bb.ymin, bb.ymax, bb.zmin, bb.zmax)])
