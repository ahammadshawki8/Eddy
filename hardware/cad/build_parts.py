"""Eddy syringe-pump chassis: parametric parts for 3D printing.

Run headless:
  blender --background --factory-startup --python hardware/cad/build_parts.py

Outputs STL files to hardware/cad/stl/ and preview renders to hardware/cad/renders/.
fit_check.py imports this file and checks the same parts against models of the
bought hardware, so any change here must be followed by a fit-check run.

All dimensions are in millimetres. Coordinate frame for one pump channel:
  X = along the lead screw (motor face at x = 0, syringe nozzle at +X)
  Y = across the base board
  Z = up from the wooden base board (z = 0)
"""

import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
STL_DIR = os.path.join(HERE, "stl")
RENDER_DIR = os.path.join(HERE, "renders")

# ---------------------------------------------------------------- bought hardware (BDTronics listings, Dec 2026)
# NEMA17 17HS4401S: 42.3 mm square, 40 mm body, 22 mm x 2 mm boss, 31 mm M3 pattern,
# 5 mm shaft about 24 mm long (listing gives no shaft length; 20 to 24 is typical).
MOTOR_SQ = 42.3
MOTOR_LEN = 40.0
MOTOR_BOSS_D = 22.0
MOTOR_BOSS_T = 2.0
MOTOR_SHAFT_D = 5.0
MOTOR_SHAFT_L = 24.0
MOTOR_THREAD_DEPTH = 4.5      # usable thread depth in the motor's M3 holes
# Rigid coupler 5 to 8 mm: 14 mm OD x 25 mm.
COUPLER_D = 14.0
COUPLER_L = 25.0
# F688ZZ flanged bearing: 8 bore, 16 OD, 5 wide including an 18 x 1.1 flange.
BRG_D = 16.0
BRG_W = 5.0
BRG_FLANGE_D = 18.0
BRG_FLANGE_W = 1.1
# M8 hardware (DIN 934 nut 13 AF x 6.5; lock nut 8 thick; washer 16 OD x 1.6).
M8_NUT_AF = 13.0
M8_NUT_T = 6.5
M8_LOCK_T = 8.0
M8_WASHER_D = 16.0
M8_WASHER_T = 1.6
# M3 socket head cap screw x 10 (head 5.5 x 3).
M3_LEN = 10.0
M3_HEAD_D = 5.5
M3_HEAD_H = 3.0

# ---------------------------------------------------------------- printed-part parameters
H = 28.0            # lead-screw axis height above the base board
G = 34.0            # guide-rod Y offset from the lead screw
S = 17.0            # syringe axis Y position
L = 190.0           # X position of the end block's inner face
EB_T = 17.0         # end block thickness along X
V_APEX = 46.8       # bottom of the 90 degree barrel V; a 20 mL barrel then sits at about z = 62
V_HALF = 17.0       # half width of the V where it turns into straight walls (34 mm opening)

ROD_CLEAR = 8.8     # clearance hole for M8 threaded rod
GUIDE_SLIDE = 9.0   # sliding fit on the guide rod (threaded rod is rough)
NUT_AF = 13.4       # M8 nut across flats (13.0) + clearance
NUT_DEPTH = 7.0     # M8 nut thickness (6.5) + clearance
BRG_BORE = 16.3     # F688 outer ring (16.0). The hole prints horizontally and comes out
                    # 0.2 to 0.3 mm small, so this gives a firm push fit; glue if loose
BRG_CBORE = 18.4    # flange recess
NEMA_BOSS = 23.0    # NEMA17 pilot boss (22.0) + clearance
NEMA_PITCH = 31.0   # NEMA17 bolt pattern
PLATE_T = 8.0       # motor plate thickness
M3 = 3.4            # M3 clearance
M3_PILOT = 2.8      # M3 self-tapping pilot in PLA
M3_CBORE_D = 6.2    # counterbore for an M3 head (5.5)
WOOD_SCREW = 4.5

FLANGE_SLOT = 3.2   # syringe flange slot (flanges are about 1.5 to 2.5 mm thick)
REAR_U = 30.0       # opening in the rear wall for the plunger rod (flange cannot pass)
SLOT_HALF = 32.0    # flange slot half length across Y (fits a 62 mm 50 mL flange)
HOLDER_HALF = 34.0  # end-block upper part half width across Y
HOLDER_TOP = 78.0
OPEN_FLOOR = 44.0   # bottom of the rear U and of the flange slot

