#!/usr/bin/env python3
"""
Procedural Blender 5.3.0 generator for LaserPointer v2.0.1 assets:
  - build/assets/SM_LaserPointer.fbx (+ SOCKET_Muzzle)
  - build/assets/T_Icon_LaserPointer_512.png
  - build/assets/T_Icon_LaserPointer_256.png
  - build/assets/SM_LaserBeam.fbx
  - build/assets/SM_LaserDot.fbx

SM_LaserPointer runs along +Z from Z=-0.078m to Z=+0.165m (grip center at (0,0,0))
for the over-the-shoulder icepick tactical flashlight hold (AE_Generic1Hand).

Run:
  blender --background --python-exit-code 1 --python tools/generate_equipment_models.py
"""

from __future__ import annotations

import math
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = REPO_ROOT / "build" / "assets"

COL_CHARCOAL = (0.07, 0.08, 0.09, 1.0)
COL_GRIP_DARK = (0.04, 0.045, 0.052, 1.0)
COL_STEEL = (0.32, 0.35, 0.39, 1.0)
COL_ORANGE = (0.95, 0.34, 0.03, 1.0)


def _reset_scene() -> bpy.types.Scene:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0
    scene.unit_settings.length_unit = "METERS"
    return scene


def _apply_face_color(
    bm: bmesh.types.BMesh,
    faces: list[bmesh.types.BMFace],
    color: tuple[float, float, float, float],
    mat_idx: int = 0,
) -> None:
    color_layer = bm.loops.layers.color.get("Col") or bm.loops.layers.color.new("Col")
    for f in faces:
        f.material_index = mat_idx
        for loop in f.loops:
            loop[color_layer] = color


def _add_z_cylinder(
    bm: bmesh.types.BMesh,
    z0: float,
    z1: float,
    radius0: float,
    radius1: float,
    segments: int,
    color: tuple[float, float, float, float],
    mat_idx: int = 0,
    cap_start: bool = True,
    cap_end: bool = True,
    smooth_sides: bool = True,
    phase_rad: float = 0.0,
) -> list[bmesh.types.BMFace]:
    r0_verts = []
    r1_verts = []
    for k in range(segments):
        th = phase_rad + 2.0 * math.pi * k / float(segments)
        cx = math.cos(th)
        sy = math.sin(th)
        r0_verts.append(bm.verts.new((cx * radius0, sy * radius0, z0)))
        r1_verts.append(bm.verts.new((cx * radius1, sy * radius1, z1)))

    faces: list[bmesh.types.BMFace] = []
    for k in range(segments):
        kn = (k + 1) % segments
        f = bm.faces.new((r0_verts[k], r0_verts[kn], r1_verts[kn], r1_verts[k]))
        f.smooth = smooth_sides
        faces.append(f)

    if cap_start:
        f_start = bm.faces.new(list(reversed(r0_verts)))
        f_start.smooth = False
        faces.append(f_start)
    if cap_end:
        f_end = bm.faces.new(r1_verts)
        f_end.smooth = False
        faces.append(f_end)

    _apply_face_color(bm, faces, color, mat_idx)
    return faces


def _add_z_hollow_bezel(
    bm: bmesh.types.BMesh,
    z0: float,
    z1: float,
    outer_r0: float,
    outer_r1: float,
    inner_r0: float,
    inner_r1: float,
    segments: int,
    color: tuple[float, float, float, float],
    inner_color: tuple[float, float, float, float],
) -> None:
    """Create an annular machined bezel crown open at +Z so the recessed lens stays unobstructed."""
    outer_0 = []
    outer_1 = []
    inner_0 = []
    inner_1 = []
    for k in range(segments):
        th = 2.0 * math.pi * k / float(segments)
        cx = math.cos(th)
        sy = math.sin(th)
        outer_0.append(bm.verts.new((cx * outer_r0, sy * outer_r0, z0)))
        outer_1.append(bm.verts.new((cx * outer_r1, sy * outer_r1, z1)))
        inner_0.append(bm.verts.new((cx * inner_r0, sy * inner_r0, z0 + 0.002)))
        inner_1.append(bm.verts.new((cx * inner_r1, sy * inner_r1, z1)))

    outer_faces = []
    inner_faces = []
    for k in range(segments):
        kn = (k + 1) % segments
        f_out = bm.faces.new((outer_0[k], outer_0[kn], outer_1[kn], outer_1[k]))
        f_out.smooth = True
        outer_faces.append(f_out)

        f_lip = bm.faces.new((outer_1[k], outer_1[kn], inner_1[kn], inner_1[k]))
        f_lip.smooth = False
        outer_faces.append(f_lip)

        f_back = bm.faces.new((inner_0[k], inner_0[kn], outer_0[kn], outer_0[k]))
        f_back.smooth = False
        outer_faces.append(f_back)

        f_in = bm.faces.new((inner_1[k], inner_1[kn], inner_0[kn], inner_0[k]))
        f_in.smooth = True
        inner_faces.append(f_in)

    _apply_face_color(bm, outer_faces, color, mat_idx=0)
    _apply_face_color(bm, inner_faces, inner_color, mat_idx=0)


