"""Eddy syringe-pump chassis: parametric parts for 3D printing.

Run headless:
  blender --background --python hardware/cad/build_parts.py

Outputs STL files to hardware/cad/stl/ and preview renders to hardware/cad/renders/.
All dimensions are in millimetres. Coordinate frame for one pump channel:
  X = along the lead screw (motor at x = 0, syringe nozzle at +X)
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

# ---------------------------------------------------------------- parameters
H = 28.0            # lead-screw axis height above the base board
G = 34.0            # guide-rod Y offset from the lead screw
S = 17.0            # syringe axis Y position
ZS = 62.0           # syringe axis height (50 mL barrel resting in the U)
L = 190.0           # X position of the end block's inner face

ROD_CLEAR = 8.8     # clearance hole for M8 threaded rod
GUIDE_SLIDE = 9.0   # sliding fit on the guide rod (threaded rod is rough)
NUT_AF = 13.4       # M8 nut across flats (13.0) + clearance
NUT_DEPTH = 7.0     # M8 nut thickness (6.5) + clearance
BEARING_D = 22.2    # 608 bearing outer diameter (22.0) + clearance
BEARING_T = 7.2     # 608 bearing width (7.0) + clearance
NEMA_BOSS = 23.0    # NEMA17 pilot boss (22.0) + clearance
NEMA_PITCH = 31.0   # NEMA17 bolt pattern
M3 = 3.4
M4 = 4.4
WOOD_SCREW = 4.5

U_LARGE = 31.0      # barrel opening that passes a 50 mL barrel (about 29 to 30 mm OD)
U_SMALL = 24.0      # barrel opening for 10 and 20 mL syringes (about 16 to 22 mm OD)

TT_SHAFT_D = 5.5    # TT gear-motor output shaft (double-D), VERIFY before printing
TT_SHAFT_FLAT = 3.8  # distance across the two flats, VERIFY before printing

PLA_DENSITY = 1.24  # g/cm^3
FILL_FACTOR = 0.55  # walls + about 20% infill, rough estimate of solid fraction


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


def hex_prism(name, af, length, center, axis="X"):
    r = af / math.sqrt(3)  # circumradius from across-flats
    ob = cyl(name, 2 * r, length, center, axis=axis, vertices=6)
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


# ---------------------------------------------------------------- parts
def motor_mount():
    """NEMA17 mount plate with a foot that screws to the wooden base."""
    plate = box("motor_mount", 0, 8, -26, 46, 0, H + 26)
    foot = box("foot", 8, 38, -26, 46, 0, 5)
    rib1 = box("rib1", 8, 24, -26, -21, 0, 20)
    rib2 = box("rib2", 8, 24, 41, 46, 0, 20)
    join(plate, foot, rib1, rib2)
    tools = [cyl("boss", NEMA_BOSS, 30, (4, 0, H))]
    for dy in (-NEMA_PITCH / 2, NEMA_PITCH / 2):
        for dz in (-NEMA_PITCH / 2, NEMA_PITCH / 2):
            tools.append(cyl("m3", M3, 30, (4, dy, H + dz)))
    tools.append(cyl("guide", ROD_CLEAR, 30, (4, G, H)))
    tools.append(cyl("ws1", WOOD_SCREW, 20, (30, -14, 2.5), axis="Z"))
    tools.append(cyl("ws2", WOOD_SCREW, 20, (30, 34, 2.5), axis="Z"))
    cut(plate, *tools)
    return plate


def end_block():
    """Holds the 608 bearing at the far end of the lead screw, the guide rod,
    and the syringe barrel flange (barrel passes through the U opening)."""
    x0, x1 = L, L + 14
    lower = box("end_block", x0, x1, -14, 46, 0, H + 14)
    upper = box("upper", x0, x1, S - 28, S + 28, H, ZS + 20)
    foot = box("foot", x0 - 30, x0, -14, 46, 0, 5)
    join(lower, upper, foot)
    tools = [
        cyl("bearing", BEARING_D, BEARING_T * 2, (x1, 0, H)),  # pocket from the outer face
        cyl("rod", 10.0, 40, (x0 + 7, 0, H)),
        cyl("guide", ROD_CLEAR, 40, (x0 + 7, G, H)),
        box("u", x0 - 1, x1 + 1, S - U_LARGE / 2, S + U_LARGE / 2, ZS - 16, ZS + 40),
        cyl("clamp_a", M4, 40, (x0 + 7, S - 23, ZS)),
        cyl("clamp_b", M4, 40, (x0 + 7, S + 23, ZS)),
        cyl("ws1", WOOD_SCREW, 20, (x0 - 15, -6, 2.5), axis="Z"),
        cyl("ws2", WOOD_SCREW, 20, (x0 - 15, 38, 2.5), axis="Z"),
    ]
    cut(lower, *tools)
    lower.name = "end_block"
    return lower


def flange_clamp(u_width, name):
    """Plate that traps the syringe barrel flange against the end block with two M4 screws."""
    x0, x1 = L - 5, L
    plate = box(name, x0, x1, S - 28, S + 28, ZS - 20, ZS + 20)
    cut(
        plate,
        box("u", x0 - 1, x1 + 1, S - u_width / 2, S + u_width / 2, ZS - 16, ZS + 40),
        cyl("a", M4, 20, (x0 + 2.5, S - 23, ZS)),
        cyl("b", M4, 20, (x0 + 2.5, S + 23, ZS)),
    )
    return plate


def carriage():
    """Rides the lead screw (nut traps) and the guide rod; the arm pushes the
    plunger thumb-press, which drops into a 4 mm slot so the plunger cannot
    be pulled back (anti-siphon)."""
    body = box("carriage", 0, 24, -12, 44, H - 14, H + 14)
    arm = box("arm", 14, 24, S - 22, S + 22, H + 14, ZS + 24)
    walls_a = box("wa", 24, 33, S - 22, S - 18, H + 14, ZS + 24)
    walls_b = box("wb", 24, 33, S + 18, S + 22, H + 14, ZS + 24)
    floor = box("floor", 24, 33, S - 22, S + 22, H + 14, H + 17)
    lip = box("lip", 28, 33, S - 22, S + 22, H + 14, ZS + 24)
    join(body, arm, walls_a, walls_b, floor, lip)
    cut(
        body,
        cyl("rod", ROD_CLEAR, 60, (12, 0, H)),
        hex_prism("nut_a", NUT_AF, NUT_DEPTH * 2, (0, 0, H)),        # pocket from -X face
        hex_prism("nut_b", NUT_AF, NUT_DEPTH * 2, (24, 0, H)),       # second nut, anti-backlash
        cyl("guide", GUIDE_SLIDE, 60, (12, G, H)),
        box("slot", 24, 28, S - 18, S + 18, H + 17, ZS + 30),          # thumb-press gap
        box("rodslot", 27, 34, S - 9, S + 9, H + 20, ZS + 30),         # plunger rod passes +X
    )
    body.name = "carriage"
    return body


def clamp_cam():
    """Eccentric cam for a TT gear motor; squeezes the IV tube against a wall to
    make an occlusion on command. Shaft hole is double-D; verify the motor first."""
    cam = cyl("clamp_cam", 24, 6, (5, 0, 0), axis="Z")
    hub = cyl("hub", 10, 4, (0, 0, 5), axis="Z")
    join(cam, hub)
    shaft = cyl("shaft", TT_SHAFT_D, 30, (0, 0, 0), axis="Z")
    flat = TT_SHAFT_FLAT / 2
    keep = box("keep", -flat, flat, -10, 10, -20, 20)
    # double-D = round shaft intersected with a slab
    mod = shaft.modifiers.new(name="i", type="BOOLEAN")
    mod.operation = "INTERSECT"
    mod.solver = "EXACT"
    mod.object = keep
    bpy.ops.object.select_all(action="DESELECT")
    shaft.select_set(True)
    bpy.context.view_layer.objects.active = shaft
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(keep, do_unlink=True)
    cut(cam, shaft)
    cam.name = "clamp_cam"
    return cam


# ---------------------------------------------------------------- preview scene
def placeholder(name, ob, color):
    ob.name = name
    ob.color = color
    return ob


def build_preview(parts):
    """Place the printed parts in their assembled positions next to placeholder
    hardware (motor, rods, syringe) for a visual check. STL files are exported
    before this runs, so moving parts here does not affect them."""
    printed = (0.07, 0.71, 0.90, 1.0)   # Eddy cyan
    xc = 64.0                           # carriage position with a full 50 mL syringe
    for ob in parts:
        ob.color = printed
        if ob.name == "carriage":
            ob.location.x += xc
    placeholder("wood", box("w", -60, L + 120, -40, 60, -12, 0), (0.62, 0.47, 0.32, 1))
    placeholder("nema17", box("m", -40, 0, -21.15, 21.15, H - 21.15, H + 21.15), (0.15, 0.15, 0.17, 1))
    placeholder("coupler", cyl("c", 19, 25, (20.5, 0, H)), (0.75, 0.75, 0.78, 1))
    placeholder("lead_screw", cyl("r", 8, L - 25 + 22, ((L + 33 + 22) / 2, 0, H)), (0.7, 0.7, 0.72, 1))
    placeholder("guide_rod", cyl("g", 8, L + 30, ((L + 30) / 2 - 6, G, H)), (0.7, 0.7, 0.72, 1))
    placeholder("barrel", cyl("b", 29, 95, (L + 47.5, S, ZS)), (0.92, 0.95, 0.97, 1))
    placeholder("flange", box("f", L - 7, L - 5, S - 22, S + 22, ZS - 15, ZS + 15), (0.92, 0.95, 0.97, 1))
    thumb_x = xc + 26
    placeholder("thumb", cyl("t", 34, 2.5, (thumb_x, S, ZS)), (0.85, 0.88, 0.9, 1))
    placeholder("plunger", cyl("p", 14, L - thumb_x, ((L + thumb_x) / 2, S, ZS)), (0.85, 0.88, 0.9, 1))


def render(path, cam_loc, target):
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
    cam_data.lens = 40
    scene.camera = cam
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


# ---------------------------------------------------------------- main
def main():
    os.makedirs(STL_DIR, exist_ok=True)
    os.makedirs(RENDER_DIR, exist_ok=True)
    clear_scene()

    parts = [
        (motor_mount(), "motor_mount.stl", 2),
        (end_block(), "end_block.stl", 2),
        (carriage(), "carriage.stl", 2),
        (flange_clamp(U_LARGE, "flange_clamp_large"), "flange_clamp_large.stl", 2),
        (flange_clamp(U_SMALL, "flange_clamp_small"), "flange_clamp_small.stl", 4),
    ]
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
    build_preview([p[0] for p in parts if p[1] != "clamp_cam.stl"])
    render(os.path.join(RENDER_DIR, "assembly_iso.png"), (-120, -260, 220), (L / 2, 10, 40))
    render(os.path.join(RENDER_DIR, "assembly_side.png"), (L / 2 + 20, -460, 60), (L / 2 + 20, 10, 45))
    render(os.path.join(RENDER_DIR, "carriage_detail.png"), (-10, -90, 150), (70, 17, 45))


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:  # make failures visible in headless runs
        import traceback
        traceback.print_exc()
        sys.exit(1)
