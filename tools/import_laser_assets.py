#!/usr/bin/env python3
"""
Headless Unreal Editor 5.6.1-CSS importer for LaserPointer v2.0.0 assets.

Generates & validates all 13 runtime assets in /LaserPointer/:
  - /LaserPointer/VFX/M_LaserBeam
  - /LaserPointer/VFX/M_LaserDot
  - /LaserPointer/Equipment/M_LaserPointerBody
  - /LaserPointer/Equipment/M_LaserPointerLens
  - /LaserPointer/Equipment/SM_LaserPointer (+ socket "Muzzle")
  - /LaserPointer/VFX/SM_LaserBeam
  - /LaserPointer/VFX/SM_LaserDot
  - /LaserPointer/UI/T_Icon_LaserPointer_256
  - /LaserPointer/UI/T_Icon_LaserPointer_512
  - /LaserPointer/Audio/SW_LaserToggleOn
  - /LaserPointer/Audio/SW_LaserToggleOff
  - /LaserPointer/Input/IA_LaserPointer_Toggle
  - /LaserPointer/Input/MC_LaserPointer

Run via:
  UnrealEditor-Cmd <FactoryGame.uproject> -run=pythonscript -script=tools/import_laser_assets.py -unattended -nop4 -nosplash -NullRHI -NoSound
"""

from __future__ import annotations

from pathlib import Path
from typing import Any

import unreal

REPO_ROOT = Path(__file__).resolve().parent.parent
ASSETS_SRC = REPO_ROOT / "build" / "assets"


def _log_info(msg: str) -> None:
    unreal.log(msg)
    print(msg, flush=True)


def _load_or_create_material(package_path: str, asset_name: str) -> unreal.Material:
    full_path = f"{package_path}/{asset_name}.{asset_name}"
    mat = unreal.load_asset(full_path)
    if mat is None:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            asset_name=asset_name,
            package_path=package_path,
            asset_class=unreal.Material,
            factory=unreal.MaterialFactoryNew(),
        )
    if not isinstance(mat, unreal.Material):
        raise RuntimeError(f"Failed to load or create material {full_path}")
    return mat


def _clear_niagara_usage_flags(mat: unreal.Material) -> None:
    mat.set_editor_property("used_with_niagara_sprites", False)
    mat.set_editor_property("used_with_niagara_ribbons", False)
    mat.set_editor_property("used_with_niagara_mesh_particles", False)


def _make_const(mat: unreal.Material, value: float, x: int, y: int) -> unreal.MaterialExpression:
    node = unreal.MaterialEditingLibrary.create_material_expression(
        mat, unreal.MaterialExpressionConstant, x, y
    )
    node.set_editor_property("r", float(value))
    return node


def _make_const3(
    mat: unreal.Material, r: float, g: float, b: float, x: int, y: int
) -> unreal.MaterialExpression:
    node = unreal.MaterialEditingLibrary.create_material_expression(
        mat, unreal.MaterialExpressionConstant3Vector, x, y
    )
    node.set_editor_property("constant", unreal.LinearColor(float(r), float(g), float(b), 1.0))
    return node


def _make_scalar_param(
    mat: unreal.Material, name: str, default_val: float, x: int, y: int
) -> unreal.MaterialExpression:
    node = unreal.MaterialEditingLibrary.create_material_expression(
        mat, unreal.MaterialExpressionScalarParameter, x, y
    )
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", float(default_val))
    return node


def _make_vector_param(
    mat: unreal.Material,
    name: str,
    rgba: tuple[float, float, float, float],
    x: int,
    y: int,
) -> unreal.MaterialExpression:
    node = unreal.MaterialEditingLibrary.create_material_expression(
        mat, unreal.MaterialExpressionVectorParameter, x, y
    )
    node.set_editor_property("parameter_name", name)
    node.set_editor_property(
        "default_value",
        unreal.LinearColor(float(rgba[0]), float(rgba[1]), float(rgba[2]), float(rgba[3])),
    )
    return node


def _wire(
    mat_name: str,
    src: unreal.MaterialExpression,
    src_pin: str,
    dst: unreal.MaterialExpression,
    dst_pin: str,
) -> None:
    if not unreal.MaterialEditingLibrary.connect_material_expressions(src, src_pin, dst, dst_pin):
        raise RuntimeError(
            f"[{mat_name}] Failed to connect {src.get_name()}.{src_pin!r} -> {dst.get_name()}.{dst_pin!r}"
        )