# Flange spacer: a plate dropped into the flange slot behind the flange. It takes up the
# slot's free space (so suction cannot pull the barrel back) and narrows the 30 mm rear
# opening to SPACER_U, so a short flange has wall to bear on. One per syringe size.
SPACER_U = 23.0     # opening for the plunger rod
SPACER_CLEAR = 0.4  # least free space left in the slot with the spacer in. Printed slots come out
                    # 0.1 to 0.2 mm narrow and flanges were measured to about 0.1 mm, so this
                    # stays loose rather than binding; tape on the spacer takes up what is left
LAYER = 0.2         # print layer height: thin parts are made a whole number of layers thick
SPACER_FLOOR = 49.0  # bottom of the spacer's U (bar below it joins the two sides)
SPACER_TAB = 6.0    # how far the spacer stands above the end block, to pull it out

# Carriage: push face at x = 24 (relative), plunger retainer bolts to it.
ARM_TOP = 86.0
ARM_HALF = 29.0
THUMB_GAP = 4.0     # retainer gap for the thumb-press when its thickness is not measured
THUMB_CLEAR = 0.4   # gap = thumb-press thickness + this, rounded up to whole layers
RET_DEPTH = 9.0     # retainer thickness along X
RET_SCREW_Y = 25.0  # retainer screws at S +/- this
RET_SCREW_Z = 64.0

# TT gear-motor output shaft (double-D), from the maker drawings: 5.4 to 5.5 mm round
# (Adafruit 3777: 5.5, dual-shaft drawing: 5.40), 3.7 mm across the flats, with a 1.9 mm
# centre hole for the wheel screw. The cam's hole gets clearance because small vertical
# holes print 0.1 to 0.2 mm small: 5.6 / 3.85 prints to about 5.45 / 3.7, a snug push fit.
# A screw through the cam's end cap into the shaft's centre hole holds the cam on.
TT_SHAFT_D = 5.6
TT_SHAFT_FLAT = 3.85
TT_BORE_DEPTH = 6.0  # blind shaft hole; the shaft sticks out about 8 to 9 mm, so it bottoms here
TT_SCREW_HOLE = 2.4  # clearance for the M2 or 2.2 mm wheel screw

PLA_DENSITY = 1.24  # g/cm^3
FILL_FACTOR = 0.55  # walls + about 20% infill, rough estimate of solid fraction

# Syringe sizes. 10 and 20 mL are the syringes bought for the rig, measured 11 Dec 2026
# (see README, "Measured syringes"). 50 mL is not measured: it keeps worst-case values across
# published brands (largest barrel and rod, smallest thumb-press), so its retainer is optional.
# od: barrel OD, rod: plunger rod span, thumb: thumb-press diameter, flange: (long, short, thick),
# slot: retainer slot width (must be wider than rod and narrower than thumb),
# stroke: mm of plunger travel for the nominal volume, length: barrel length past the flange.
SYRINGES = {
    # 10 mL and 20 mL checked 11 Dec 2026 against real-size outlines on a calibrated screen.
    # Slots centred between rod and thumb: 10 mL about 0.9 mm a side, 20 mL about 1 mm a side.
    # Stroke = printed scale, 0 to nominal: 58 mm (10 mL), 62 mm (20 mL).
    # thumb_t: thumb-press disc thickness at its thickest point (incl. rim), measured 11 Dec 2026 with a
    # paper stack (about 0.1 mm); None until measured (the retainer then uses THUMB_GAP).
    "10ml": dict(od=17.3, rod=15.0, thumb=18.5, thumb_t=1.1, flange=(32.0, 21.5, 1.2), slot=16.8, stroke=58.0, length=62.0),
    "20ml": dict(od=22.7, rod=19.5, thumb=23.5, thumb_t=1.0, flange=(37.0, 28.0, 1.5), slot=21.5, stroke=62.0, length=78.0),
    "50ml": dict(od=29.5, rod=26.0, thumb=33.0, thumb_t=None, flange=(62.0, 32.0, 2.5), slot=29.0, stroke=90.0, length=98.0),
}


def syringe_axis_z(od):
    """Height of the barrel axis when the barrel rests in the 90 degree V."""
    return V_APEX + (od / 2) * math.sqrt(2)


