"""
Headless Unreal Editor Python generator for /LaserPointer/VFX/M_LaserBeam and M_LaserDot.

Run via:
  UnrealEditor-Cmd <FactoryGame.uproject> -run=pythonscript -script=tools/generate_vfx_assets.py -unattended -nop4 -nosplash -NullRHI
"""

from __future__ import annotations

import unreal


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
    if mat is None:
        raise RuntimeError(f"Failed to load or create material {full_path}")
    return mat


def _make_const(mat: unreal.Material, value: float, x: int, y: int) -> unreal.MaterialExpression:
    mel = unreal.MaterialEditingLibrary
    node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", float(value))
    return node


def _wire(mat_name: str, src: unreal.MaterialExpression, src_pin: str, dst: unreal.MaterialExpression, dst_pin: str) -> None:
    if not unreal.MaterialEditingLibrary.connect_material_expressions(src, src_pin, dst, dst_pin):
        raise RuntimeError(f"[{mat_name}] Failed to connect {src.get_name()}.{src_pin!r} -> {dst.get_name()}.{dst_pin!r}")


def _wire_prop(mat_name: str, src: unreal.MaterialExpression, src_pin: str, prop: unreal.MaterialProperty) -> None:
    if not unreal.MaterialEditingLibrary.connect_material_property(src, src_pin, prop):
        raise RuntimeError(f"[{mat_name}] Failed to connect {src.get_name()}.{src_pin!r} -> {prop}")


def _build_beam_or_dot_material(
    asset_name: str,
    is_ribbon: bool,
    core_power: float,
    core_mult: float,
    halo_power: float,
    halo_mult: float,
) -> None:
    mel = unreal.MaterialEditingLibrary
    dest_folder = "/LaserPointer/VFX"
    mat = _load_or_create_material(dest_folder, asset_name)
    mel.delete_all_material_expressions(mat)

    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_niagara_ribbons", bool(is_ribbon))
    mat.set_editor_property("used_with_niagara_sprites", bool(not is_ribbon))

    tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1100, -100)

    if is_ribbon:
        # Beam radial profile from V coordinate: 1 - abs(G * 2 - 1)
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
        # Circular dot radial profile from UV center (0.5, 0.5): 1 - saturate(distance(UV, 0.5) * 2)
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

    # Hot white core
    pow_core = mel.create_material_expression(mat, unreal.MaterialExpressionPower, 40, -240)
    _wire(asset_name, radial, "", pow_core, "Base")
    _wire(asset_name, _make_const(mat, core_power, -140, -280), "", pow_core, "Exp")

    white = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, 40, -400)
    white.set_editor_property("constant", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))

    core_tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 240, -300)
    _wire(asset_name, pow_core, "", core_tint, "A")
    _wire(asset_name, white, "", core_tint, "B")

    core = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 420, -260)
    _wire(asset_name, core_tint, "", core, "A")
    _wire(asset_name, _make_const(mat, core_mult, 240, -160), "", core, "B")

    # Colored halo driven by ParticleColor
    pow_halo = mel.create_material_expression(mat, unreal.MaterialExpressionPower, 40, 60)
    _wire(asset_name, radial, "", pow_halo, "Base")
    _wire(asset_name, _make_const(mat, halo_power, -140, 120), "", pow_halo, "Exp")

    pcolor = mel.create_material_expression(mat, unreal.MaterialExpressionParticleColor, 40, 220)

    halo_tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 240, 80)
    _wire(asset_name, pow_halo, "", halo_tint, "A")
    _wire(asset_name, pcolor, "RGB", halo_tint, "B")

    halo = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 420, 100)
    _wire(asset_name, halo_tint, "", halo, "A")
    _wire(asset_name, _make_const(mat, halo_mult, 240, 220), "", halo, "B")

    emissive_raw = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, 620, -80)
    _wire(asset_name, core, "", emissive_raw, "A")
    _wire(asset_name, halo, "", emissive_raw, "B")

    emissive = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 800, -40)
    _wire(asset_name, emissive_raw, "", emissive, "A")
    _wire(asset_name, pcolor, "A", emissive, "B")

    opacity = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 420, 320)
    _wire(asset_name, pow_halo, "", opacity, "A")
    _wire(asset_name, pcolor, "A", opacity, "B")

    _wire_prop(asset_name, emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _wire_prop(asset_name, opacity, "", unreal.MaterialProperty.MP_OPACITY)

    mel.layout_material_expressions(mat)
    mel.recompile_material(mat)
    if not unreal.EditorAssetLibrary.save_loaded_asset(mat):
        raise RuntimeError(f"Failed to save material {dest_folder}/{asset_name}")
    unreal.log(f"[LaserPointer] Generated and saved {dest_folder}/{asset_name}")


def main() -> None:
    _build_beam_or_dot_material(
        asset_name="M_LaserBeam",
        is_ribbon=True,
        core_power=8.0,
        core_mult=15.0,
        halo_power=2.0,
        halo_mult=6.0,
    )
    _build_beam_or_dot_material(
        asset_name="M_LaserDot",
        is_ribbon=False,
        core_power=4.5,
        core_mult=18.0,
        halo_power=1.8,
        halo_mult=9.0,
    )


if __name__ == "__main__":
    main()
