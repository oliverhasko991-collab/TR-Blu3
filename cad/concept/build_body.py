"""TR-BLU3 body, first concept model built from the hand sketch.

All sizes in mm. Change the parameters below and re-run:  python3 build_body.py
Exports one STL per printable part plus an assembled preview STL.
Axes: X = left/right, Y = depth (front is -Y), Z = up. Ground is Z = 0.
"""
import os
import cadquery as cq

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "stl")
os.makedirs(OUT, exist_ok=True)

# ---------------- parameters (assumed from the sketch, edit freely) ----------
WALL = 3.0

POD_LEN, POD_W, POD_H = 175.0, 45.0, 60.0      # track pods (sketch: 17.5 long)
POD_CHAMFER = 18.0
POD_INNER_X = 60.0                              # gap between pods = 120 mm

CHASSIS_W, CHASSIS_D, CHASSIS_H = 120.0, 150.0, 50.0   # belly tray between pods
CHASSIS_Z0 = 10.0                               # ground clearance of the belly

TORSO_W, TORSO_D, TORSO_H = 150.0, 150.0, 90.0  # sketch: 15 wide
TORSO_Z0 = POD_H                                # torso rests on the pods
TORSO_CHAMFER = 12.0
GRILLE_SLOTS, GRILLE_PITCH, GRILLE_W, GRILLE_H = 6, 12.0, 5.0, 36.0

NECK_D, NECK_BORE, NECK_H = 30.0, 20.0, 35.0

HEAD_Z0 = TORSO_Z0 + TORSO_H + NECK_H
HEAD_BOTTOM = (130.0, 95.0)                     # wider at the bottom, as drawn
HEAD_TOP = (104.0, 72.0)
HEAD_H = 60.0
EYE_D, EYE_X, EYE_Z = 22.0, 35.0, 25.0          # eye hole diameter, offset, height in head

ANT_D, ANT_H, ANT_X, ANT_Y = 6.0, 60.0, 44.0, 22.0


def box(w, d, h, z0=0.0, cx=0.0, cy=0.0):
    return cq.Workplane("XY").box(w, d, h, centered=(True, True, False)).translate((cx, cy, z0))


# ---------------- track pods -------------------------------------------------
def pod_left():
    L, H, c = POD_LEN / 2, POD_H, POD_CHAMFER
    pts = [(-L, c), (-L + c, 0), (L - c, 0), (L, c),
           (L, H - c), (L - c, H), (-L + c, H), (-L, H - c)]
    p = cq.Workplane("YZ").polyline(pts).close().extrude(POD_W)
    p = p.translate((-(POD_INNER_X + POD_W), 0, 0))     # occupies x -105 .. -60
    return p.faces(">X").shell(-WALL)                    # inner face open for motor


def pod_right():
    return pod_left().mirror("YZ")


# ---------------- belly tray -------------------------------------------------
def chassis():
    c = box(CHASSIS_W, CHASSIS_D, CHASSIS_H, CHASSIS_Z0)
    c = c.edges("<Z").chamfer(10)
    return c.faces(">Z").shell(-WALL)                    # open top, torso sits on it


# ---------------- torso ------------------------------------------------------
def torso():
    t = box(TORSO_W, TORSO_D, TORSO_H, TORSO_Z0)
    t = t.edges(">Z").chamfer(TORSO_CHAMFER)
    t = t.faces("<Z").shell(-WALL)                       # open bottom
    # cable hole for the neck
    t = t.cut(cq.Workplane("XY").circle(NECK_BORE / 2 + 2)
              .extrude(20).translate((0, 0, TORSO_Z0 + TORSO_H - 10)))
    # front grille (vent for the Pi), through the -Y wall
    y_front = -TORSO_D / 2
    z_mid = TORSO_Z0 + 38
    x0 = -GRILLE_PITCH * (GRILLE_SLOTS - 1) / 2
    for i in range(GRILLE_SLOTS):
        slot = box(GRILLE_W, 3 * WALL, GRILLE_H, z_mid - GRILLE_H / 2,
                   cx=x0 + i * GRILLE_PITCH, cy=y_front + WALL / 2)
        t = t.cut(slot)
    return t


# ---------------- neck -------------------------------------------------------
def neck():
    z0 = TORSO_Z0 + TORSO_H
    n = cq.Workplane("XY").circle(NECK_D / 2).extrude(NECK_H).translate((0, 0, z0))
    return n.cut(cq.Workplane("XY").circle(NECK_BORE / 2).extrude(NECK_H).translate((0, 0, z0)))


# ---------------- head -------------------------------------------------------
def head():
    h = (cq.Workplane("XY").workplane(offset=HEAD_Z0).rect(*HEAD_BOTTOM)
         .workplane(offset=HEAD_H).rect(*HEAD_TOP).loft(ruled=True, combine=True))
    h = h.faces("<Z").shell(-WALL)
    # raised handle on top, as drawn (added after shelling so the shell stays clean)
    handle = box(56, 14, 8, HEAD_Z0 + HEAD_H - 1, cy=-8).edges("|Z").fillet(3)
    h = h.union(handle)
    # the two eyes (round holes through the front wall)
    for sx in (-1, 1):
        eye = (cq.Workplane("XZ").circle(EYE_D / 2).extrude(30)       # XZ extrudes toward -Y
               .translate((sx * EYE_X, -HEAD_BOTTOM[1] / 2 + 15, HEAD_Z0 + EYE_Z)))
        h = h.cut(eye)
    # neck socket hole in the head floor is left open (head shell is open at the bottom)
    return h


# ---------------- antenna ----------------------------------------------------
def antenna():
    z0 = HEAD_Z0 + HEAD_H
    return (cq.Workplane("XY").circle(ANT_D / 2).extrude(ANT_H)
            .translate((ANT_X, ANT_Y, z0)))


PARTS = {
    "pod_left": pod_left(),
    "pod_right": pod_right(),
    "chassis_tray": chassis(),
    "torso": torso(),
    "neck": neck(),
    "head": head(),
    "antenna": antenna(),
}

if __name__ == "__main__":
    for name, wp in PARTS.items():
        cq.exporters.export(wp, os.path.join(OUT, f"{name}.stl"), tolerance=0.1)
        bb = wp.val().BoundingBox()
        print(f"{name:13s} {bb.xlen:6.1f} x {bb.ylen:6.1f} x {bb.zlen:6.1f} mm  valid={wp.val().isValid()}")
    asm = cq.Workplane("XY")
    comp = cq.Compound.makeCompound([p.val() for p in PARTS.values()])
    cq.exporters.export(cq.Workplane("XY").add(comp), os.path.join(OUT, "assembled_preview.stl"), tolerance=0.1)
    bb = comp.BoundingBox()
    print(f"assembled     {bb.xlen:6.1f} x {bb.ylen:6.1f} x {bb.zlen:6.1f} mm")