def spacer_thickness(size):
    """Spacer plate thickness for a syringe size, or None if that size has no spacer
    (its rod does not pass the spacer's opening with 1.5 mm a side)."""
    sy = SYRINGES[size]
    if sy["rod"] + 3.0 > SPACER_U:
        return None
    t = FLANGE_SLOT - sy["flange"][2] - SPACER_CLEAR
    return round(math.floor(t / LAYER + 1e-6) * LAYER, 2)  # whole layers, rounded down (looser)


def thumb_model_t(size):
    """Thumb-press thickness for the fit-check model: measured, or 2.5 mm if not."""
    tt = SYRINGES[size]["thumb_t"]
    return 2.5 if tt is None else tt


def thumb_gap(size):
    """Retainer gap the thumb-press sits in (along X): thumb thickness plus THUMB_CLEAR,
    rounded up to whole layers, or THUMB_GAP if the thickness is not measured."""
    tt = SYRINGES[size]["thumb_t"]
    if tt is None:
        return THUMB_GAP
    return round(math.ceil((tt + THUMB_CLEAR) / LAYER - 1e-6) * LAYER, 2)


# ---------------------------------------------------------------- helpers
def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def box(name, x0, x1, y0, y1, z0, z1):
    bpy.ops.mesh.primitive_cube_add(size=1.0)
    ob = bpy.context.active_object
    ob.name = name
    ob.scale = (x1 - x0, y1 - y0, z1 - z0)
    ob.location = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return ob


def cyl(name, d, length, center, axis="X", vertices=64):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=d / 2, depth=length)
    ob = bpy.context.active_object
    ob.name = name
    if axis == "X":
        ob.rotation_euler = (0, math.pi / 2, 0)
    elif axis == "Y":
        ob.rotation_euler = (math.pi / 2, 0, 0)
    ob.location = center
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    return ob


def cyl_x(name, d, x0, x1, y, z, vertices=64):
    return cyl(name, d, x1 - x0, ((x0 + x1) / 2, y, z), axis="X", vertices=vertices)


def hex_prism(name, af, length, center, axis="X"):
    r = af / math.sqrt(3)  # circumradius from across-flats
    return cyl(name, 2 * r, length, center, axis=axis, vertices=6)


def diamond_x(name, x0, x1, yc, zc, half_diag):
    """Square prism along X turned 45 degrees: a V below its centre line."""
    side = half_diag * math.sqrt(2)
    ob = box(name, x0, x1, -side / 2, side / 2, -side / 2, side / 2)
    ob.rotation_euler = (math.pi / 4, 0, 0)
    ob.location = ((x0 + x1) / 2, yc, zc)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return ob


def _boolean(target, tool, op):
    mod = target.modifiers.new(name="b", type="BOOLEAN")
    mod.operation = op
    mod.solver = "EXACT"
    mod.object = tool
    bpy.ops.object.select_all(action="DESELECT")
    target.select_set(True)
    bpy.context.view_layer.objects.active = target
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(tool, do_unlink=True)


def cut(target, *tools):
    for t in tools:
        _boolean(target, t, "DIFFERENCE")
    return target


def join(target, *tools):
    for t in tools:
        _boolean(target, t, "UNION")
    return target


def volume_cm3(ob):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    v = abs(bm.calc_volume(signed=True)) / 1000.0
    bm.free()
    return v


def export_stl(ob, filename):
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = os.path.join(STL_DIR, filename)
    bpy.ops.wm.stl_export(filepath=path, export_selected_objects=True, apply_modifiers=True)
    return path


# ---------------------------------------------------------------- printed parts
def motor_mount():
    """NEMA17 mount plate with a foot that screws to the wooden base. The motor
    sits on the -X face; M3 x 10 screws go in from the +X face through
    counterbores so that 4 mm of thread engages the motor."""
    plate = box("motor_mount", 0, PLATE_T, -26, 46, 0, H + 26)
    foot = box("foot", PLATE_T, 38, -26, 46, 0, 5)
    rib1 = box("rib1", PLATE_T, 24, -26, -21, 0, 20)
    rib2 = box("rib2", PLATE_T, 24, 41, 46, 0, 20)
    join(plate, foot, rib1, rib2)
    engaged = M3_LEN - (PLATE_T - cbore_depth())
    assert 3.0 <= engaged <= MOTOR_THREAD_DEPTH, engaged
    tools = [cyl("boss", NEMA_BOSS, 30, (4, 0, H))]
    for dy in (-NEMA_PITCH / 2, NEMA_PITCH / 2):
        for dz in (-NEMA_PITCH / 2, NEMA_PITCH / 2):
            tools.append(cyl("m3", M3, 30, (4, dy, H + dz)))
            tools.append(cyl_x("cb", M3_CBORE_D, PLATE_T - cbore_depth(), PLATE_T + 1, dy, H + dz))
    tools.append(cyl("guide", ROD_CLEAR, 30, (4, G, H)))
    tools.append(cyl("ws1", WOOD_SCREW, 20, (30, -14, 2.5), axis="Z"))
    tools.append(cyl("ws2", WOOD_SCREW, 20, (30, 34, 2.5), axis="Z"))
    cut(plate, *tools)
    return plate