def _add_box_part(
    bm: bmesh.types.BMesh,
    center: tuple[float, float, float],
    size: tuple[float, float, float],
    color: tuple[float, float, float, float],
    mat_idx: int = 0,
    tilt_y_rad: float = 0.0,
) -> list[bmesh.types.BMFace]:
    ret = bmesh.ops.create_cube(bm, size=1.0)
    verts = ret["verts"]
    sx, sy, sz = size
    cx, cy, cz = center
    rot = Matrix.Rotation(tilt_y_rad, 4, "Y")
    for v in verts:
        local = Vector((v.co.x * sx, v.co.y * sy, v.co.z * sz))
        v.co = (rot @ local) + Vector((cx, cy, cz))

    vert_set = set(verts)
    faces = [f for f in bm.faces if all(v in vert_set for v in f.verts)]
    for f in faces:
        f.smooth = False
    _apply_face_color(bm, faces, color, mat_idx)
    return faces


def _assign_triplanar_uvs(bm: bmesh.types.BMesh, layer_name: str, scale: float = 4.0) -> None:
    uv_layer = bm.loops.layers.uv.get(layer_name) or bm.loops.layers.uv.new(layer_name)
    for f in bm.faces:
        n = f.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in f.loops:
            p = loop.vert.co
            if az >= ax and az >= ay:
                u, v = p.x * scale + 0.5, p.y * scale + 0.5
            elif ax >= ay and ax >= az:
                u, v = p.y * scale + 0.5, p.z * scale + 0.5
            else:
                u, v = p.x * scale + 0.5, p.z * scale + 0.5
            loop[uv_layer].uv = (u, v)


