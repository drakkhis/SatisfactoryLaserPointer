#!/usr/bin/env python3
"""
Procedural Blender 5.3.0 generator for LaserPointer v2.0.0 assets:
  - build/assets/SM_LaserPointer.fbx (+ SOCKET_Muzzle)
  - build/assets/T_Icon_LaserPointer_512.png
  - build/assets/T_Icon_LaserPointer_256.png
  - build/assets/SM_LaserBeam.fbx
  - build/assets/SM_LaserDot.fbx

Run:
  blender --background --python-exit-code 1 --python tools/generate_equipment_models.py
"""

from __future__ import annotations

import math
import sys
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


def _add_x_cylinder(
    bm: bmesh.types.BMesh,
    x0: float,
    x1: float,
    z_center: float,
    radius0: float,
    radius1: float,
    segments: int,
    color: tuple[float, float, float, float],
    mat_idx: int = 0,
    cap_start: bool = True,
    cap_end: bool = True,
) -> list[bmesh.types.BMFace]:
    r0_verts = []
    r1_verts = []
    for k in range(segments):
        th = 2.0 * math.pi * k / float(segments)
        cy = math.cos(th)
        sz = math.sin(th)
        r0_verts.append(bm.verts.new((x0, cy * radius0, z_center + sz * radius0)))
        r1_verts.append(bm.verts.new((x1, cy * radius1, z_center + sz * radius1)))

    faces: list[bmesh.types.BMFace] = []
    for k in range(segments):
        kn = (k + 1) % segments
        f = bm.faces.new((r0_verts[k], r1_verts[k], r1_verts[kn], r0_verts[kn]))
        f.smooth = True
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


def _add_x_hollow_bezel(
    bm: bmesh.types.BMesh,
    x0: float,
    x1: float,
    z_center: float,
    outer_r0: float,
    outer_r1: float,
    inner_r: float,
    segments: int,
    color: tuple[float, float, float, float],
    inner_color: tuple[float, float, float, float],
) -> None:
    """Create an annular machined muzzle crown open at +X so the recessed lens stays exposed."""
    outer_0 = []
    outer_1 = []
    inner_0 = []
    inner_1 = []
    for k in range(segments):
        th = 2.0 * math.pi * k / float(segments)
        cy = math.cos(th)
        sz = math.sin(th)
        outer_0.append(bm.verts.new((x0, cy * outer_r0, z_center + sz * outer_r0)))
        outer_1.append(bm.verts.new((x1, cy * outer_r1, z_center + sz * outer_r1)))
        inner_0.append(bm.verts.new((x0 + 0.002, cy * inner_r, z_center + sz * inner_r)))
        inner_1.append(bm.verts.new((x1, cy * (inner_r + 0.0018), z_center + sz * (inner_r + 0.0018))))

    outer_faces = []
    inner_faces = []
    for k in range(segments):
        kn = (k + 1) % segments
        f_out = bm.faces.new((outer_0[k], outer_1[k], outer_1[kn], outer_0[kn]))
        f_out.smooth = True
        outer_faces.append(f_out)

        f_lip = bm.faces.new((outer_1[k], inner_1[k], inner_1[kn], outer_1[kn]))
        f_lip.smooth = False
        outer_faces.append(f_lip)

        f_back = bm.faces.new((inner_0[k], outer_0[k], outer_0[kn], inner_0[kn]))
        f_back.smooth = False
        outer_faces.append(f_back)

        f_in = bm.faces.new((inner_1[k], inner_0[k], inner_0[kn], inner_1[kn]))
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