def cbore_depth():
    """Counterbore depth so an M3 x 10 engages 4 mm of motor thread."""
    return PLATE_T - (M3_LEN - 4.0)


def end_block():
    """Far end of the channel. Lower part: F688 flanged bearing (pocket on the
    outer face, so the screw's pull is taken by the pocket shoulder) and the
    guide rod. Upper part: rear wall, a slot the syringe flange drops into, and
    a front wall with a 90 degree V the barrel rests in. Any barrel from 10 to
    50 mL self-centres in the V; the flange in the slot stops the barrel both
    ways, so no clamp screws are needed."""
    x0, x1 = L, L + EB_T
    lower = box("end_block", x0, x1, -14, 46, 0, H + 14)
    upper = box("upper", x0, x1, S - HOLDER_HALF, S + HOLDER_HALF, H, HOLDER_TOP)
    foot = box("foot", x0 - 30, x0, -14, 46, 0, 5)
    join(lower, upper, foot)
    rear1 = x0 + 4.0
    slot1 = rear1 + FLANGE_SLOT
    tools = [
        cyl_x("brg", BRG_BORE, x1 - BRG_W, x1 + 1, 0, H),
        cyl_x("brg_flange", BRG_CBORE, x1 - BRG_FLANGE_W - 0.1, x1 + 1, 0, H),
        cyl_x("rod", 10.0, x0 - 1, x1 + 1, 0, H),
        cyl_x("guide", ROD_CLEAR, x0 - 1, x1 + 1, G, H),
        box("rear_u", x0 - 1, rear1 + 0.01, S - REAR_U / 2, S + REAR_U / 2, OPEN_FLOOR, HOLDER_TOP + 10),
        box("slot", rear1, slot1, S - SLOT_HALF, S + SLOT_HALF, OPEN_FLOOR, HOLDER_TOP + 10),
        diamond_x("v", slot1 - 0.01, x1 + 1, S, V_APEX + V_HALF, V_HALF),
        box("v_walls", slot1 - 0.01, x1 + 1, S - V_HALF, S + V_HALF, V_APEX + V_HALF, HOLDER_TOP + 10),
        cyl("ws1", WOOD_SCREW, 20, (x0 - 15, -6, 2.5), axis="Z"),
        cyl("ws2", WOOD_SCREW, 20, (x0 - 15, 38, 2.5), axis="Z"),
    ]
    cut(lower, *tools)
    lower.name = "end_block"
    return lower


def carriage():
    """Rides the lead screw (two nut traps, one per direction) and the guide
    rod. The arm's +X face (x = 24) pushes the plunger thumb-press; a
    plunger_retainer bolts to that face with two M3 x 10 screws."""
    body = box("carriage", 0, 24, -12, 44, H - 14, H + 14)
    arm = box("arm", 14, 24, S - ARM_HALF, S + ARM_HALF, H + 14, ARM_TOP)
    join(body, arm)
    cut(
        body,
        cyl("rod", ROD_CLEAR, 60, (12, 0, H)),
        hex_prism("nut_a", NUT_AF, NUT_DEPTH * 2, (0, 0, H)),        # pocket from -X face
        hex_prism("nut_b", NUT_AF, NUT_DEPTH * 2, (24, 0, H)),       # pocket from +X face
        cyl("guide", GUIDE_SLIDE, 60, (12, G, H)),
        cyl_x("pilot_a", M3_PILOT, 14.5, 25, S - RET_SCREW_Y, RET_SCREW_Z),
        cyl_x("pilot_b", M3_PILOT, 14.5, 25, S + RET_SCREW_Y, RET_SCREW_Z),
    )
    body.name = "carriage"
    return body