def _create_blender_pointer_materials() -> tuple[bpy.types.Material, bpy.types.Material]:
    mat_body = bpy.data.materials.new("M_LaserPointerBody")
    mat_body.use_nodes = True
    nt = mat_body.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Metallic"].default_value = 0.72
    bsdf.inputs["Roughness"].default_value = 0.34
    vcol = nt.nodes.new("ShaderNodeVertexColor")
    vcol.layer_name = "Col"
    nt.links.new(vcol.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    mat_lens = bpy.data.materials.new("M_LaserPointerLens")
    mat_lens.use_nodes = True
    nt2 = mat_lens.node_tree
    nt2.nodes.clear()
    out2 = nt2.nodes.new("ShaderNodeOutputMaterial")
    bsdf2 = nt2.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf2.inputs["Base Color"].default_value = (0.02, 0.02, 0.025, 1.0)
    bsdf2.inputs["Metallic"].default_value = 0.15
    bsdf2.inputs["Roughness"].default_value = 0.08
    bsdf2.inputs["Emission Color"].default_value = (0.98, 0.32, 0.02, 1.0)
    bsdf2.inputs["Emission Strength"].default_value = 10.0
    nt2.links.new(bsdf2.outputs["BSDF"], out2.inputs["Surface"])

    return mat_body, mat_lens


def _build_pointer_mesh(mat_body: bpy.types.Material, mat_lens: bpy.types.Material) -> bpy.types.Object:
    bm = bmesh.new()

    # 1. Tailcap (Z in [-0.078, -0.052] m) + recessed FICSIT orange rear clicky switch
    _add_z_cylinder(bm, -0.078, -0.074, 0.0090, 0.0090, 16, COL_ORANGE)
    _add_z_cylinder(bm, -0.075, -0.070, 0.0165, 0.0198, 24, COL_STEEL)
    _add_z_cylinder(bm, -0.070, -0.055, 0.0198, 0.0198, 24, COL_STEEL)
    _add_z_cylinder(bm, -0.055, -0.052, 0.0198, 0.0185, 24, COL_STEEL)

    # 2. Knurled cylindrical grip sleeve centered at palm grip (0, 0, 0) (Z in [-0.052, +0.056] m)
    _add_z_cylinder(bm, -0.052, 0.056, 0.0185, 0.0185, 24, COL_CHARCOAL)
    for gz in (-0.042, -0.021, 0.000, 0.021, 0.042):
        _add_z_cylinder(bm, gz - 0.0052, gz + 0.0052, 0.0198, 0.0198, 24, COL_GRIP_DARK)

    # 3. Octagonal anti-roll shoulder & inner-side tactical rocker switch (Z in [0.056, 0.088] m)
    _add_z_cylinder(bm, 0.056, 0.063, 0.0185, 0.0230, 24, COL_STEEL)
    _add_z_cylinder(
        bm,
        0.063,
        0.083,
        0.0242,
        0.0242,
        8,
        COL_STEEL,
        smooth_sides=False,
        phase_rad=math.pi / 8.0,
    )
    _add_z_cylinder(bm, 0.083, 0.088, 0.0230, 0.0220, 24, COL_STEEL)

    # Inner-side rocker switch (-Y remains on the camera-facing inner side after 180 deg pitch flip)
    _add_box_part(bm, (0.0, -0.0230, 0.073), (0.014, 0.008, 0.022), COL_GRIP_DARK)
    _add_box_part(bm, (0.0, -0.0266, 0.073), (0.008, 0.005, 0.014), COL_ORANGE)

    # 4. Machined heatsink fins & bold FICSIT orange collar (Z in [0.088, 0.132] m)
    _add_z_cylinder(bm, 0.088, 0.112, 0.0212, 0.0212, 24, COL_CHARCOAL)
    for fz in (0.092, 0.100, 0.108):
        _add_z_cylinder(bm, fz - 0.0020, fz + 0.0020, 0.0255, 0.0255, 24, COL_STEEL)

    _add_z_cylinder(bm, 0.112, 0.116, 0.0225, 0.0272, 24, COL_ORANGE)
    _add_z_cylinder(bm, 0.116, 0.128, 0.0272, 0.0272, 24, COL_ORANGE)
    _add_z_cylinder(bm, 0.128, 0.132, 0.0272, 0.0265, 24, COL_ORANGE)

    # Barrel backing plate right behind the recessed lens cavity
    _add_z_cylinder(bm, 0.132, 0.150, 0.0238, 0.0238, 24, COL_CHARCOAL)

    # 5. Flared open tactical bezel crown (Z in [0.132, 0.165] m)
    _add_z_hollow_bezel(
        bm,
        z0=0.132,
        z1=0.165,
        outer_r0=0.0268,
        outer_r1=0.0295,
        inner_r0=0.0212,
        inner_r1=0.0235,
        segments=24,
        color=COL_STEEL,
        inner_color=COL_GRIP_DARK,
    )

    # 6. Recessed circular emitter lens facing +Z (Material Slot 1: M_LaserPointerLens)
    _add_z_cylinder(
        bm,
        0.148,
        0.161,
        0.0210,
        0.0210,
        24,
        COL_ORANGE,
        mat_idx=1,
        cap_start=False,
        cap_end=True,
    )

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    _assign_triplanar_uvs(bm, "UVMap", scale=4.0)
    _assign_triplanar_uvs(bm, "LightmapUV", scale=2.2)

    mesh = bpy.data.meshes.new("SM_LaserPointer")
    bm.to_mesh(mesh)
    bm.free()

    mesh.materials.append(mat_body)
    mesh.materials.append(mat_lens)

    obj = bpy.data.objects.new("SM_LaserPointer", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = (0.0, 0.0, 0.0)
    obj.scale = (1.0, 1.0, 1.0)
    return obj


def _configure_cycles_device(scene: bpy.types.Scene) -> None:
    scene.render.engine = "CYCLES"
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for dev_type in ("OPTIX", "CUDA"):
            try:
                prefs.compute_device_type = dev_type
                prefs.get_devices()
                devs = [d for d in prefs.devices if d.type == dev_type]
                if devs:
                    for d in prefs.devices:
                        d.use = d.type == dev_type
                    scene.cycles.device = "GPU"
                    return
            except Exception:
                continue
    except Exception:
        pass
    scene.cycles.device = "CPU"


def _point_at(obj: bpy.types.Object, target: Vector) -> None:
    direction = target - obj.location
    obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def _auto_frame_camera(scene: bpy.types.Scene, cam: bpy.types.Object, mesh_obj: bpy.types.Object, fill_ndc: float = 0.85) -> None:
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    eval_obj = mesh_obj.evaluated_get(depsgraph)
    me = eval_obj.to_mesh()
    try:
        n = len(me.vertices)
        raw = np.empty(n * 3, dtype=np.float64)
        me.vertices.foreach_get("co", raw)
        verts = raw.reshape((n, 3))
        mw = np.asarray(eval_obj.matrix_world, dtype=np.float64)
        pts = verts @ mw[:3, :3].T + mw[:3, 3]
    finally:
        eval_obj.to_mesh_clear()

    cam_mw = cam.matrix_world.copy()
    rot_quat = cam_mw.to_quaternion()
    rot3 = cam_mw.to_3x3()
    right = np.asarray((rot3 @ Vector((1.0, 0.0, 0.0))).normalized(), dtype=np.float64)
    up = np.asarray((rot3 @ Vector((0.0, 1.0, 0.0))).normalized(), dtype=np.float64)
    forward = np.asarray((rot3 @ Vector((0.0, 0.0, -1.0))).normalized(), dtype=np.float64)

    center = (pts.min(axis=0) + pts.max(axis=0)) * 0.5
    rel = pts - center
    u = rel @ right
    v = rel @ up
    w = rel @ forward

    span_uv = max(float(u.max() - u.min()), float(v.max() - v.min()), 1e-4)
    w_min = float(w.min())
    w_max = float(w.max())

    sensor = cam.data.sensor_height if cam.data.sensor_fit == "VERTICAL" else cam.data.sensor_width
    tan_half = max((float(sensor) * 0.5) / float(cam.data.lens), 1e-4)

    def eval_span(dist_val: float) -> tuple[float, float, float]:
        depth = np.maximum(w + dist_val, 1e-4)
        inv_z = 1.0 / (depth * tan_half)
        du_v = 0.5 * float(u.min() + u.max())
        dv_v = 0.5 * float(v.min() + v.max())
        mean_inv = float(inv_z.mean())
        for _ in range(8):
            nx = (u - du_v) * inv_z
            ny = (v - dv_v) * inv_z
            du_v += 0.35 * float(nx.min() + nx.max()) / mean_inv
            dv_v += 0.35 * float(ny.min() + ny.max()) / mean_inv
        nx = (u - du_v) * inv_z
        ny = (v - dv_v) * inv_z
        return max(0.5 * float(nx.max() - nx.min()), 0.5 * float(ny.max() - ny.min())), du_v, dv_v

    d_lo = -w_min + max(0.04, span_uv * 0.02)
    d_hi = max(d_lo * 2.0, -w_min + span_uv / (fill_ndc * tan_half))
    while eval_span(d_hi)[0] > fill_ndc and d_hi < 1e4:
        d_hi *= 2.0
    for _ in range(24):
        d_mid = 0.5 * (d_lo + d_hi)
        if eval_span(d_mid)[0] > fill_ndc:
            d_lo = d_mid
        else:
            d_hi = d_mid

    dist = 0.5 * (d_lo + d_hi)
    _, du, dv = eval_span(dist)
    cam.location = Vector(center - dist * forward + du * right + dv * up)
    cam.rotation_euler = rot_quat.to_euler(cam.rotation_mode)
    cam.data.clip_start = 0.005
    cam.data.clip_end = max(10.0, (dist + w_max) * 4.0)


def _render_pointer_icons(scene: bpy.types.Scene, pointer_obj: bpy.types.Object) -> None:
    world = bpy.data.worlds.new("LaserPointerStudioWorld")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (0.14, 0.16, 0.19, 1.0)
    bg.inputs["Strength"].default_value = 0.85
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])

    # 3-point studio lighting tailored for the vertical cylinder framed diagonally
    lights = [
        ("KeyLight", (0.45, -0.55, 0.50), 22.0, 0.45, (1.0, 0.96, 0.90)),
        ("FillLight", (-0.50, -0.35, 0.25), 11.0, 0.65, (0.80, 0.89, 1.0)),
        ("RimLight", (-0.20, 0.60, 0.40), 18.0, 0.40, (1.0, 0.86, 0.72)),
    ]
    target = Vector((0.0, 0.0, 0.045))
    for lname, loc, energy, size, color in lights:
        ldata = bpy.data.lights.new(name=lname, type="AREA")
        ldata.energy = energy
        ldata.size = size
        ldata.color = color
        lobj = bpy.data.objects.new(lname, ldata)
        lobj.location = loc
        _point_at(lobj, target)
        scene.collection.objects.link(lobj)

    cam_data = bpy.data.cameras.new("StudioIconCam")
    cam_data.lens = 58.0
    cam_obj = bpy.data.objects.new("StudioIconCam", cam_data)
    # Slightly above +Z looking toward -Y/-X side so thumb switch and glowing top lens both read clearly
    cam_obj.location = Vector((0.36, -0.36, 0.26))
    _point_at(cam_obj, target)
    roll = cam_obj.rotation_euler.to_matrix() @ Euler((0.0, 0.0, math.radians(42.0)), "XYZ").to_matrix()
    cam_obj.rotation_euler = roll.to_euler()
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    _auto_frame_camera(scene, cam_obj, pointer_obj, fill_ndc=0.85)
    _configure_cycles_device(scene)
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 512
    scene.render.resolution_y = 512
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"

    icon_512 = OUT_DIR / "T_Icon_LaserPointer_512.png"
    icon_256 = OUT_DIR / "T_Icon_LaserPointer_256.png"
    scene.render.filepath = str(icon_512)
    try:
        bpy.ops.render.render(write_still=True)
    except Exception:
        scene.cycles.device = "CPU"
        bpy.ops.render.render(write_still=True)

    img = bpy.data.images.load(str(icon_512))
    img.scale(256, 256)
    img.filepath_raw = str(icon_256)
    img.file_format = "PNG"
    img.save()
    print(f"[OK] Rendered studio icons: {icon_512}, {icon_256}")


