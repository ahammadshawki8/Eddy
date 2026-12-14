"""Virtual fit check for the Eddy chassis.

Run headless after build_parts.py:
  blender --background --factory-startup --python hardware/cad/fit_check.py

Builds the printed parts from build_parts.py, places models of the bought
hardware (motor, coupler, rods, nuts, washers, bearing, screws) and of the
10, 20 and 50 mL syringes, then:
  1. measures the overlap volume of every pair of static parts,
  2. sweeps the carriage, retainer and plunger over the full travel in 2 mm
     steps and measures the overlap against everything else,
  3. checks that a deliberate collision is detected (so a silent checker
     cannot pass),
  4. reports the clearances that matter for assembly and the travel each
     syringe needs.
Writes hardware/cad/fit_report.txt and exits 1 on any unexpected overlap.
"""

import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_parts as bp  # noqa: E402

TOL_MM3 = 0.5   # overlap below this is coplanar contact, not a collision

# Pairs that are meant to touch or engage: threads, press fits, coaxial parts.
ENGAGED = {
    frozenset(p) for p in [
        ("coupler", "lead_screw"), ("coupler", "motor"), ("motor", "lead_screw"),
        ("bearing", "lead_screw"), ("barrel", "flange"), ("thumb", "plunger_rod"),
        ("plunger_rod", "flange"),
    ]
}


def engaged(a, b):
    if frozenset((a, b)) in ENGAGED:
        return True
    pair = {a, b}
    rods = {"lead_screw", "guide_rod"}
    if pair & rods and any(n.startswith(("g_nut", "g_washer", "e_", "c_nut")) for n in pair):
        return True                                   # nuts and washers threaded on the rods
    if "motor" in pair and any(n.startswith("m_screw") for n in pair):
        return True                                   # M3 thread in the motor
    if "carriage" in pair and any(n.startswith("r_screw") for n in pair):
        return True                                   # M3 self-taps into the carriage pilot hole
    if "wood" in pair and any(n.startswith("w_screw") for n in pair):
        return True
    return False