def plunger_retainer(size):
    """Bolts to the carriage push face. The thumb-press sits in a 4 mm gap; the
    front lip has a slot just wider than the plunger rod and narrower than the
    thumb-press, so the plunger cannot run ahead of the carriage (anti-siphon).
    One small part per syringe size, so the big parts never depend on syringe
    dimensions."""
    sy = SYRINGES[size]
    assert sy["rod"] < sy["slot"] < sy["thumb"], size
    x0, x1 = 24.0, 24.0 + RET_DEPTH
    gap = thumb_gap(size)
    assert RET_DEPTH - gap >= 3.0, (size, gap)   # lip at least 3 mm thick
    ob = box("retainer_" + size, x0, x1, S - ARM_HALF, S + ARM_HALF, H + 14, ARM_TOP)
    cut(
        ob,
        box("gap", x0 - 1, x0 + gap, S - 21, S + 21, H + 17, ARM_TOP + 10),
        box("slot", x0 + gap - 1, x1 + 1, S - sy["slot"] / 2, S + sy["slot"] / 2, H + 20, ARM_TOP + 10),
        cyl_x("ha", M3, x0 - 1, x1 + 1, S - RET_SCREW_Y, RET_SCREW_Z),
        cyl_x("hb", M3, x0 - 1, x1 + 1, S + RET_SCREW_Y, RET_SCREW_Z),
        cyl_x("ca", M3_CBORE_D, x0 + 5, x1 + 1, S - RET_SCREW_Y, RET_SCREW_Z),
        cyl_x("cb", M3_CBORE_D, x0 + 5, x1 + 1, S + RET_SCREW_Y, RET_SCREW_Z),
    )
    ob.name = "retainer_" + size
    return ob


def flange_spacer(size):
    """Plate that drops into the end block's flange slot against the rear wall,
    before the syringe goes in. Built in place (end-block coordinates)."""
    t = spacer_thickness(size)
    assert t is not None and t >= 0.8, (size, t)   # at least 4 layers
    sy = SYRINGES[size]
    assert syringe_axis_z(sy["od"]) - sy["rod"] / 2 > SPACER_FLOOR + 1.0, size
    x0 = L + 4.0 + 0.02
    half = SLOT_HALF - 0.5  # 1 mm total along the slot: printed slots come out short
    ob = box("spacer_" + size, x0, x0 + t, S - half, S + half, OPEN_FLOOR + 0.02, HOLDER_TOP + SPACER_TAB)
    cut(ob, box("u", x0 - 1, x0 + t + 1, S - SPACER_U / 2, S + SPACER_U / 2, SPACER_FLOOR, HOLDER_TOP + SPACER_TAB + 1))
    ob.name = "spacer_" + size
    return ob


def clamp_cam():
    """Eccentric cam for a TT gear motor; squeezes the IV tube against a wall to
    make an occlusion on command. Disc z = -3 to 3 (motor side down), hub z = 3 to 7.
    The double-D shaft hole is blind (TT_BORE_DEPTH from the motor side); the end cap
    above it has a hole for a screw into the shaft's centre hole."""
    cam = cyl("clamp_cam", 24, 6, (5, 0, 0), axis="Z")
    hub = cyl("hub", 10, 4, (0, 0, 5), axis="Z")
    join(cam, hub)
    z_bot = -3.0
    shaft = cyl("shaft", TT_SHAFT_D, TT_BORE_DEPTH + 1, (0, 0, z_bot - 1 + (TT_BORE_DEPTH + 1) / 2), axis="Z")
    flat = TT_SHAFT_FLAT / 2
    keep = box("keep", -flat, flat, -10, 10, -20, 20)
    mod = shaft.modifiers.new(name="i", type="BOOLEAN")
    mod.operation = "INTERSECT"
    mod.solver = "EXACT"
    mod.object = keep
    bpy.ops.object.select_all(action="DESELECT")
    shaft.select_set(True)
    bpy.context.view_layer.objects.active = shaft
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(keep, do_unlink=True)
    cut(cam, shaft, cyl("screw", TT_SCREW_HOLE, 30, (0, 0, 0), axis="Z"))
    cam.name = "clamp_cam"
    return cam