def _export_selected_fbx(objs: list[bpy.types.Object], out_path: Path) -> None:
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objs:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(
        filepath=str(out_path),
        use_selection=True,
        apply_unit_scale=True,
        global_scale=1.0,
        mesh_smooth_type="FACE",
        use_mesh_modifiers=True,
        add_leaf_bones=False,
        axis_forward="X",
        axis_up="Z",
    )
    print(f"[OK] Exported FBX -> {out_path}")


def generate_pointer_and_icons() -> None:
    scene = _reset_scene()
    mat_body, mat_lens = _create_blender_pointer_materials()
    pointer_obj = _build_pointer_mesh(mat_body, mat_lens)

    socket_empty = bpy.data.objects.new("SOCKET_Muzzle", None)
    socket_empty.empty_display_type = "ARROWS"
    socket_empty.empty_display_size = 0.02
    socket_empty.location = (0.0, 0.0, 0.168)
    socket_empty.scale = (1.0, 1.0, 1.0)
    scene.collection.objects.link(socket_empty)

    _render_pointer_icons(scene, pointer_obj)
    _export_selected_fbx([pointer_obj, socket_empty], OUT_DIR / "SM_LaserPointer.fbx")


def generate_laser_beam() -> None:
    scene = _reset_scene()
    mat_beam = bpy.data.materials.new("M_LaserBeam")

    bm = bmesh.new()
    uv0 = bm.loops.layers.uv.new("UVMap")
    uv1 = bm.loops.layers.uv.new("LightmapUV")

    for deg in (0.0, 45.0, 90.0, 135.0):
        th = math.radians(deg)
        ry = math.cos(th) * 0.005
        rz = math.sin(th) * 0.005

        v00 = bm.verts.new((0.00, -ry, -rz))
        v10 = bm.verts.new((0.01, -ry, -rz))
        v11 = bm.verts.new((0.01, ry, rz))
        v01 = bm.verts.new((0.00, ry, rz))

        f = bm.faces.new((v00, v10, v11, v01))
        f.material_index = 0
        uv_coords = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
        for loop, uv in zip(f.loops, uv_coords):
            loop[uv0].uv = uv
            loop[uv1].uv = uv

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new("SM_LaserBeam")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(mat_beam)

    obj = bpy.data.objects.new("SM_LaserBeam", mesh)
    scene.collection.objects.link(obj)
    _export_selected_fbx([obj], OUT_DIR / "SM_LaserBeam.fbx")


def generate_laser_dot() -> None:
    scene = _reset_scene()
    mat_dot = bpy.data.materials.new("M_LaserDot")

    bm = bmesh.new()
    uv0 = bm.loops.layers.uv.new("UVMap")
    uv1 = bm.loops.layers.uv.new("LightmapUV")

    v00 = bm.verts.new((0.0, -0.005, -0.005))
    v10 = bm.verts.new((0.0, 0.005, -0.005))
    v11 = bm.verts.new((0.0, 0.005, 0.005))
    v01 = bm.verts.new((0.0, -0.005, 0.005))

    f = bm.faces.new((v00, v10, v11, v01))
    f.material_index = 0
    uv_coords = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
    for loop, uv in zip(f.loops, uv_coords):
        loop[uv0].uv = uv
        loop[uv1].uv = uv

    bmesh.ops.triangulate(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new("SM_LaserDot")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(mat_dot)

    obj = bpy.data.objects.new("SM_LaserDot", mesh)
    scene.collection.objects.link(obj)
    _export_selected_fbx([obj], OUT_DIR / "SM_LaserDot.fbx")


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    generate_pointer_and_icons()
    generate_laser_beam()
    generate_laser_dot()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