def _wire_prop(
    mat_name: str,
    src: unreal.MaterialExpression,
    src_pin: str,
    prop: unreal.MaterialProperty,
) -> None:
    if not unreal.MaterialEditingLibrary.connect_material_property(src, src_pin, prop):
        raise RuntimeError(f"[{mat_name}] Failed to connect {src.get_name()}.{src_pin!r} -> {prop}")


def _finalize_material(mat: unreal.Material, asset_path: str) -> unreal.Material:
    mel = unreal.MaterialEditingLibrary
    mel.layout_material_expressions(mat)
    mel.recompile_material(mat)
    if not unreal.EditorAssetLibrary.save_loaded_asset(mat):
        raise RuntimeError(f"Failed to save material {asset_path}")
    unreal.log(f"[LaserPointer] Built & saved material {asset_path}")
    return mat


def _build_vfx_material(
    asset_name: str,
    is_beam: bool,
    core_power: float,
    core_mult: float,
    halo_power: float,
    halo_mult: float,
) -> unreal.Material:
    mel = unreal.MaterialEditingLibrary
    dest_folder = "/LaserPointer/VFX"
    mat = _load_or_create_material(dest_folder, asset_name)
    mel.delete_all_material_expressions(mat)

    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    _clear_niagara_usage_flags(mat)

    tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1100, -100)

    if is_beam:
        mask_g = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -900, -100)
        mask_g.set_editor_property("r", False)
        mask_g.set_editor_property("g", True)
        mask_g.set_editor_property("b", False)
        mask_g.set_editor_property("a", False)
        _wire(asset_name, tc, "", mask_g, "")

        mul2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -740, -100)
        _wire(asset_name, mask_g, "", mul2, "A")
        _wire(asset_name, _make_const(mat, 2.0, -900, 20), "", mul2, "B")

        sub1 = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -580, -100)
        _wire(asset_name, mul2, "", sub1, "A")
        _wire(asset_name, _make_const(mat, 1.0, -740, 20), "", sub1, "B")

        abs_node = mel.create_material_expression(mat, unreal.MaterialExpressionAbs, -430, -100)
        _wire(asset_name, sub1, "", abs_node, "")

        one_minus = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -280, -100)
        _wire(asset_name, abs_node, "", one_minus, "")
        radial = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -140, -100)
        _wire(asset_name, one_minus, "", radial, "")
    else:
        center = mel.create_material_expression(mat, unreal.MaterialExpressionConstant2Vector, -1100, 40)
        center.set_editor_property("r", 0.5)
        center.set_editor_property("g", 0.5)

        dist = mel.create_material_expression(mat, unreal.MaterialExpressionDistance, -880, -40)
        _wire(asset_name, tc, "", dist, "A")
        _wire(asset_name, center, "", dist, "B")

        mul2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, -40)
        _wire(asset_name, dist, "", mul2, "A")
        _wire(asset_name, _make_const(mat, 2.0, -880, 100), "", mul2, "B")

        clamped_d = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -540, -40)
        _wire(asset_name, mul2, "", clamped_d, "")

        one_minus = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -380, -40)
        _wire(asset_name, clamped_d, "", one_minus, "")
        radial = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -220, -40)
        _wire(asset_name, one_minus, "", radial, "")

    pow_core = mel.create_material_expression(mat, unreal.MaterialExpressionPower, 40, -240)
    _wire(asset_name, radial, "", pow_core, "Base")
    _wire(asset_name, _make_const(mat, core_power, -140, -280), "", pow_core, "Exp")

    core = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 320, -240)
    _wire(asset_name, pow_core, "", core, "A")
    _wire(asset_name, _make_const(mat, core_mult, 140, -160), "", core, "B")

    pow_halo = mel.create_material_expression(mat, unreal.MaterialExpressionPower, 40, 60)
    _wire(asset_name, radial, "", pow_halo, "Base")
    _wire(asset_name, _make_const(mat, halo_power, -140, 120), "", pow_halo, "Exp")

    beam_color = _make_vector_param(mat, "BeamColor", (0.98, 0.32, 0.02, 1.0), 40, 240)

    halo_tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 240, 80)
    _wire(asset_name, pow_halo, "", halo_tint, "A")
    _wire(asset_name, beam_color, "", halo_tint, "B")

    halo = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 420, 100)
    _wire(asset_name, halo_tint, "", halo, "A")
    _wire(asset_name, _make_const(mat, halo_mult, 240, 220), "", halo, "B")

    emissive_raw = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, 620, -80)
    _wire(asset_name, core, "", emissive_raw, "A")
    _wire(asset_name, halo, "", emissive_raw, "B")

    emissive = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 800, -40)
    _wire(asset_name, emissive_raw, "", emissive, "A")
    _wire(asset_name, beam_color, "A", emissive, "B")

    _wire_prop(asset_name, emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return _finalize_material(mat, f"{dest_folder}/{asset_name}")


def _build_pointer_body_material() -> unreal.Material:
    mel = unreal.MaterialEditingLibrary
    name = "M_LaserPointerBody"
    dest = "/LaserPointer/Equipment"
    mat = _load_or_create_material(dest, name)
    mel.delete_all_material_expressions(mat)

    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)
    _clear_niagara_usage_flags(mat)

    vcol = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -260, -80)
    _wire_prop(name, vcol, "", unreal.MaterialProperty.MP_BASE_COLOR)
    _wire_prop(name, _make_const(mat, 0.72, -220, 80), "", unreal.MaterialProperty.MP_METALLIC)
    _wire_prop(name, _make_const(mat, 0.34, -220, 180), "", unreal.MaterialProperty.MP_ROUGHNESS)
    return _finalize_material(mat, f"{dest}/{name}")