# ---------------------------------------------------------------- bought-hardware models
# Positions follow the assembly in README.md. Carriage-relative parts are built
# with the carriage at x = 0; fit_check moves them with the carriage.
COUPLER_X0 = PLATE_T + 3.5                 # coupler starts 3.5 mm off the plate
COUPLER_X1 = COUPLER_X0 + COUPLER_L
# Design cut lengths: the lead screw fills the coupler's 8 mm half (12.5 mm) and ends 3 mm
# past the lock nut; the guide rod ends 2 mm past the outer nut at each end.
LEAD_DESIGN_X0 = COUPLER_X1 - COUPLER_L / 2
LEAD_DESIGN_X1 = L + EB_T + M8_WASHER_T + M8_NUT_T + M8_LOCK_T + 3
GUIDE_DESIGN_X0 = -(M8_WASHER_T + M8_NUT_T + 2)
GUIDE_DESIGN_X1 = L + EB_T + M8_WASHER_T + M8_NUT_T + 2
LOCK_NUT_X1 = L + EB_T + M8_WASHER_T + M8_NUT_T + M8_LOCK_T   # outer face of the lock nut
# As cut on 12 Dec 2026: lead screws 197 mm (design 202), guide rods 233 mm (design 227).
# Lead screw: 10 mm into the coupler (design 12.5), so its outer end is about flush with
# the lock nut. Guide rod: centred, so the extra length shows equally at both ends.
LEAD_CUT = 197.0
LEAD_IN_COUPLER = 10.0
GUIDE_CUT = 233.0
LEAD_X0 = COUPLER_X1 - LEAD_IN_COUPLER
LEAD_X1 = LEAD_X0 + LEAD_CUT
_guide_extra = GUIDE_CUT - (GUIDE_DESIGN_X1 - GUIDE_DESIGN_X0)
GUIDE_X0 = GUIDE_DESIGN_X0 - _guide_extra / 2
GUIDE_X1 = GUIDE_DESIGN_X1 + _guide_extra / 2
XC_MIN = COUPLER_X1 + 2.0                  # carriage start: 2 mm off the coupler
XC_MAX = L - (24.0 + RET_DEPTH) - 1.0      # retainer stops 1 mm short of the end block
FLANGE_X0 = L + 4.0 + 0.6                  # flange face against the front of the slot after load


def tube_x(name, od, idia, x0, x1, y, z, vertices=64):
    outer = cyl_x(name, od, x0, x1, y, z, vertices)
    cut(outer, cyl_x(name + "_bore", idia, x0 - 1, x1 + 1, y, z, vertices))
    return outer


def nut_x(name, x0, thickness, y, z):
    ob = hex_prism(name, M8_NUT_AF, thickness, ((2 * x0 + thickness) / 2, y, z))
    cut(ob, cyl_x(name + "_bore", 8.0, x0 - 1, x0 + thickness + 1, y, z))
    return ob


def screw_x(name, head_x0, direction, y, z):
    """M3 x 10 socket head; head starts at head_x0, shank runs in `direction` (+1/-1)."""
    head = cyl_x(name, M3_HEAD_D, *sorted((head_x0, head_x0 - direction * M3_HEAD_H)), y, z, 32)
    shank = cyl_x(name + "_s", 3.0, *sorted((head_x0, head_x0 + direction * M3_LEN)), y, z, 32)
    join(head, shank)
    head.name = name
    return head


