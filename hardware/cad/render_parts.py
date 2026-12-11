"""Render one picture of each STL in stl/ to renders/parts/<name>.png.

    blender --background --factory-startup --python hardware/cad/render_parts.py
"""
import glob
import os

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
STL_DIR = os.path.join(HERE, "stl")
OUT_DIR = os.path.join(HERE, "renders", "parts")
os.makedirs(OUT_DIR, exist_ok=True)

for path in sorted(glob.glob(os.path.join(STL_DIR, "*.stl"))):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.stl_import(filepath=path)
    ob = bpy.context.selected_objects[0]
    mat = bpy.data.materials.new("part")
    mat.diffuse_color = (0.35, 0.78, 0.95, 1)
    ob.data.materials.append(mat)
    bpy.ops.object.origin_set(type="ORIGIN_GEOMETRY", center="BOUNDS")
    ob.location = (0, 0, 0)
    dims = ob.dimensions

    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "MATERIAL"
    sc.display.shading.show_cavity = True
    sc.display.shading.background_type = "VIEWPORT"
    sc.display.shading.background_color = (1, 1, 1)
    sc.view_settings.view_transform = "Standard"
    sc.render.resolution_x, sc.render.resolution_y = 1000, 750

    cam_data = bpy.data.cameras.new("cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = dims.length * 1.15 * 4 / 3  # fits the part in the shorter (vertical) side
    cam = bpy.data.objects.new("cam", cam_data)
    sc.collection.objects.link(cam)
    d = Vector((1.0, -1.2, 0.9)).normalized() * max(dims) * 4
    cam.location = d
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    sc.camera = cam

    name = os.path.splitext(os.path.basename(path))[0]
    sc.render.filepath = os.path.join(OUT_DIR, name + ".png")
    bpy.ops.render.render(write_still=True)
    print("RENDERED %s: %.1f x %.1f x %.1f mm" % ((name,) + tuple(dims)))