def world_aabb(ob):
    pts = [ob.matrix_world @ Vector(c) for c in ob.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi


def aabb_overlap(a, b, pad=0.01):
    alo, ahi = world_aabb(a)
    blo, bhi = world_aabb(b)
    return all(alo[i] < bhi[i] - pad and blo[i] < ahi[i] - pad for i in range(3))


def overlap_mm3(a, b):
    """Volume of a intersected with b (world space), in mm^3."""
    if not aabb_overlap(a, b):
        return 0.0
    tmp = a.copy()
    tmp.data = a.data.copy()
    bpy.context.scene.collection.objects.link(tmp)
    mod = tmp.modifiers.new(name="i", type="BOOLEAN")
    mod.operation = "INTERSECT"
    mod.solver = "EXACT"
    mod.object = b
    bpy.ops.object.select_all(action="DESELECT")
    tmp.select_set(True)
    bpy.context.view_layer.objects.active = tmp
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bm = bmesh.new()
    bm.from_mesh(tmp.data)
    vol = abs(bm.calc_volume(signed=True))
    bm.free()
    mesh = tmp.data
    bpy.data.objects.remove(tmp, do_unlink=True)
    bpy.data.meshes.remove(mesh)
    return vol


def check_pairs(objs, label, failures, skip_same_group=None):
    names = sorted(objs)
    worst = 0.0
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            if engaged(a, b):
                continue
            if skip_same_group and skip_same_group(a, b):
                continue
            v = overlap_mm3(objs[a], objs[b])
            worst = max(worst, v if v > TOL_MM3 else 0.0)
            if v > TOL_MM3:
                failures.append(f"{label}: {a} x {b} overlap {v:.1f} mm3")
    return worst


def gap_x(a_hi_x, b_lo_x):
    return b_lo_x - a_hi_x


def main():
    bp.clear_scene()
    printed = {}
    for ob, fname, _ in bp.printed_parts():
        printed[fname[:-4]] = ob
    static = {
        "motor_mount": printed["motor_mount"],
        "end_block": printed["end_block"],
    }
    static.update(bp.static_hardware())

    failures = []
    report = []

    # 1. Static assembly.
    check_pairs(static, "static", failures)
    report.append(f"static assembly: {len(static)} objects, all pairs checked")

    moving_base = {"carriage": printed["carriage"]}
    moving_base.update(bp.carriage_hardware())
    for size in bp.SYRINGES:
        ob = printed[f"retainer_{size}"]
        ob["base_x"] = ob.location.x
    for ob in moving_base.values():
        ob["base_x"] = ob.location.x  # objects keep their build position as origin

    def place(ob, xc):
        ob.location.x = ob["base_x"] + xc
        bpy.context.view_layer.update()  # refresh matrix_world for the bounding-box pre-filter

    # 2. Sweep each syringe size over the full travel.
    steps = []
    x = bp.XC_MIN
    while x < bp.XC_MAX:
        steps.append(round(x, 2))
        x += 2.0
    steps.append(bp.XC_MAX)
    sweeps = 0
    spacers_parked = [n for n in printed if n.startswith("spacer_")]
    for n in spacers_parked:
        printed[n]["base_x"] = printed[n].location.x
        place(printed[n], 1000.0)
    for size in bp.SYRINGES:
        syr = bp.syringe_static(size)
        if f"spacer_{size}" in printed:
            sp = printed[f"spacer_{size}"]
            place(sp, 0.0)
            syr["spacer"] = sp
        all_static = dict(static)
        all_static.update(syr)
        # syringe against the frame, at rest
        check_pairs({**static, **syr}, f"{size} syringe seated", failures,
                    skip_same_group=lambda a, b: a in static and b in static)
        retainer = printed[f"retainer_{size}"]
        for other in bp.SYRINGES:
            if other != size:
                place(printed[f"retainer_{other}"], 1000.0)  # park unused retainers far away
        for xc in steps:
            moving = dict(moving_base)
            moving["retainer"] = retainer
            for ob in moving.values():
                place(ob, xc)
            pl = bp.plunger_parts(size, xc)
            moving.update(pl)
            # moving parts against each other
            check_pairs(moving, f"{size} xc={xc}", failures,
                        skip_same_group=lambda a, b: False)
            # moving parts against the static frame and syringe
            for mn, mo in moving.items():
                for sn, so in all_static.items():
                    if engaged(mn, sn):
                        continue
                    v = overlap_mm3(mo, so)
                    if v > TOL_MM3:
                        failures.append(f"{size} xc={xc}: {mn} x {sn} overlap {v:.1f} mm3")
            for ob in pl.values():
                mesh = ob.data
                bpy.data.objects.remove(ob, do_unlink=True)
                bpy.data.meshes.remove(mesh)
            sweeps += 1
        for name, ob in syr.items():
            if name == "spacer":
                place(ob, 1000.0)
            else:
                bpy.data.objects.remove(ob, do_unlink=True)
    report.append(f"travel sweep: carriage x = {bp.XC_MIN:.1f} to {bp.XC_MAX:.1f} mm, "
                  f"{len(steps)} positions x {len(bp.SYRINGES)} syringe sizes = {sweeps} poses")

    # 3. Self-test: the checker must see a crash past the end of travel.
    for ob in moving_base.values():
        place(ob, bp.XC_MAX + 6.0)
    place(printed["retainer_20ml"], bp.XC_MAX + 6.0)
    crash = overlap_mm3(printed["retainer_20ml"], static["end_block"])
    selftest_ok = crash > TOL_MM3
    report.append(f"self-test (retainer driven 6 mm past the stop): overlap {crash:.0f} mm3 -> "
                  + ("detected" if selftest_ok else "NOT DETECTED"))
    if not selftest_ok:
        failures.append("self-test: collision past the end stop was not detected")

    # 4. Clearances and travel budget.
    report.append("")
    report.append("clearances")
    report.append(f"  carriage to coupler at start of travel: {bp.XC_MIN - bp.COUPLER_X1:.1f} mm")
    report.append(f"  retainer to end block at end of travel: {bp.L - (bp.XC_MAX + 24 + bp.RET_DEPTH):.1f} mm")
    report.append(f"  carriage body to inner guide nut at end of travel: "
                  f"{(bp.L - bp.M8_WASHER_T - bp.M8_NUT_T) - (bp.XC_MAX + 24):.1f} mm")
    shaft_in = bp.MOTOR_SHAFT_L - bp.COUPLER_X0
    report.append(f"  motor shaft inside coupler: {shaft_in:.1f} mm (shaft assumed {bp.MOTOR_SHAFT_L:.0f} mm; "
                  f"a 20 mm shaft still gives {20 - bp.COUPLER_X0:.1f} mm)")
    report.append(f"  lead screw inside coupler: {bp.COUPLER_X1 - bp.LEAD_X0:.1f} mm")
    report.append(f"  M3 thread in motor: {bp.M3_LEN - (bp.PLATE_T - bp.cbore_depth()):.1f} mm "
                  f"(motor holes {bp.MOTOR_THREAD_DEPTH} mm deep)")
    report.append(f"  M3 into carriage pilot hole: {bp.M3_LEN - 5.0:.1f} mm")
    report.append("")
    report.append("syringes (barrel in the V, thumb in the retainer)")
    for size, sy in bp.SYRINGES.items():
        zc = bp.syringe_axis_z(sy["od"])
        thumb_face_max = bp.XC_MAX + 24.2 + bp.thumb_model_t(size)
        residual_mm = bp.FLANGE_X0 - thumb_face_max
        full_xc = bp.FLANGE_X0 - 24.2 - bp.thumb_model_t(size) - (sy["stroke"] + 10.0)
        ok = full_xc >= bp.XC_MIN
        report.append(
            f"  {size}: axis z = {zc:.1f} mm, thumb bottom z = {zc - sy['thumb'] / 2:.1f} (floor 45.0), "
            f"rod {sy['rod']} < slot {sy['slot']} < thumb {sy['thumb']}, "
            f"full syringe needs carriage at x = {full_xc:.0f} ({'ok' if ok else 'OUT OF RANGE'}), "
            f"thumb stops {residual_mm:.1f} mm before the flange"
        )
        if not ok:
            failures.append(f"{size}: full syringe needs carriage at {full_xc:.0f} < start {bp.XC_MIN:.0f}")
        gap = bp.thumb_gap(size)
        tt = sy["thumb_t"]
        if tt is None:
            report.append(f"        thumb-press: thickness NOT MEASURED, retainer gap {gap:.1f} mm (default)")
        else:
            bore_area_cm2 = math.pi * (sy["od"] - 2.4) ** 2 / 400.0  # rough bore from the barrel OD
            report.append(f"        thumb-press: {tt:.1f} mm thick, retainer gap {gap:.1f} mm, plunger can run "
                          f"ahead {gap - tt:.1f} mm (about {(gap - tt) / 10 * bore_area_cm2:.2f} mL)")
        fl, _, ft = sy["flange"]
        t = bp.spacer_thickness(size)
        if t is None:
            report.append(f"        flange: no spacer; {bp.FLANGE_SLOT - ft:.1f} mm free in the slot, "
                          f"rear wall holds {(fl - bp.REAR_U) / 2:.1f} mm a side")
        else:
            report.append(f"        flange: spacer {t:.2f} mm ({round(t / bp.LAYER)} layers) leaves {bp.FLANGE_SLOT - ft - t:.1f} mm free in the slot "
                          f"(was {bp.FLANGE_SLOT - ft:.1f}); wall holds {(fl - bp.SPACER_U) / 2:.1f} mm a side "
                          f"(was {(fl - bp.REAR_U) / 2:.1f}); rod {sy['rod']} in the {bp.SPACER_U:.0f} mm opening")
    report.append("")
    lead_d = bp.LEAD_DESIGN_X1 - bp.LEAD_DESIGN_X0
    guide_d = bp.GUIDE_DESIGN_X1 - bp.GUIDE_DESIGN_X0
    report.append("lengths to cut from the 1 m M8 rod (per channel)")
    report.append(f"  design: lead screw {lead_d:.0f} mm, guide rod {guide_d:.0f} mm; two channels use {2 * (lead_d + guide_d):.0f} mm")
    report.append(f"  as cut (modelled above): lead screw {bp.LEAD_X1 - bp.LEAD_X0:.0f} mm, guide rod {bp.GUIDE_X1 - bp.GUIDE_X0:.0f} mm")
    past_lock = bp.LEAD_X1 - bp.LOCK_NUT_X1
    report.append(f"  lead screw: {bp.COUPLER_X1 - bp.LEAD_X0:.1f} mm inside the coupler, end {past_lock:+.1f} mm past the lock nut's outer face "
                  f"(plain nut fully on the thread)")
    report.append(f"  guide rod: {-bp.GUIDE_X0 - bp.M8_WASHER_T - bp.M8_NUT_T:.1f} mm past the outer nut at the motor end, "
                  f"{bp.GUIDE_X1 - (bp.L + bp.EB_T + bp.M8_WASHER_T + bp.M8_NUT_T):.1f} mm at the end-block end")
    if past_lock < -bp.M8_LOCK_T / 2:
        failures.append(f"lead screw ends {past_lock:.1f} mm short of the lock nut's outer face: the lock nut has under half its thread")

    report.append("")
    if failures:
        report.append(f"RESULT: FAIL ({len(failures)} problems)")
        report.extend("  " + f for f in failures[:60])
    else:
        report.append("RESULT: PASS, no unexpected overlaps")
    text = "\n".join(report) + "\n"
    with open(os.path.join(bp.HERE, "fit_report.txt"), "w") as f:
        f.write(text)
    print(text)
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception:
        import traceback
        traceback.print_exc()
        sys.exit(2)