def static_hardware():
    hw = {}
    hw["wood"] = box("wood", -60, L + 120, -40, 60, -12, 0)
    m = box("motor", -MOTOR_LEN, 0, -MOTOR_SQ / 2, MOTOR_SQ / 2, H - MOTOR_SQ / 2, H + MOTOR_SQ / 2)
    join(m, cyl_x("boss", MOTOR_BOSS_D, -0.5, MOTOR_BOSS_T, 0, H),
         cyl_x("shaft", MOTOR_SHAFT_D, MOTOR_BOSS_T - 0.5, MOTOR_SHAFT_L, 0, H, 32))
    m.name = "motor"
    hw["motor"] = m
    hw["coupler"] = tube_x("coupler", COUPLER_D, 8.0, COUPLER_X0, COUPLER_X1, 0, H)
    hw["lead_screw"] = cyl_x("lead_screw", 8.0, LEAD_X0, LEAD_X1, 0, H, 32)
    hw["guide_rod"] = cyl_x("guide_rod", 8.0, GUIDE_X0, GUIDE_X1, G, H, 32)
    # Guide rod: washer + nut on both faces of the motor plate and of the end block.
    c = 0.02  # contact gap so flush faces are not read as overlap
    gx = [(-M8_WASHER_T - c, -1), (PLATE_T + c, +1), (L - M8_WASHER_T - c, -1), (L + EB_T + c, +1)]
    for i, (wx, d) in enumerate(gx):
        hw[f"g_washer{i}"] = tube_x(f"g_washer{i}", M8_WASHER_D, 8.4, wx, wx + M8_WASHER_T, G, H, 32)
        nx = wx + M8_WASHER_T if d > 0 else wx - M8_NUT_T
        hw[f"g_nut{i}"] = nut_x(f"g_nut{i}", nx, M8_NUT_T, G, H)
    # Bearing in the outer pocket; washer, nut and lock nut outside it.
    brg = tube_x("bearing", BRG_D, 8.0, L + EB_T - BRG_W, L + EB_T - BRG_FLANGE_W, 0, H)
    join(brg, tube_x("bearing_fl", BRG_FLANGE_D, 8.0, L + EB_T - BRG_FLANGE_W - 0.001, L + EB_T, 0, H))
    brg.name = "bearing"
    hw["bearing"] = brg
    ox = L + EB_T
    ox += c
    hw["e_washer"] = tube_x("e_washer", M8_WASHER_D, 8.4, ox, ox + M8_WASHER_T, 0, H, 32)
    hw["e_nut"] = nut_x("e_nut", ox + M8_WASHER_T, M8_NUT_T, 0, H)
    hw["e_lock"] = nut_x("e_lock", ox + M8_WASHER_T + M8_NUT_T, M8_LOCK_T, 0, H)
    # Motor screws: heads in the counterbores on the +X face, shanks into the motor.
    k = 0
    for dy in (-NEMA_PITCH / 2, NEMA_PITCH / 2):
        for dz in (-NEMA_PITCH / 2, NEMA_PITCH / 2):
            hw[f"m_screw{k}"] = screw_x(f"m_screw{k}", PLATE_T - cbore_depth(), -1, dy, H + dz)
            k += 1
    # Wood screws (8 mm pan heads on the feet).
    for i, (x, y) in enumerate([(30, -14), (30, 34), (L - 15, -6), (L - 15, 38)]):
        head = cyl(f"w_screw{i}", 8.0, 3.0, (x, y, 6.5), axis="Z", vertices=32)
        join(head, cyl("sh", 4.0, 25, (x, y, -7.5), axis="Z", vertices=32))
        head.name = f"w_screw{i}"
        hw[f"w_screw{i}"] = head
    return hw


def flange_x0(size):
    """X of the flange's rear face. With a spacer the flange sits against the front
    of the slot, which is where the pump's push holds it."""
    if spacer_thickness(size) is None:
        return FLANGE_X0
    return L + 4.0 + FLANGE_SLOT - SYRINGES[size]["flange"][2] - 0.02


def syringe_static(size):
    sy = SYRINGES[size]
    zc = syringe_axis_z(sy["od"]) + 0.05
    fl, fw, ft = sy["flange"]
    fx = flange_x0(size)
    barrel = cyl_x("barrel", sy["od"], fx + ft, fx + ft + sy["length"], S, zc)
    flange = box("flange", fx, fx + ft, S - fl / 2, S + fl / 2, zc - fw / 2, zc + fw / 2)
    return {"barrel": barrel, "flange": flange}


def carriage_hardware():
    hw = {}
    hw["c_nut_a"] = nut_x("c_nut_a", 0.3, M8_NUT_T, 0, H)
    hw["c_nut_b"] = nut_x("c_nut_b", 24.0 - 0.3 - M8_NUT_T, M8_NUT_T, 0, H)
    for side, sgn in (("a", -1), ("b", +1)):
        hw[f"r_screw_{side}"] = screw_x(f"r_screw_{side}", 24.0 + 5.0, -1, S + sgn * RET_SCREW_Y, RET_SCREW_Z)
    return hw


def plunger_parts(size, xc):
    """Thumb-press against the push face, rod running to the flange."""
    sy = SYRINGES[size]
    zc = syringe_axis_z(sy["od"]) + 0.05
    t0 = xc + 24.0 + 0.2
    t1 = t0 + thumb_model_t(size)
    thumb = cyl_x("thumb", sy["thumb"], t0, t1, S, zc)
    rod = cyl_x("plunger_rod", sy["rod"], t1, FLANGE_X0 - 0.01, S, zc)
    return {"thumb": thumb, "plunger_rod": rod}