def _build_pointer_lens_material() -> unreal.Material:
    mel = unreal.MaterialEditingLibrary
    name = "M_LaserPointerLens"
    dest = "/LaserPointer/Equipment"
    mat = _load_or_create_material(dest, name)
    mel.delete_all_material_expressions(mat)

    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)
    _clear_niagara_usage_flags(mat)

    base_col = _make_const3(mat, 0.02, 0.02, 0.025, -260, -140)
    lens_col = _make_vector_param(mat, "LensColor", (0.98, 0.32, 0.02, 1.0), -340, 140)
    lens_emissive = _make_scalar_param(mat, "LensEmissive", 0.0, -340, 320)

    mul_em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -80, 220)
    _wire(name, lens_col, "", mul_em, "A")
    _wire(name, lens_emissive, "", mul_em, "B")

    _wire_prop(name, base_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    _wire_prop(name, _make_const(mat, 0.15, -260, -20), "", unreal.MaterialProperty.MP_METALLIC)
    _wire_prop(name, _make_const(mat, 0.08, -260, 60), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _wire_prop(name, mul_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return _finalize_material(mat, f"{dest}/{name}")


def _import_static_mesh(
    fbx_path: Path,
    dest_folder: str,
    asset_name: str,
    slot_materials: dict[str, unreal.Material],
) -> unreal.StaticMesh:
    if not fbx_path.exists():
        raise FileNotFoundError(f"Missing FBX file: {fbx_path}")

    target_asset_path = f"{dest_folder}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(target_asset_path):
        unreal.EditorAssetLibrary.delete_asset(target_asset_path)

    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    options.set_editor_property("auto_compute_lod_distances", False)

    sm_data = options.get_editor_property("static_mesh_import_data")
    sm_data.set_editor_property("import_mesh_lods", False)
    sm_data.set_editor_property("static_mesh_lod_group", "None")
    sm_data.set_editor_property("combine_meshes", True)
    sm_data.set_editor_property("auto_generate_collision", False)
    sm_data.set_editor_property("one_convex_hull_per_ucx", True)
    sm_data.set_editor_property("generate_lightmap_u_vs", False)
    sm_data.set_editor_property("convert_scene_unit", False)
    sm_data.set_editor_property("import_uniform_scale", 1.0)
    sm_data.set_editor_property("remove_degenerates", True)
    sm_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)

    task = unreal.AssetImportTask()
    task.filename = str(fbx_path)
    task.destination_path = dest_folder
    task.destination_name = asset_name
    task.replace_existing = True
    task.replace_existing_settings = True
    task.automated = True
    task.save = False
    task.options = options

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = unreal.EditorAssetLibrary.load_asset(target_asset_path)
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError(f"Failed to import StaticMesh {target_asset_path}")

    static_materials = mesh.get_editor_property("static_materials")
    for idx, slot in enumerate(static_materials):
        slot_name = str(slot.material_slot_name)
        if slot_name not in slot_materials:
            raise RuntimeError(
                f"Unexpected material slot '{slot_name}' on {asset_name}; expected {list(slot_materials.keys())}"
            )
        mesh.set_material(idx, slot_materials[slot_name])

    mesh.set_editor_property("light_map_coordinate_index", 1)
    mesh.set_editor_property("light_map_resolution", 64)

    if not unreal.EditorAssetLibrary.save_loaded_asset(mesh):
        raise RuntimeError(f"Failed to save StaticMesh {target_asset_path}")
    return mesh


def _validate_and_finalize_meshes(materials: dict[str, unreal.Material]) -> None:
    # 1. SM_LaserPointer
    pointer_mesh = _import_static_mesh(
        ASSETS_SRC / "SM_LaserPointer.fbx",
        "/LaserPointer/Equipment",
        "SM_LaserPointer",
        {
            "M_LaserPointerBody": materials["M_LaserPointerBody"],
            "M_LaserPointerLens": materials["M_LaserPointerLens"],
        },
    )
    slots = [str(s.material_slot_name) for s in pointer_mesh.get_editor_property("static_materials")]
    if slots != ["M_LaserPointerBody", "M_LaserPointerLens"]:
        raise RuntimeError(
            f"SM_LaserPointer material slot order mismatch: got {slots}, expected ['M_LaserPointerBody', 'M_LaserPointerLens']"
        )
    muzzle_sock = pointer_mesh.find_socket("Muzzle")
    if muzzle_sock is None:
        raise RuntimeError("SM_LaserPointer missing FBX-imported socket 'Muzzle' from SOCKET_Muzzle")
    muzzle_sock.set_editor_property("relative_scale", unreal.Vector(1.0, 1.0, 1.0))
    muzzle_loc = muzzle_sock.get_editor_property("relative_location")
    ptr_bbox = pointer_mesh.get_bounding_box()
    unreal.EditorAssetLibrary.save_loaded_asset(pointer_mesh)
    _log_info(
        f"[LaserPointer] SM_LaserPointer OK: BBox=({ptr_bbox.min.x:.2f},{ptr_bbox.min.y:.2f},{ptr_bbox.min.z:.2f})"
        f"..({ptr_bbox.max.x:.2f},{ptr_bbox.max.y:.2f},{ptr_bbox.max.z:.2f}), "
        f"Muzzle=({muzzle_loc.x:.2f},{muzzle_loc.y:.2f},{muzzle_loc.z:.2f})"
    )

    # 2. SM_LaserBeam
    beam_mesh = _import_static_mesh(
        ASSETS_SRC / "SM_LaserBeam.fbx",
        "/LaserPointer/VFX",
        "SM_LaserBeam",
        {"M_LaserBeam": materials["M_LaserBeam"]},
    )
    beam_bbox = beam_mesh.get_bounding_box()
    beam_lods = beam_mesh.get_num_lods()
    beam_tris = beam_mesh.get_num_triangles(0)
    _log_info(
        f"[LaserPointer] SM_LaserBeam: BBox=({beam_bbox.min.x:.3f},{beam_bbox.min.y:.3f},{beam_bbox.min.z:.3f})"
        f"..({beam_bbox.max.x:.3f},{beam_bbox.max.y:.3f},{beam_bbox.max.z:.3f}), LODs={beam_lods}, Tris={beam_tris}"
    )
    if (
        abs(beam_bbox.min.x) >= 0.05
        or abs(beam_bbox.max.x - 1.0) >= 0.05
        or abs(beam_bbox.min.y + 0.5) >= 0.05
        or abs(beam_bbox.max.y - 0.5) >= 0.05
        or abs(beam_bbox.min.z + 0.5) >= 0.05
        or abs(beam_bbox.max.z - 0.5) >= 0.05
        or beam_lods != 1
        or beam_tris < 6
    ):
        raise RuntimeError(
            f"SM_LaserBeam bounds/LOD assertion failed! BBox min={beam_bbox.min} max={beam_bbox.max}, LODs={beam_lods}, Tris={beam_tris}"
        )

    # 3. SM_LaserDot
    dot_mesh = _import_static_mesh(
        ASSETS_SRC / "SM_LaserDot.fbx",
        "/LaserPointer/VFX",
        "SM_LaserDot",
        {"M_LaserDot": materials["M_LaserDot"]},
    )
    dot_bbox = dot_mesh.get_bounding_box()
    dot_lods = dot_mesh.get_num_lods()
    dot_tris = dot_mesh.get_num_triangles(0)
    _log_info(
        f"[LaserPointer] SM_LaserDot: BBox=({dot_bbox.min.x:.3f},{dot_bbox.min.y:.3f},{dot_bbox.min.z:.3f})"
        f"..({dot_bbox.max.x:.3f},{dot_bbox.max.y:.3f},{dot_bbox.max.z:.3f}), LODs={dot_lods}, Tris={dot_tris}"
    )
    if (
        abs(dot_bbox.min.x) >= 0.05
        or abs(dot_bbox.max.x) >= 0.05
        or abs(dot_bbox.min.y + 0.5) >= 0.05
        or abs(dot_bbox.max.y - 0.5) >= 0.05
        or abs(dot_bbox.min.z + 0.5) >= 0.05
        or abs(dot_bbox.max.z - 0.5) >= 0.05
        or dot_lods != 1
        or dot_tris != 2
    ):
        raise RuntimeError(
            f"SM_LaserDot bounds/LOD assertion failed! BBox min={dot_bbox.min} max={dot_bbox.max}, LODs={dot_lods}, Tris={dot_tris}"
        )


def _import_ui_icon(png_name: str, asset_name: str) -> None:
    src = ASSETS_SRC / png_name
    if not src.exists():
        raise FileNotFoundError(f"Missing icon PNG: {src}")

    dest_folder = "/LaserPointer/UI"
    target_path = f"{dest_folder}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(target_path):
        unreal.EditorAssetLibrary.delete_asset(target_path)

    task = unreal.AssetImportTask()
    task.filename = str(src)
    task.destination_path = dest_folder
    task.destination_name = asset_name
    task.replace_existing = True
    task.replace_existing_settings = True
    task.automated = True
    task.save = False

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = unreal.EditorAssetLibrary.load_asset(target_path)
    if not isinstance(tex, unreal.Texture2D):
        raise RuntimeError(f"Failed to import Texture2D {target_path}")

    tex.set_editor_property("srgb", True)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)

    if not unreal.EditorAssetLibrary.save_loaded_asset(tex):
        raise RuntimeError(f"Failed to save Texture2D {target_path}")
    _log_info(f"[LaserPointer] Imported UI Icon {target_path}")


def _import_sound_wave(wav_name: str, asset_name: str) -> None:
    src = ASSETS_SRC / wav_name
    if not src.exists():
        raise FileNotFoundError(f"Missing WAV file: {src}")

    dest_folder = "/LaserPointer/Audio"
    target_path = f"{dest_folder}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(target_path):
        unreal.EditorAssetLibrary.delete_asset(target_path)

    task = unreal.AssetImportTask()
    task.filename = str(src)
    task.destination_path = dest_folder
    task.destination_name = asset_name
    task.replace_existing = True
    task.replace_existing_settings = True
    task.automated = True
    task.save = False

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sw = unreal.EditorAssetLibrary.load_asset(target_path)
    if not isinstance(sw, unreal.SoundWave):
        raise RuntimeError(f"Failed to import SoundWave {target_path}")

    duration = float(sw.get_editor_property("duration"))
    if duration <= 0.0:
        raise RuntimeError(f"SoundWave {target_path} has non-positive duration: {duration}")

    sw.set_editor_property("looping", False)
    sw.set_editor_property("sound_group", unreal.SoundGroup.SOUNDGROUP_EFFECTS)
    if not unreal.EditorAssetLibrary.save_loaded_asset(sw):
        raise RuntimeError(f"Failed to save SoundWave {target_path}")
    _log_info(f"[LaserPointer] Imported SoundWave {target_path} (duration={duration:.3f}s)")


def _build_enhanced_input_assets() -> None:
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    dest = "/LaserPointer/Input"
    ia_path = f"{dest}/IA_LaserPointer_Toggle"
    mc_path = f"{dest}/MC_LaserPointer"

    for p in (mc_path, ia_path):
        if unreal.EditorAssetLibrary.does_asset_exist(p):
            unreal.EditorAssetLibrary.delete_asset(p)

    ia_factory = unreal.DataAssetFactory()
    ia_factory.set_editor_property("data_asset_class", unreal.InputAction)
    ia = asset_tools.create_asset(
        asset_name="IA_LaserPointer_Toggle",
        package_path=dest,
        asset_class=unreal.InputAction,
        factory=ia_factory,
    )
    if not isinstance(ia, unreal.InputAction):
        raise RuntimeError("Failed to create UInputAction /LaserPointer/Input/IA_LaserPointer_Toggle")

    ia.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)

    pmks = unreal.PlayerMappableKeySettings(outer=ia)
    pmks.set_editor_property("is_player_mappable", True)
    pmks.set_editor_property("name", unreal.Name("LaserPointer_Toggle"))
    pmks.set_editor_property("display_name", unreal.Text("Toggle Laser Pointer"))
    pmks.set_editor_property("display_category", unreal.Text("Laser Pointer"))
    ia.set_editor_property("player_mappable_key_settings", pmks)

    if ia.get_editor_property("player_mappable_key_settings") is None:
        raise RuntimeError("IA_LaserPointer_Toggle player_mappable_key_settings is None after assignment")
    if not unreal.EditorAssetLibrary.save_loaded_asset(ia):
        raise RuntimeError(f"Failed to save {ia_path}")

    mc_factory = unreal.DataAssetFactory()
    mc_factory.set_editor_property("data_asset_class", unreal.FGInputMappingContext)
    mc = asset_tools.create_asset(
        asset_name="MC_LaserPointer",
        package_path=dest,
        asset_class=unreal.FGInputMappingContext,
        factory=mc_factory,
    )
    if not isinstance(mc, unreal.FGInputMappingContext):
        raise RuntimeError("Failed to create UFGInputMappingContext /LaserPointer/Input/MC_LaserPointer")

    mc.set_editor_property("m_display_name", unreal.Text("Laser Pointer"))
    mc.set_editor_property("m_menu_priority", 250.0)

    key_l = unreal.Key()
    key_l.import_text("L")
    mc.map_key(ia, key_l)

    mappings = mc.get_editor_property("mappings")
    if len(mappings) != 1:
        raise RuntimeError(f"MC_LaserPointer expected 1 mapping, got {len(mappings)}")
    mapped = mappings[0]
    mapped_action = mapped.get_editor_property("action")
    mapped_key = mapped.get_editor_property("key")
    key_name = str(mapped_key.get_editor_property("key_name"))
    if mapped_action != ia or key_name != "L":
        raise RuntimeError(
            f"MC_LaserPointer mapping validation failed: action={mapped_action}, key={key_name!r}"
        )

    if not unreal.EditorAssetLibrary.save_loaded_asset(mc):
        raise RuntimeError(f"Failed to save {mc_path}")
    _log_info(f"[LaserPointer] Created & validated Input assets: {ia_path}, {mc_path} (Key={key_name})")