def _add_lofted_grip(
    bm: bmesh.types.BMesh,
    stations: list[tuple[float, float, float, float]],
    segments: int,
    color: tuple[float, float, float, float],
) -> list[bmesh.types.BMFace]:
    """Loft ergonomic handle stations: (z, center_x, rx, ry)."""
    rings: list[list[bmesh.types.BMVert]] = []
    for z, cx, rx, ry in stations:
        ring = []
        for k in range(segments):
            th = 2.0 * math.pi * k / float(segments)
            x = cx + rx * math.cos(th)
            y = ry * math.sin(th)
            ring.append(bm.verts.new((x, y, z)))
        rings.append(ring)

    faces: list[bmesh.types.BMFace] = []
    f_bot = bm.faces.new(list(reversed(rings[0])))
    f_bot.smooth = False
    faces.append(f_bot)
    f_top = bm.faces.new(rings[-1])
    f_top.smooth = False
    faces.append(f_top)

    for i in range(len(rings) - 1):
        r0, r1 = rings[i], rings[i + 1]
        for k in range(segments):
            kn = (k + 1) % segments
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            f.smooth = True
            faces.append(f)

    _apply_face_color(bm, faces, color, mat_idx=0)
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
    barrel_z = 0.042

    # 1. Ergonomic angled pistol grip centered around hand grip (0, 0, 0)
    grip_stations = [
        (-0.075, -0.022, 0.018, 0.015),
        (-0.055, -0.014, 0.017, 0.014),
        (-0.025, -0.006, 0.017, 0.014),
        (0.000, 0.000, 0.0175, 0.0145),
        (0.022, 0.007, 0.0185, 0.015),
    ]
    _add_lofted_grip(bm, grip_stations, segments=16, color=COL_CHARCOAL)

    # Rubberized grip ribs
    for rz, rx_c in ((-0.042, -0.010), (-0.020, -0.004), (0.002, 0.001)):
        _add_lofted_grip(
            bm,
            [(rz - 0.005, rx_c - 0.001, 0.0182, 0.0152), (rz + 0.005, rx_c + 0.001, 0.0182, 0.0152)],
            segments=16,
            color=COL_GRIP_DARK,
        )

    # Brushed steel pommel cap & base lug
    _add_lofted_grip(
        bm,
        [(-0.082, -0.025, 0.021, 0.017), (-0.073, -0.021, 0.020, 0.0165)],
        segments=16,
        color=COL_STEEL,
    )

    # 2. Lower receiver spine connecting grip to barrel
    _add_box_part(bm, (0.004, 0.0, 0.024), (0.072, 0.032, 0.022), COL_CHARCOAL)
    _add_box_part(bm, (0.032, 0.0, 0.012), (0.020, 0.009, 0.016), COL_ORANGE, tilt_y_rad=0.25)

    # 3. Chamfered brushed-steel rear end cap & LED housing
    _add_x_cylinder(bm, -0.064, -0.055, barrel_z, 0.0175, 0.0215, 20, COL_STEEL)
    _add_x_cylinder(bm, -0.067, -0.064, barrel_z + 0.008, 0.0045, 0.0045, 12, COL_ORANGE)

    # 4. Main anodized charcoal barrel chassis (rear & mid sections)
    _add_x_cylinder(bm, -0.055, 0.064, barrel_z, 0.0220, 0.0220, 24, COL_CHARCOAL)

    # Machined heatsink collar flutes (X in 0.064..0.114)
    _add_x_cylinder(bm, 0.064, 0.115, barrel_z, 0.0195, 0.0195, 20, COL_CHARCOAL)
    for fx in (0.069, 0.079, 0.089, 0.099, 0.109):
        _add_x_cylinder(bm, fx, fx + 0.0045, barrel_z, 0.0228, 0.0228, 24, COL_STEEL)

    # 5. Stepped FICSIT orange accent collar ring (X in 0.115..0.145)
    _add_x_cylinder(bm, 0.115, 0.119, barrel_z, 0.0220, 0.0245, 24, COL_ORANGE)
    _add_x_cylinder(bm, 0.119, 0.141, barrel_z, 0.0245, 0.0245, 24, COL_ORANGE)
    _add_x_cylinder(bm, 0.141, 0.145, barrel_z, 0.0245, 0.0220, 24, COL_ORANGE)

    # 6. Front anodized barrel sleeve (X in 0.145..0.180)
    _add_x_cylinder(bm, 0.145, 0.180, barrel_z, 0.0220, 0.0220, 24, COL_CHARCOAL)

    # 7. Brushed steel emitter crown & open aperture ring (X in 0.180..0.198)
    _add_x_cylinder(bm, 0.180, 0.184, barrel_z, 0.0220, 0.0242, 24, COL_STEEL)
    _add_x_hollow_bezel(bm, 0.184, 0.198, barrel_z, 0.0242, 0.0208, 0.0150, 24, COL_STEEL, COL_GRIP_DARK)

    # 8. Top optic sighting rail
    _add_box_part(bm, (0.022, 0.0, barrel_z + 0.024), (0.130, 0.013, 0.010), COL_STEEL)
    _add_box_part(bm, (0.010, 0.0, barrel_z + 0.030), (0.095, 0.009, 0.005), COL_CHARCOAL)

    # 9. Left-side thumb switch housing + bright orange rocker actuator
    _add_box_part(bm, (0.026, -0.022, barrel_z - 0.003), (0.042, 0.009, 0.014), COL_GRIP_DARK)
    _add_box_part(bm, (0.026, -0.026, barrel_z - 0.003), (0.022, 0.005, 0.008), COL_ORANGE)

    # 10. Recessed circular emitter lens disc (Material Slot 1: M_LaserPointerLens)
    _add_x_cylinder(
        bm,
        0.186,
        0.1955,
        barrel_z,
        0.0149,
        0.0149,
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

    # 3-point studio lighting
    lights = [
        ("KeyLight", (0.45, -0.55, 0.50), 22.0, 0.45, (1.0, 0.96, 0.90)),
        ("FillLight", (-0.50, -0.35, 0.25), 11.0, 0.65, (0.80, 0.89, 1.0)),
        ("RimLight", (-0.20, 0.60, 0.40), 18.0, 0.40, (1.0, 0.86, 0.72)),
    ]
    target = Vector((0.055, 0.0, 0.005))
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
    cam_obj.location = Vector((0.44, -0.38, 0.13))
    _point_at(cam_obj, target)
    roll = cam_obj.rotation_euler.to_matrix() @ Euler((0.0, 0.0, math.radians(10.0)), "XYZ").to_matrix()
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
    socket_empty.location = (0.200, 0.0, 0.042)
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