# ---------------------------------------------------------------- preview scene
def build_preview(parts, size="20ml"):
    """Assembled view with the 20 mL syringe half full. STL files are exported
    before this runs, so moving parts here does not affect them."""
    printed = (0.07, 0.71, 0.90, 1.0)   # Eddy cyan
    steel = (0.70, 0.71, 0.74, 1.0)
    sy = SYRINGES[size]
    xc = FLANGE_X0 - 24.2 - thumb_model_t(size) - (sy["stroke"] / 2 + 10)
    for ob in parts:
        ob.color = printed
        if ob.name.startswith("carriage") or ob.name.startswith("retainer"):
            ob.location.x += xc
    for name, ob in static_hardware().items():
        ob.color = (0.62, 0.47, 0.32, 1) if name == "wood" else (0.15, 0.15, 0.17, 1) if name == "motor" else steel
    for ob in carriage_hardware().values():
        ob.location.x += xc
        ob.color = steel
    for ob in list(syringe_static(size).values()) + list(plunger_parts(size, xc).values()):
        ob.color = (0.90, 0.94, 0.97, 1)


def render(path, cam_loc, target, lens=40):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "OBJECT"
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 1000
    scene.render.film_transparent = False
    world = bpy.data.worlds.new("w")
    world.color = (0.96, 0.98, 1.0)
    scene.world = world
    cam_data = bpy.data.cameras.new("cam")
    cam = bpy.data.objects.new("cam", cam_data)
    scene.collection.objects.link(cam)
    cam.location = cam_loc
    direction = Vector(target) - Vector(cam_loc)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    cam_data.lens = lens
    scene.camera = cam
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def printed_parts():
    """(object, stl filename, quantity) for every printed part."""
    parts = [
        (motor_mount(), "motor_mount.stl", 2),
        (end_block(), "end_block.stl", 2),
        (carriage(), "carriage.stl", 2),
    ]
    for size in SYRINGES:
        parts.append((plunger_retainer(size), f"retainer_{size}.stl", 2))
    for size in SYRINGES:
        if spacer_thickness(size) is not None:
            parts.append((flange_spacer(size), f"spacer_{size}.stl", 2))
    return parts


# ---------------------------------------------------------------- main
def main():
    os.makedirs(STL_DIR, exist_ok=True)
    os.makedirs(RENDER_DIR, exist_ok=True)
    for f in os.listdir(STL_DIR):
        if f.endswith(".stl"):
            os.remove(os.path.join(STL_DIR, f))
    clear_scene()

    parts = printed_parts()
    cam_part = clamp_cam()
    cam_part.location = (L + 80, 120, 0)
    bpy.ops.object.select_all(action="DESELECT")
    cam_part.select_set(True)
    bpy.context.view_layer.objects.active = cam_part
    bpy.ops.object.transform_apply(location=True)
    parts.append((cam_part, "clamp_cam.stl", 2))

    total_g = 0.0
    lines = []
    for ob, fname, qty in parts:
        export_stl(ob, fname)
        vol = volume_cm3(ob)
        grams = vol * PLA_DENSITY * FILL_FACTOR
        total_g += grams * qty
        lines.append(f"{fname:26s} qty {qty}  solid {vol:6.1f} cm3  est {grams:5.1f} g each")
    lines.append(f"TOTAL estimated print mass: {total_g:.0f} g  (cost at 6 BDT/g: {total_g * 6:.0f} BDT)")
    with open(os.path.join(STL_DIR, "print_estimate.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))

    bpy.data.objects.remove(cam_part, do_unlink=True)
    keep = [p[0] for p in parts if p[1] in ("motor_mount.stl", "end_block.stl", "carriage.stl",
                                            "retainer_20ml.stl", "spacer_20ml.stl")]
    for ob, fname, _ in parts:
        if fname != "clamp_cam.stl" and ob not in keep:
            bpy.data.objects.remove(ob, do_unlink=True)
    build_preview(keep)
    render(os.path.join(RENDER_DIR, "assembly_iso.png"), (-120, -260, 220), (L / 2, 10, 40))
    render(os.path.join(RENDER_DIR, "assembly_side.png"), (L / 2 + 20, -460, 60), (L / 2 + 20, 10, 45))
    render(os.path.join(RENDER_DIR, "carriage_detail.png"), (40, -110, 170), (110, 17, 50))
    render(os.path.join(RENDER_DIR, "end_block_detail.png"), (L + 110, -90, 150), (L + 8, 17, 45))


if __name__ == "__main__":
    try:
        main()
    except Exception:  # make failures visible in headless runs
        import traceback
        traceback.print_exc()
        sys.exit(1)