def _log_hand_socket_reference() -> None:
    try:
        sk_mesh = unreal.load_asset(
            "/Game/FactoryGame/Character/Player/Mesh/SK_Pioneer_1P_01.SK_Pioneer_1P_01"
        )
        if sk_mesh is None:
            return
        sock = sk_mesh.find_socket("hand_rSocket")
        if sock is not None:
            loc = sock.get_editor_property("relative_location")
            rot = sock.get_editor_property("relative_rotation")
            _log_info(
                f"[LaserPointer] Reference SK_Pioneer_1P_01.hand_rSocket: loc=({loc.x:.2f},{loc.y:.2f},{loc.z:.2f}), "
                f"rot=(P={rot.pitch:.2f},Y={rot.yaw:.2f},R={rot.roll:.2f})"
            )
    except Exception as exc:
        unreal.log_warning(f"[LaserPointer] Optional socket check skipped: {exc}")


def main() -> None:
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/LaserPointer"], True)

    m_beam = _build_vfx_material(
        "M_LaserBeam",
        is_beam=True,
        core_power=8.0,
        core_mult=14.0,
        halo_power=2.0,
        halo_mult=6.0,
    )
    m_dot = _build_vfx_material(
        "M_LaserDot",
        is_beam=False,
        core_power=4.5,
        core_mult=18.0,
        halo_power=1.8,
        halo_mult=9.0,
    )
    m_body = _build_pointer_body_material()
    m_lens = _build_pointer_lens_material()

    materials: dict[str, unreal.Material] = {
        "M_LaserBeam": m_beam,
        "M_LaserDot": m_dot,
        "M_LaserPointerBody": m_body,
        "M_LaserPointerLens": m_lens,
    }

    _validate_and_finalize_meshes(materials)
    _import_ui_icon("T_Icon_LaserPointer_256.png", "T_Icon_LaserPointer_256")
    _import_ui_icon("T_Icon_LaserPointer_512.png", "T_Icon_LaserPointer_512")
    _import_sound_wave("SW_LaserToggleOn.wav", "SW_LaserToggleOn")
    _import_sound_wave("SW_LaserToggleOff.wav", "SW_LaserToggleOff")
    _build_enhanced_input_assets()
    _log_hand_socket_reference()

    unreal.EditorAssetLibrary.save_directory("/LaserPointer", only_if_is_dirty=False, recursive=True)
    _log_info("[LaserPointer] All 13 v2.0.0 runtime assets built, validated, and saved cleanly.")


if __name__ == "__main__":
    main()
