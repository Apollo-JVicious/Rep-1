r"""Idempotent High-Fidelity UE 5.8 World, Texture, Material & Map Builder for Crimson Zero.

Run headless via UnrealEditor-Cmd.exe (in Wave 2, after Texture Artist & Core C++ finish):
  UnrealEditor-Cmd.exe CrimsonZero.uproject -run=pythonscript -script="Tools/build_playable_worlds_ue5.py" -nop4 -unattended -nosplash
"""
from __future__ import annotations

import math
import random
import sys
from pathlib import Path

import unreal

PROJECT_ROOT = Path(__file__).resolve().parent.parent
TOOLS_DIR = PROJECT_ROOT / "Tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


def _ensure_dir(pkg_dir: str) -> None:
    if not EAL.does_directory_exist(pkg_dir):
        EAL.make_directory(pkg_dir)


def _rot(pitch: float = 0.0, yaw: float = 0.0, roll: float = 0.0) -> unreal.Rotator:
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


# ==============================================================================
# 1. TEXTURE & MESH IMPORTERS
# ==============================================================================

def import_all_textures() -> dict[str, unreal.Texture2D]:
    tex_dir = PROJECT_ROOT / "Content" / "Textures" / "World"
    dest_pkg = "/Game/Textures/World"
    _ensure_dir(dest_pkg)
    textures: dict[str, unreal.Texture2D] = {}
    if not tex_dir.is_dir():
        unreal.log_warning(f"[Wave1B] Texture directory not found: {tex_dir}")
        return textures

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    for png in sorted(tex_dir.glob("*.png")):
        name = png.stem
        full = f"{dest_pkg}/{name}"
        task = unreal.AssetImportTask()
        task.filename = str(png)
        task.destination_path = dest_pkg
        task.destination_name = name
        task.replace_existing = True
        task.automated = True
        task.save = False
        asset_tools.import_asset_tasks([task])

        tex = EAL.load_asset(full)
        if isinstance(tex, unreal.Texture2D):
            if name.endswith("_N"):
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                tex.set_editor_property("srgb", False)
            elif name.endswith("_ORM") or name.endswith("_A"):
                tex.set_editor_property("srgb", False)
            else:
                tex.set_editor_property("srgb", True)
            EAL.save_loaded_asset(tex)
            textures[name] = tex
    unreal.log(f"[Wave1B] Imported {len(textures)} PBR textures into {dest_pkg}")
    return textures


def _import_fbx_task(
    fbx_path: Path,
    dest_pkg: str,
    dest_name: str,
    options: unreal.FbxImportUI,
    force_reimport: bool = False,
) -> unreal.Object | None:
    full_pkg = f"{dest_pkg}/{dest_name}"
    if EAL.does_asset_exist(full_pkg) and not force_reimport:
        return EAL.load_asset(full_pkg)
    if not fbx_path.is_file():
        unreal.log_warning(f"[Wave1B] Missing FBX: {fbx_path}")
        return None
    _ensure_dir(dest_pkg)
    task = unreal.AssetImportTask()
    task.filename = str(fbx_path)
    task.destination_path = dest_pkg
    task.destination_name = dest_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = options
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return EAL.load_asset(full_pkg)


def import_static_mesh(
    fbx_path: Path,
    dest_pkg: str,
    dest_name: str | None = None,
    collision_mode: str = "simple",
    force_reimport: bool = False,
) -> unreal.StaticMesh | None:
    name = dest_name or fbx_path.stem
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = False
    ui.import_animations = False
    ui.import_materials = True
    ui.import_textures = True
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    ui.static_mesh_import_data.combine_meshes = True
    ui.static_mesh_import_data.auto_generate_collision = (collision_mode == "simple")
    ui.static_mesh_import_data.generate_lightmap_u_vs = True
    sm = _import_fbx_task(fbx_path, dest_pkg, name, ui, force_reimport=force_reimport)
    if isinstance(sm, unreal.StaticMesh) and collision_mode in ("none", "complex"):
        bs = sm.get_editor_property("body_setup")
        if bs is not None:
            if collision_mode == "none":
                try:
                    smes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
                    if smes is not None:
                        smes.remove_collisions(sm)
                except Exception:
                    pass
                try:
                    bs.set_editor_property("agg_geom", unreal.KAggregateGeom())
                except Exception:
                    pass
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AND_COMPLEX)
            elif collision_mode == "complex":
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            EAL.save_loaded_asset(sm)
    return sm if isinstance(sm, unreal.StaticMesh) else None


def import_skeletal_mesh(fbx_path: Path, dest_pkg: str, dest_name: str) -> unreal.SkeletalMesh | None:
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = True
    ui.import_animations = False
    ui.import_materials = True
    ui.import_textures = True
    ui.create_physics_asset = True
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    sk = _import_fbx_task(fbx_path, dest_pkg, dest_name, ui)
    return sk if isinstance(sk, unreal.SkeletalMesh) else None


def import_anim_sequence(fbx_path: Path, dest_pkg: str, dest_name: str, skeleton: unreal.Skeleton) -> unreal.AnimSequence | None:
    ui = unreal.FbxImportUI()
    ui.import_mesh = False
    ui.import_as_skeletal = True
    ui.import_animations = True
    ui.import_materials = False
    ui.import_textures = False
    ui.skeleton = skeleton
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    anim = _import_fbx_task(fbx_path, dest_pkg, dest_name, ui)
    return anim if isinstance(anim, unreal.AnimSequence) else None


# ==============================================================================
# 2. MASTER MATERIALS & TEXTURED MATERIAL INSTANCES
# ==============================================================================

def _create_or_rebuild_material(pkg: str, name: str, builder_fn) -> unreal.Material:
    full = f"{pkg}/{name}"
    if EAL.does_asset_exist(full):
        mat = EAL.load_asset(full)
        MEL.delete_all_material_expressions(mat)
    else:
        _ensure_dir(pkg)
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, pkg, unreal.Material, unreal.MaterialFactoryNew()
        )
    builder_fn(mat)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


def _vec_param(mat, name: str, rgba: tuple[float, float, float, float], x: int, y: int):
    n = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    n.set_editor_property("parameter_name", name)
    n.set_editor_property("default_value", unreal.LinearColor(*rgba))
    return n


def _scl_param(mat, name: str, val: float, x: int, y: int):
    n = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    n.set_editor_property("parameter_name", name)
    n.set_editor_property("default_value", float(val))
    return n


def _tex_param(mat, name: str, default_tex: unreal.Texture2D | None, x: int, y: int, sampler_type=None):
    n = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    n.set_editor_property("parameter_name", name)
    if default_tex is not None:
        n.set_editor_property("texture", default_tex)
    if sampler_type is not None:
        n.set_editor_property("sampler_type", sampler_type)
    return n


def _update_mpc_dither_defaults() -> None:
    mpc = EAL.load_asset("/Game/Materials/MPC_DitherOcclusion")
    if mpc is None:
        return
    updates = {"CutawayRadius": 55.0, "FadeSoftness": 30.0, "MinOpacity": 0.25}
    scls = list(mpc.get_editor_property("scalar_parameters"))
    for p in scls:
        pname = str(p.get_editor_property("parameter_name"))
        if pname in updates:
            p.set_editor_property("default_value", updates[pname])
    mpc.set_editor_property("scalar_parameters", scls)
    EAL.save_loaded_asset(mpc)


def build_materials(textures: dict[str, unreal.Texture2D]) -> dict[str, unreal.MaterialInterface]:
    _update_mpc_dither_defaults()
    pkg = "/Game/Materials/World"
    _ensure_dir(pkg)

    t_def_d = textures.get("T_Limestone_Ashlar_D")
    t_def_n = textures.get("T_Limestone_Ashlar_N")
    t_def_orm = textures.get("T_Limestone_Ashlar_ORM")
    t_fol_d = textures.get("T_Foliage_Crimson_D")
    t_fol_n = textures.get("T_Foliage_Crimson_N")
    t_fol_a = textures.get("T_Foliage_Crimson_A")

    def wire_pbr_tex_inputs(mat: unreal.Material, uv_scale_default: float = 1.0):
        uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -860, -80)
        uv_scl = _scl_param(mat, "UVScale", uv_scale_default, -860, 80)
        uv_mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -660, 0)
        MEL.connect_material_expressions(uv, "", uv_mul, "A")
        MEL.connect_material_expressions(uv_scl, "", uv_mul, "B")

        td = _tex_param(mat, "DiffuseTex", t_def_d, -460, -240)
        tint = _vec_param(mat, "TintColor", (1.0, 1.0, 1.0, 1.0), -460, -400)
        mul_d = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -260)
        MEL.connect_material_expressions(uv_mul, "", td, "UVs")
        MEL.connect_material_expressions(td, "RGB", mul_d, "A")
        MEL.connect_material_expressions(tint, "RGB", mul_d, "B")
        MEL.connect_material_property(mul_d, "", unreal.MaterialProperty.MP_BASE_COLOR)

        tn = _tex_param(mat, "NormalTex", t_def_n, -460, 0, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_expressions(uv_mul, "", tn, "UVs")
        MEL.connect_material_property(tn, "RGB", unreal.MaterialProperty.MP_NORMAL)

        torm = _tex_param(mat, "ORMTex", t_def_orm, -460, 240, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        MEL.connect_material_expressions(uv_mul, "", torm, "UVs")
        MEL.connect_material_property(torm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
        MEL.connect_material_property(torm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
        MEL.connect_material_property(torm, "B", unreal.MaterialProperty.MP_METALLIC)

    def build_pbr_textured(mat: unreal.Material):
        wire_pbr_tex_inputs(mat, 1.0)

    def build_dither_interior_textured(mat: unreal.Material):
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        wire_pbr_tex_inputs(mat, 1.0)
        wfade = _scl_param(mat, "WallFadeAlpha", 1.0, -760, 460)
        cstr = _scl_param(mat, "CutawayStrength", 1.0, -760, 560)
        mf = EAL.load_asset("/Game/Materials/MF_CrimsonDitherOcclusion")
        if mf is not None:
            mfc = MEL.create_material_expression(mat, unreal.MaterialExpressionMaterialFunctionCall, -420, 480)
            mfc.set_material_function(mf)
            MEL.connect_material_expressions(wfade, "", mfc, "WallFadeAlpha")
            MEL.connect_material_expressions(cstr, "", mfc, "CutawayStrength")
            MEL.connect_material_property(mfc, "OpacityMask", unreal.MaterialProperty.MP_OPACITY_MASK)
        else:
            MEL.connect_material_property(wfade, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    def build_foliage_botanical(mat: unreal.Material):
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        td = _tex_param(mat, "DiffuseTex", t_fol_d, -460, -240)
        tn = _tex_param(mat, "NormalTex", t_fol_n, -460, 0, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        ta = _tex_param(mat, "AlphaTex", t_fol_a, -460, 240, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        rgh = _scl_param(mat, "Roughness", 0.68, -220, 120)
        sss_mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -140)
        sss_amt = _scl_param(mat, "SubsurfaceStrength", 0.35, -420, -100)
        MEL.connect_material_expressions(td, "RGB", sss_mul, "A")
        MEL.connect_material_expressions(sss_amt, "", sss_mul, "B")
        MEL.connect_material_property(td, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(sss_mul, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
        MEL.connect_material_property(tn, "RGB", unreal.MaterialProperty.MP_NORMAL)
        MEL.connect_material_property(ta, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
        MEL.connect_material_property(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

        wind_cls = getattr(unreal, "MaterialExpressionSimpleGrassWind", None)
        if wind_cls is not None:
            try:
                wind = MEL.create_material_expression(mat, wind_cls, -240, 420)
                wi = _scl_param(mat, "WindIntensity", 0.25, -460, 380)
                ww = _scl_param(mat, "WindWeight", 0.30, -460, 460)
                ws = _scl_param(mat, "WindSpeed", 0.45, -460, 540)
                MEL.connect_material_expressions(wi, "", wind, "WindIntensity")
                MEL.connect_material_expressions(ww, "", wind, "WindWeight")
                MEL.connect_material_expressions(ws, "", wind, "AdditionalWPO")
                MEL.connect_material_property(wind, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
            except Exception:
                pass

    def build_terrain_master(mat: unreal.Material):
        uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -980, 0)
        uv_scl = _scl_param(mat, "UVScale", 1.5, -980, 120)
        uv_mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -780, 40)
        MEL.connect_material_expressions(uv, "", uv_mul, "A")
        MEL.connect_material_expressions(uv_scl, "", uv_mul, "B")

        g_d = _tex_param(mat, "GrassDiffuse", textures.get("T_Forest_Grass_D"), -560, -320)
        r_d = _tex_param(mat, "RockDiffuse", textures.get("T_Cliff_Rock_D"), -560, -140)
        g_n = _tex_param(mat, "GrassNormal", textures.get("T_Forest_Grass_N"), -560, 60, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        r_n = _tex_param(mat, "RockNormal", textures.get("T_Cliff_Rock_N"), -560, 240, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        for tn in (g_d, r_d, g_n, r_n):
            MEL.connect_material_expressions(uv_mul, "", tn, "UVs")

        wn = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -780, 420)
        mask_z = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -580, 420)
        mask_z.set_editor_property("r", False)
        mask_z.set_editor_property("g", False)
        mask_z.set_editor_property("b", True)
        mask_z.set_editor_property("a", False)
        MEL.connect_material_expressions(wn, "", mask_z, "")

        # Steepness -> Grass when Z > 0.72
        bias = MEL.create_material_expression(mat, unreal.MaterialExpressionSubtract, -420, 420)
        c06 = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -580, 520)
        c06.set_editor_property("r", 0.62)
        MEL.connect_material_expressions(mask_z, "", bias, "A")
        MEL.connect_material_expressions(c06, "", bias, "B")
        mul_s = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -280, 420)
        c4 = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -420, 520)
        c4.set_editor_property("r", 4.5)
        MEL.connect_material_expressions(bias, "", mul_s, "A")
        MEL.connect_material_expressions(c4, "", mul_s, "B")
        sat = MEL.create_material_expression(mat, unreal.MaterialExpressionSaturate, -140, 420)
        MEL.connect_material_expressions(mul_s, "", sat, "")

        lerp_d = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -120, -220)
        MEL.connect_material_expressions(r_d, "RGB", lerp_d, "A")
        MEL.connect_material_expressions(g_d, "RGB", lerp_d, "B")
        MEL.connect_material_expressions(sat, "", lerp_d, "Alpha")
        MEL.connect_material_property(lerp_d, "", unreal.MaterialProperty.MP_BASE_COLOR)

        lerp_n = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -120, 140)
        MEL.connect_material_expressions(r_n, "RGB", lerp_n, "A")
        MEL.connect_material_expressions(g_n, "RGB", lerp_n, "B")
        MEL.connect_material_expressions(sat, "", lerp_n, "Alpha")
        MEL.connect_material_property(lerp_n, "", unreal.MaterialProperty.MP_NORMAL)

        rgh = _scl_param(mat, "Roughness", 0.86, -120, 300)
        MEL.connect_material_property(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

    def build_water_animated(mat: unreal.Material):
        col = _vec_param(mat, "BaseColor", (0.04, 0.16, 0.22, 1.0), -420, -180)
        met = _scl_param(mat, "Metallic", 0.08, -420, 0)
        spec = _scl_param(mat, "Specular", 0.92, -420, 100)
        rgh = _scl_param(mat, "Roughness", 0.05, -420, 200)
        MEL.connect_material_property(col, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
        MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
        MEL.connect_material_property(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

        t_wn = textures.get("T_Water_Normal_N")
        if t_wn is not None:
            uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -920, 360)
            p1 = MEL.create_material_expression(mat, unreal.MaterialExpressionPanner, -720, 300)
            p1.set_editor_property("speed_x", 0.03)
            p1.set_editor_property("speed_y", 0.02)
            p2 = MEL.create_material_expression(mat, unreal.MaterialExpressionPanner, -720, 480)
            p2.set_editor_property("speed_x", -0.02)
            p2.set_editor_property("speed_y", 0.03)
            MEL.connect_material_expressions(uv, "", p1, "Coordinate")
            MEL.connect_material_expressions(uv, "", p2, "Coordinate")
            n1 = _tex_param(mat, "WaterNormal1", t_wn, -500, 300, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            n2 = _tex_param(mat, "WaterNormal2", t_wn, -500, 480, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            MEL.connect_material_expressions(p1, "", n1, "UVs")
            MEL.connect_material_expressions(p2, "", n2, "UVs")
            add_n = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -240, 380)
            MEL.connect_material_expressions(n1, "RGB", add_n, "A")
            MEL.connect_material_expressions(n2, "RGB", add_n, "B")
            MEL.connect_material_property(add_n, "", unreal.MaterialProperty.MP_NORMAL)

    def build_stained_glass(mat: unreal.Material):
        td = _tex_param(mat, "DiffuseTex", textures.get("T_Stained_Glass_D"), -460, -240)
        tn = _tex_param(mat, "NormalTex", textures.get("T_Stained_Glass_N"), -460, -40, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        te = _tex_param(mat, "EmissiveTex", textures.get("T_Stained_Glass_E"), -460, 160)
        ei = _scl_param(mat, "EmissiveIntensity", 3.5, -460, 340)
        mul_e = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 200)
        MEL.connect_material_expressions(te, "RGB", mul_e, "A")
        MEL.connect_material_expressions(ei, "", mul_e, "B")
        MEL.connect_material_property(td, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(tn, "RGB", unreal.MaterialProperty.MP_NORMAL)
        MEL.connect_material_property(mul_e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    def build_emissive_glow(mat: unreal.Material):
        col = _vec_param(mat, "EmissiveColor", (0.15, 0.85, 1.0, 1.0), -460, -80)
        intensity = _scl_param(mat, "EmissiveIntensity", 6.0, -460, 100)
        mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -220, 0)
        MEL.connect_material_expressions(col, "RGB", mul, "A")
        MEL.connect_material_expressions(intensity, "", mul, "B")
        MEL.connect_material_property(col, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    m_pbr = _create_or_rebuild_material(pkg, "M_CZ_PBR_Textured", build_pbr_textured)
    m_dither = _create_or_rebuild_material(pkg, "M_CZ_DitherInterior_Textured", build_dither_interior_textured)
    m_foliage = _create_or_rebuild_material(pkg, "M_CZ_Foliage_Botanical", build_foliage_botanical)
    m_terrain = _create_or_rebuild_material(pkg, "M_CZ_Terrain_Master", build_terrain_master)
    m_water = _create_or_rebuild_material(pkg, "M_CZ_Water_Animated", build_water_animated)
    m_stained = _create_or_rebuild_material(pkg, "M_CZ_StainedGlass_Emissive", build_stained_glass)
    m_glow = _create_or_rebuild_material(pkg, "M_CZ_EmissiveGlow", build_emissive_glow)

    mats: dict[str, unreal.MaterialInterface] = {
        "M_CZ_PBR_Textured": m_pbr,
        "M_CZ_DitherInterior_Textured": m_dither,
        "M_CZ_Foliage_Botanical": m_foliage,
        "M_CZ_Terrain_Master": m_terrain,
        "M_CZ_Water_Animated": m_water,
        "M_CZ_StainedGlass_Emissive": m_stained,
        "M_CZ_EmissiveGlow": m_glow,
    }

    def make_mi(
        name: str,
        parent: unreal.MaterialInterface,
        tex_prefix: str | None = None,
        uv_scale: float = 1.0,
        vecs: dict[str, tuple[float, float, float, float]] | None = None,
        scls: dict[str, float] | None = None,
        foliage_prefix: str | None = None,
    ) -> unreal.MaterialInstanceConstant:
        full = f"{pkg}/{name}"
        if EAL.does_asset_exist(full):
            mi = EAL.load_asset(full)
        else:
            mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                name, pkg, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()
            )
        MEL.set_material_instance_parent(mi, parent)
        if tex_prefix:
            for p_name, suf in (("DiffuseTex", "_D"), ("NormalTex", "_N"), ("ORMTex", "_ORM")):
                t = textures.get(f"{tex_prefix}{suf}")
                if t is not None:
                    MEL.set_material_instance_texture_parameter_value(mi, p_name, t)
            MEL.set_material_instance_scalar_parameter_value(mi, "UVScale", float(uv_scale))
        if foliage_prefix:
            for p_name, suf in (("DiffuseTex", "_D"), ("NormalTex", "_N"), ("AlphaTex", "_A")):
                t = textures.get(f"{foliage_prefix}{suf}")
                if t is not None:
                    MEL.set_material_instance_texture_parameter_value(mi, p_name, t)
        for k, v in (vecs or {}).items():
            MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
        for k, v in (scls or {}).items():
            MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
        EAL.save_loaded_asset(mi)
        mats[name] = mi
        return mi

    # Textured PBR Material Instances
    make_mi("MI_Limestone", m_pbr, "T_Limestone_Ashlar", 0.55)
    make_mi("MI_DarkSlate", m_pbr, "T_Slate_Plaza", 0.45)
    make_mi("MI_OakFloor", m_pbr, "T_Oak_Planks", 0.75)
    make_mi("MI_LacquerWood", m_pbr, "T_Oak_Planks", 1.2, {"TintColor": (0.24, 0.14, 0.12, 1.0)})
    make_mi("MI_CabinTimber", m_pbr, "T_Cabin_Logs", 0.65)
    make_mi("MI_CrimsonFabric", m_pbr, "T_Crimson_Tapestry", 1.0)
    make_mi("MI_Parchment", m_pbr, "T_Limestone_Ashlar", 2.0, {"TintColor": (1.0, 0.94, 0.78, 1.0)})
    make_mi("MI_ForestGrass", m_pbr, "T_Forest_Grass", 1.2)
    make_mi("MI_DirtPath", m_pbr, "T_Forest_DirtPath", 1.2)
    make_mi("MI_MossyRock", m_pbr, "T_Cliff_Rock", 0.6)
    make_mi("MI_Bark", m_pbr, "T_Bark_Pine", 1.0)
    make_mi("MI_BirchBark", m_pbr, "T_Bark_Birch", 1.0)
    make_mi("MI_GoldTrim", m_pbr, "T_Gold_Filigree", 1.0)
    make_mi("MI_Brass", m_pbr, "T_Gold_Filigree", 1.2, {"TintColor": (0.92, 0.80, 0.55, 1.0)})
    make_mi("MI_WroughtIron", m_pbr, "T_Wrought_Iron", 1.0)

    # Interior Dither Cutaway Instances
    make_mi("MI_InteriorWall_Limestone", m_dither, "T_Limestone_Ashlar", 0.55)
    make_mi("MI_InteriorRoof_DarkSlate", m_dither, "T_Slate_Plaza", 0.50)
    make_mi("MI_InteriorWall_Timber", m_dither, "T_Cabin_Logs", 0.65)
    make_mi("MI_InteriorRoof_Timber", m_dither, "T_Cabin_Logs", 0.65, {"TintColor": (0.72, 0.65, 0.60, 1.0)})

    # Botanical Foliage Card Instances
    make_mi("MI_FoliageCrimson", m_foliage, foliage_prefix="T_Foliage_Crimson")
    make_mi("MI_FoliagePine", m_foliage, foliage_prefix="T_Foliage_Pine")
    make_mi("MI_FoliageBirch", m_foliage, foliage_prefix="T_Foliage_Birch")
    make_mi("MI_FoliageGrass", m_foliage, foliage_prefix="T_Foliage_Grass")

    # Emissive & Glass
    make_mi("MI_ManaCyan", m_glow, vecs={"EmissiveColor": (0.14, 0.86, 1.0, 1.0)}, scls={"EmissiveIntensity": 7.0})
    make_mi("MI_ManaViolet", m_glow, vecs={"EmissiveColor": (0.62, 0.25, 1.0, 1.0)}, scls={"EmissiveIntensity": 5.5})
    make_mi("MI_EmberGlow", m_glow, vecs={"EmissiveColor": (1.0, 0.36, 0.06, 1.0)}, scls={"EmissiveIntensity": 8.0})
    make_mi("MI_CrimsonGlow", m_glow, vecs={"EmissiveColor": (0.95, 0.14, 0.10, 1.0)}, scls={"EmissiveIntensity": 6.5})

    return mats


def _assign_mesh_materials(sm: unreal.StaticMesh | None, slot_map: dict[str, unreal.MaterialInterface]) -> None:
    if sm is None:
        return
    static_mats = sm.get_editor_property("static_materials")
    changed = False
    for i, smat in enumerate(static_mats):
        slot_name = str(smat.material_slot_name)
        for key, mi in slot_map.items():
            if key in slot_name:
                sm.set_material(i, mi)
                changed = True
                break
    if changed:
        EAL.save_loaded_asset(sm)


# ==============================================================================
# 3. IMPORT ALL ASSETS
# ==============================================================================

def import_all_assets(mats: dict[str, unreal.MaterialInterface]) -> dict[str, unreal.Object]:
    assets: dict[str, unreal.Object] = {}

    try:
        import import_local_music
        import_local_music.import_all_audio(PROJECT_ROOT)
    except Exception as exc:
        unreal.log_warning(f"[Wave1B] import_local_music warning: {exc}")

    # Characters & Anims
    sk_aria = import_skeletal_mesh(
        PROJECT_ROOT / "Content/Characters/Aria/Meshy_Aria_Rigged/Aria_UE5_Rigged.fbx",
        "/Game/Characters/Aria", "SK_Aria",
    )
    if sk_aria:
        assets["SK_Aria"] = sk_aria
        assets["Anim_Aria_Walk"] = import_anim_sequence(
            PROJECT_ROOT / "Content/Characters/Aria/Meshy_Aria_Rigged/Animations/Walking/Meshy_AI_model_20261218_animated_ue5_mannequin_Walking/Meshy_AI_model_20261218_animated_ue5_mannequin_Walking.fbx",
            "/Game/Characters/Aria", "Anim_Aria_Walk", sk_aria.skeleton,
        )
        assets["Anim_Aria_Run"] = import_anim_sequence(
            PROJECT_ROOT / "Content/Characters/Aria/Meshy_Aria_Rigged/Animations/Running/Meshy_AI_model_20261218_animated_ue5_mannequin_Running/Meshy_AI_model_20261218_animated_ue5_mannequin_Running.fbx",
            "/Game/Characters/Aria", "Anim_Aria_Run", sk_aria.skeleton,
        )

    sk_zero = import_skeletal_mesh(
        PROJECT_ROOT / "Content/Characters/Zero/Meshy_Zero_Rigged/Zero_UE5_Rigged.fbx",
        "/Game/Characters/Zero", "SK_Zero",
    )
    if sk_zero:
        assets["SK_Zero"] = sk_zero
        assets["Anim_Zero_Walk"] = import_anim_sequence(
            PROJECT_ROOT / "Content/Characters/Zero/Meshy_Zero_Rigged/Animations/Walking/Meshy_AI_model_20261218_animated_ue5_mannequin_Walking/Meshy_AI_model_20261218_animated_ue5_mannequin_Walking.fbx",
            "/Game/Characters/Zero", "Anim_Zero_Walk", sk_zero.skeleton,
        )
        assets["Anim_Zero_Run"] = import_anim_sequence(
            PROJECT_ROOT / "Content/Characters/Zero/Meshy_Zero_Rigged/Animations/Running/Meshy_AI_model_20261218_animated_ue5_mannequin_Running/Meshy_AI_model_20261218_animated_ue5_mannequin_Running.fbx",
            "/Game/Characters/Zero", "Anim_Zero_Run", sk_zero.skeleton,
        )

    # Weapons
    assets["SM_Crimson_Sword_Standard"] = import_static_mesh(
        PROJECT_ROOT / "Content/Weapons/Crimson_Sword_Standard_v2.fbx", "/Game/Weapons", "SM_Crimson_Sword_Standard",
    )
    assets["SM_Crimson_Sword_Awakened"] = import_static_mesh(
        PROJECT_ROOT / "Content/Weapons/Crimson_Sword_Awakened_v2.fbx", "/Game/Weapons", "SM_Crimson_Sword_Awakened",
    )
    assets["SM_Crimson_Amulet"] = import_static_mesh(
        PROJECT_ROOT / "Content/Weapons/Crimson_Amulet.fbx", "/Game/Weapons", "SM_Crimson_Amulet",
    )

    slot_map = {
        "M_Limestone": mats["MI_Limestone"],
        "M_DarkSlate": mats["MI_DarkSlate"],
        "M_OakWood": mats["MI_OakFloor"],
        "M_LacquerWood": mats["MI_LacquerWood"],
        "M_Brass": mats["MI_Brass"],
        "M_GoldTrim": mats["MI_GoldTrim"],
        "M_CrimsonFabric": mats["MI_CrimsonFabric"],
        "M_Parchment": mats["MI_Parchment"],
        "M_ManaCyan": mats["MI_ManaCyan"],
        "M_StainedGlass": mats["M_CZ_StainedGlass_Emissive"],
        "M_WaterSurface": mats["M_CZ_Water_Animated"],
        "M_ForestGround": mats["M_CZ_Terrain_Master"],
        "M_DirtPath": mats["MI_DirtPath"],
        "M_ForestBark": mats["MI_Bark"],
        "M_BirchBark": mats["MI_BirchBark"],
        "M_FoliagePine": mats["MI_FoliagePine"],
        "M_FoliageCrimson": mats["MI_FoliageCrimson"],
        "M_FoliageBirch": mats["MI_FoliageBirch"],
        "M_FoliageGrass": mats["MI_FoliageGrass"],
        "M_MossyRock": mats["MI_MossyRock"],
        "M_CabinTimber": mats["MI_CabinTimber"],
        "M_WroughtIron": mats["MI_WroughtIron"],
        "M_EmberGlow": mats["MI_EmberGlow"],
        "M_CrimsonGlow": mats["MI_CrimsonGlow"],
        "M_CabinCloth": mats["MI_CrimsonFabric"],
    }

    no_col_meshes = {
        "SM_Distant_MountainRing", "SM_Mana_SkyString", "SM_Grass_Tuft",
        "SM_Fern_Cluster", "SM_Telegraph_Ring", "SM_Resonance_Shard",
        "SM_Academy_Banner", "SM_Room_CeilingBeam",
    }
    complex_col_meshes = {
        "SM_Forest_Terrain", "SM_Cabin_LogWall_Door", "SM_Cabin_LogWall_Window",
        "SM_Door_Frame", "SM_Gothic_Archway", "SM_Ancient_Ruin_Arch",
        "SM_Wood_Bridge", "SM_Gothic_WindowFrame",
    }

    def col_mode_for(stem: str) -> str:
        if stem in no_col_meshes:
            return "none"
        if stem in complex_col_meshes:
            return "complex"
        return "simple"

    # Force-reimport all environment FBXs with exact collision modes
    for env_sub in ("Academy", "Forest", "Shared"):
        for fbx in sorted((PROJECT_ROOT / f"Content/Environments/{env_sub}/FBX").glob("*.fbx")):
            sm = import_static_mesh(
                fbx,
                f"/Game/Environments/{env_sub}",
                fbx.stem,
                collision_mode=col_mode_for(fbx.stem),
                force_reimport=True,
            )
            _assign_mesh_materials(sm, slot_map)
            if sm:
                assets[fbx.stem] = sm

    return assets


# ==============================================================================
# 4. LEVEL, LIGHTING, HISM & ACTOR HELPERS
# ==============================================================================

def _new_level(map_pkg: str) -> unreal.World:
    return unreal.EditorLoadingAndSavingUtils.new_blank_map(False)


def _save_level(map_pkg: str) -> None:
    ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    unreal.EditorLoadingAndSavingUtils.save_map(ues.get_editor_world(), map_pkg)


def _set_gamemode(world: unreal.World) -> None:
    gm_cls = unreal.load_class(None, "/Script/CrimsonZero.CrimsonZeroGameMode")
    if gm_cls is not None:
        world.get_world_settings().set_editor_property("default_game_mode", gm_cls)


def _spawn_sm(
    mesh: unreal.StaticMesh | None,
    loc: tuple[float, float, float],
    rot: tuple[float, float, float] = (0.0, 0.0, 0.0),
    scale: tuple[float, float, float] = (1.0, 1.0, 1.0),
    mat_override: unreal.MaterialInterface | None = None,
    label: str | None = None,
    no_collision: bool = False,
) -> unreal.StaticMeshActor | None:
    if mesh is None:
        return None
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(*loc), _rot(rot[0], rot[1], rot[2])
    )
    actor.set_actor_scale3d(unreal.Vector(*scale))
    smc = actor.static_mesh_component
    smc.set_static_mesh(mesh)
    if no_collision:
        smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if mat_override is not None:
        for i in range(smc.get_num_materials()):
            smc.set_material(i, mat_override)
    if label:
        actor.set_actor_label(label)
    return actor


def build_niagara_vfx() -> dict[str, unreal.Object]:
    pkg = "/Game/VFX"
    _ensure_dir(pkg)
    created: dict[str, unreal.Object] = {}
    ns_cls = getattr(unreal, "NiagaraSystem", None)
    ns_fac_cls = getattr(unreal, "NiagaraSystemFactoryNew", None)
    if ns_cls is None or ns_fac_cls is None:
        return created

    emitter_map = {
        "NS_Campfire_Embers": "/Niagara/DefaultAssets/Templates/Emitters/Fountain",
        "NS_Academy_ManaMotes": "/Niagara/DefaultAssets/Templates/Emitters/HangingParticulates",
        "NS_Forest_SunMotes": "/Niagara/DefaultAssets/Templates/Emitters/HangingParticulates",
        "NS_Hit_Sparks": "/Niagara/DefaultAssets/Templates/Emitters/SimpleSpriteBurst",
        "NS_Cleave_Shockwave": "/Niagara/DefaultAssets/Templates/Emitters/SimpleSpriteBurst",
    }
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    neu = getattr(unreal, "NiagaraEditorUtilities", None)
    for name, tmpl_path in emitter_map.items():
        full = f"{pkg}/{name}"
        if EAL.does_asset_exist(full):
            ns = EAL.load_asset(full)
        else:
            try:
                ns = tools.create_asset(name, pkg, ns_cls, ns_fac_cls())
                if ns is not None and neu is not None and EAL.does_asset_exist(tmpl_path):
                    tmpl = EAL.load_asset(tmpl_path)
                    if tmpl is not None and hasattr(neu, "add_emitter_to_system"):
                        neu.add_emitter_to_system(ns, tmpl)
                if ns is not None:
                    EAL.save_loaded_asset(ns)
            except Exception as exc:
                unreal.log_warning(f"[Step2] Niagara {name} fallback: {exc}")
                ns = None
        if ns is not None:
            created[name] = ns
    return created


def _spawn_ambient_vfx(
    label: str,
    vfx_path: str,
    loc: tuple[float, float, float],
    color: tuple[float, float, float, float] = (0.2, 0.85, 1.0, 1.0),
    light_lumens: float = 0.0,
    radius: float = 700.0,
) -> None:
    vfx_cls = unreal.load_class(None, "/Script/CrimsonZero.CrimsonAmbientVFXActor")
    if vfx_cls is None:
        return
    act = unreal.EditorLevelLibrary.spawn_actor_from_class(vfx_cls, unreal.Vector(*loc), _rot())
    act.set_actor_label(label)
    act.set_editor_property("NiagaraAssetPath", vfx_path)
    act.set_editor_property("MotesColor", unreal.LinearColor(*color))
    act.set_editor_property("LightIntensityLumens", float(light_lumens))
    act.set_editor_property("LightRadius", float(radius))


def _spawn_lore_actor(
    label: str,
    mesh: unreal.StaticMesh | None,
    loc: tuple[float, float, float],
    yaw: float = 0.0,
    lore_id: str = "",
    lore_title: str = "",
    lore_body: str = "",
    is_portal: bool = False,
    target_map: str = "",
    interact_prompt: str = "",
    light_color: tuple[float, float, float] = (0.25, 0.85, 1.0),
) -> None:
    lore_cls = unreal.load_class(None, "/Script/CrimsonZero.CrimsonLoreActor")
    if lore_cls is None:
        return
    act = unreal.EditorLevelLibrary.spawn_actor_from_class(
        lore_cls, unreal.Vector(*loc), _rot(pitch=0.0, yaw=yaw, roll=0.0)
    )
    act.set_actor_label(label)
    if lore_id:
        act.set_editor_property("LoreId", lore_id)
    if lore_title:
        act.set_editor_property("LoreTitle", lore_title)
    if lore_body:
        act.set_editor_property("LoreBody", lore_body)
    act.set_editor_property("bIsFastTravelPortal", is_portal)
    if target_map:
        act.set_editor_property("TargetMapPath", target_map)
    if interact_prompt:
        act.set_editor_property("InteractPrompt", interact_prompt)
    if mesh:
        act.get_editor_property("PedestalMesh").set_static_mesh(mesh)
    beacon = act.get_editor_property("BeaconLight")
    if beacon is not None:
        beacon.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        beacon.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
        beacon.set_editor_property("intensity", 600.0)
        beacon.set_editor_property(
            "light_color",
            unreal.Color(int(light_color[0] * 255), int(light_color[1] * 255), int(light_color[2] * 255), 255),
        )


def _spawn_box(
    loc: tuple[float, float, float],
    size_cm: tuple[float, float, float],
    mat: unreal.MaterialInterface | None = None,
    rot: tuple[float, float, float] = (0.0, 0.0, 0.0),
    label: str | None = None,
    no_collision: bool = False,
) -> unreal.StaticMeshActor | None:
    cube = EAL.load_asset("/Engine/BasicShapes/Cube")
    scale = (size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0)
    return _spawn_sm(cube, loc, rot, scale, mat_override=mat, label=label, no_collision=no_collision)


def _spawn_point_light(
    loc: tuple[float, float, float],
    color: tuple[float, float, float],
    intensity: float = 550.0,
    radius: float = 900.0,
    label: str | None = None,
) -> unreal.PointLight:
    pl = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.PointLight, unreal.Vector(*loc), _rot())
    plc = pl.point_light_component
    plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    plc.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
    plc.set_editor_property("intensity", intensity)
    plc.set_editor_property("attenuation_radius", radius)
    plc.set_editor_property("light_color", unreal.Color(int(color[0] * 255), int(color[1] * 255), int(color[2] * 255), 255))
    if label:
        pl.set_actor_label(label)
    return pl


def _spawn_atmosphere(
    sun_pitch: float = -24.0,
    sun_yaw: float = 125.0,
    sun_color: tuple[float, float, float] = (1.0, 0.894, 0.722),
    sun_intensity: float = 6.5,
) -> None:
    dl = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.DirectionalLight, unreal.Vector(0, 0, 2000), _rot(pitch=sun_pitch, yaw=sun_yaw, roll=0.0)
    )
    dlc = dl.light_component
    dlc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    dlc.set_editor_property("intensity", sun_intensity)
    dlc.set_editor_property("light_color", unreal.Color(int(sun_color[0] * 255), int(sun_color[1] * 255), int(sun_color[2] * 255), 255))
    dlc.set_editor_property("cast_shadows", True)
    dlc.set_editor_property("atmosphere_sun_light", True)
    for prop in ("enable_light_shaft_bloom", "enable_light_shaft_occlusion"):
        try:
            dlc.set_editor_property(prop, True)
        except Exception:
            pass

    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    sl = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1500))
    slc = sl.light_component
    slc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    slc.set_editor_property("real_time_capture", True)
    slc.set_editor_property("intensity", 1.2)
    if hasattr(slc, "recapture_sky"):
        slc.recapture_sky()

    unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.VolumetricCloud, unreal.Vector(0, 0, 0))

    fog = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    fogc = fog.component
    fogc.set_editor_property("fog_density", 0.0055)
    for prop, val in (
        ("enable_volumetric_fog", True),
        ("fog_inscattering_luminance", unreal.LinearColor(0.45, 0.55, 0.72, 1.0)),
    ):
        try:
            fogc.set_editor_property(prop, val)
        except Exception:
            pass

    ppv = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_editor_property("unbound", True)
    try:
        pps = ppv.get_editor_property("settings")
        pps.set_editor_property("override_auto_exposure_bias", True)
        pps.set_editor_property("auto_exposure_bias", 0.0)
        pps.set_editor_property("override_bloom_intensity", True)
        pps.set_editor_property("bloom_intensity", 0.35)
        ppv.set_editor_property("settings", pps)
    except Exception:
        pass


def _spawn_door_portal(
    loc: tuple[float, float, float],
    rot: tuple[float, float, float],
    frame_mesh: unreal.StaticMesh | None,
    leaf_mesh: unreal.StaticMesh | None,
    prompt_text: str,
    zone_banner: str,
    music_hint: str,
) -> None:
    door_cls = unreal.load_class(None, "/Script/CrimsonZero.CrimsonDoorPortalActor")
    if door_cls is None:
        return
    door = unreal.EditorLevelLibrary.spawn_actor_from_class(
        door_cls, unreal.Vector(*loc), _rot(rot[0], rot[1], rot[2])
    )
    door.set_editor_property("PromptText", prompt_text)
    door.set_editor_property("ExteriorZoneBanner", zone_banner)
    door.set_editor_property("ExteriorMusicTrackHint", music_hint)
    if frame_mesh:
        door.get_editor_property("DoorFrameMesh").set_static_mesh(frame_mesh)
    if leaf_mesh:
        door.get_editor_property("DoorLeafMesh").set_static_mesh(leaf_mesh)


def _spawn_enemy(
    name: str,
    body_mesh: unreal.StaticMesh | None,
    ring_mesh: unreal.StaticMesh | None,
    loc: tuple[float, float, float],
    yaw: float = -90.0,
    is_boss: bool = False,
    max_hp: float = 100.0,
    scale: float = 1.0,
    aura_color: tuple[float, float, float] = (0.15, 0.85, 1.0),
) -> None:
    enemy_cls = unreal.load_class(None, "/Script/CrimsonZero.CrimsonEnemyActor")
    if enemy_cls is None:
        return
    enemy = unreal.EditorLevelLibrary.spawn_actor_from_class(
        enemy_cls, unreal.Vector(*loc), _rot(pitch=0.0, yaw=yaw, roll=0.0)
    )
    enemy.set_actor_label(name)
    enemy.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    enemy.set_editor_property("EnemyName", name)
    enemy.set_editor_property("bIsBoss", is_boss)
    enemy.set_editor_property("MaxHealth", float(max_hp))
    if body_mesh:
        enemy.get_editor_property("BodyMesh").set_static_mesh(body_mesh)
    if ring_mesh:
        enemy.get_editor_property("TelegraphRingMesh").set_static_mesh(ring_mesh)
    aura = enemy.get_editor_property("AuraLight")
    if aura is not None:
        aura.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        aura.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
        aura.set_editor_property("intensity", 950.0 if is_boss else 550.0)
        aura.set_editor_property(
            "light_color",
            unreal.Color(int(aura_color[0] * 255), int(aura_color[1] * 255), int(aura_color[2] * 255), 255),
        )


def _spawn_collectible(
    label: str,
    visual_mesh: unreal.StaticMesh | None,
    loc: tuple[float, float, float],
    is_shrine: bool = False,
    shrine_prompt: str = "",
    scale: float = 1.0,
    glow_color: tuple[float, float, float] = (0.15, 0.88, 1.0),
) -> None:
    col_cls = unreal.load_class(None, "/Script/CrimsonZero.CrimsonCollectibleActor")
    if col_cls is None:
        return
    act = unreal.EditorLevelLibrary.spawn_actor_from_class(col_cls, unreal.Vector(*loc), _rot())
    act.set_actor_label(label)
    act.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    act.set_editor_property("bIsTrialShrine", is_shrine)
    if shrine_prompt:
        act.set_editor_property("ShrinePrompt", shrine_prompt)
    if visual_mesh:
        act.get_editor_property("VisualMesh").set_static_mesh(visual_mesh)
    glow = act.get_editor_property("GlowLight")
    if glow is not None:
        glow.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        glow.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
        glow.set_editor_property("intensity", 850.0 if is_shrine else 420.0)
        glow.set_editor_property(
            "light_color",
            unreal.Color(int(glow_color[0] * 255), int(glow_color[1] * 255), int(glow_color[2] * 255), 255),
        )


def _add_hism_scatter(
    label: str,
    sm: unreal.StaticMesh | None,
    transforms: list[unreal.Transform],
    no_collision: bool = False,
) -> None:
    if sm is None or not transforms:
        return
    try:
        holder = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.Actor, unreal.Vector(0, 0, 0), _rot())
        holder.set_actor_label(label)
        sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        handles = sds.k2_gather_subobject_data_for_instance(holder)
        params = unreal.AddNewSubobjectParams()
        params.set_editor_property("parent_handle", handles[0])
        params.set_editor_property("new_class", unreal.HierarchicalInstancedStaticMeshComponent)
        new_handle, _ = sds.add_new_subobject(params)
        hism = sds.k2_find_subobject_data_from_handle(new_handle)
        comp = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(hism)
        if isinstance(comp, unreal.HierarchicalInstancedStaticMeshComponent):
            comp.set_static_mesh(sm)
            if no_collision:
                comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            comp.add_instances(transforms, False)
            return
    except Exception as exc:
        unreal.log_warning(f"[Wave1B] HISM fallback for {label}: {exc}")

    for tf in transforms:
        loc = tf.translation
        rot = tf.rotation.rotator()
        scl = tf.scale3d
        _spawn_sm(sm, (loc.x, loc.y, loc.z), (rot.pitch, rot.yaw, rot.roll), (scl.x, scl.y, scl.z), no_collision=no_collision)


# ==============================================================================
# 5. BUILD THE 3 PLAYABLE MAPS
# ==============================================================================

def build_title_screen_map(assets: dict[str, unreal.Object], mats: dict[str, unreal.MaterialInterface]) -> None:
    map_pkg = "/Game/Maps/L_TitleScreen"
    world = _new_level(map_pkg)
    _set_gamemode(world)
    _spawn_atmosphere(sun_pitch=-24.0, sun_yaw=125.0, sun_color=(1.0, 0.894, 0.722), sun_intensity=6.5)

    _spawn_box((320, 40, -25), (1800, 2600, 50), mats["MI_DarkSlate"], label="TitleTerrace")
    _spawn_sm(assets.get("SM_Stone_Balustrade"), (480, -320, 0), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Academy_Spire"), (1600, -450, -200), scale=(1.1, 1.1, 1.2))
    _spawn_sm(assets.get("SM_Academy_Spire"), (2300, 120, -200), scale=(1.0, 1.0, 1.0))
    _spawn_sm(assets.get("SM_Gothic_Archway"), (750, -260, 0), rot=(0, 18, 0))
    _spawn_sm(assets.get("SM_Mana_SkyString"), (1400, -200, 1150), rot=(0, 20, 0), mat_override=mats["MI_ManaCyan"], no_collision=True)
    _spawn_sm(assets.get("SM_Mana_SkyString"), (1800, -100, 1450), rot=(0, -15, 0), mat_override=mats["MI_ManaViolet"], no_collision=True)
    _spawn_sm(assets.get("SM_Courtyard_Tree"), (520, -240, 0))

    _spawn_sm(assets.get("SM_Tree_CrimsonOak"), (880, 520, 0))
    _spawn_sm(assets.get("SM_Tree_CrimsonOak"), (1250, 820, 0), scale=(1.2, 1.2, 1.2))
    _spawn_sm(assets.get("SM_Tree_Pine"), (1350, 420, 0))
    _spawn_sm(assets.get("SM_Tree_Birch"), (920, 340, 0))
    _spawn_sm(assets.get("SM_Mossy_Boulder"), (620, 380, 0))
    _spawn_sm(assets.get("SM_Cabin_Campfire"), (470, 290, 0))
    _spawn_point_light((470, 290, 90), (1.0, 0.48, 0.14), intensity=1100.0, radius=1100.0, label="TitleCampfireLight")

    _spawn_point_light((10, 130, 220), (1.0, 0.90, 0.74), intensity=950.0, radius=1000.0, label="TitleHeroKeyLight")
    _spawn_point_light((420, -40, 200), (0.18, 0.85, 1.0), intensity=650.0, radius=850.0, label="TitleZeroCyanRim")
    _spawn_point_light((420, 280, 200), (1.0, 0.22, 0.18), intensity=650.0, radius=850.0, label="TitleAriaCrimsonRim")

    for name, sk_key, anim_key, weap_key, loc, yaw in (
        ("TitleHero_Zero", "SK_Zero", "Anim_Zero_Walk", "SM_Zero_BoStaff", (200, 45, 0), -155.0),
        ("TitleHero_Aria", "SK_Aria", "Anim_Aria_Walk", "SM_Crimson_Sword_Standard", (230, 155, 0), -170.0),
    ):
        sk = assets.get(sk_key)
        if sk:
            actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
                unreal.SkeletalMeshActor, unreal.Vector(*loc), _rot(pitch=0.0, yaw=yaw, roll=0.0)
            )
            actor.set_actor_label(name)
            smc = actor.skeletal_mesh_component
            smc.set_skeletal_mesh_asset(sk)
            anim = assets.get(anim_key)
            if anim:
                smc.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
                smc.set_animation(anim)
                smc.set_position(0.35, False)
                smc.play(False)
            weap_sm = assets.get(weap_key)
            if weap_sm:
                _spawn_sm(weap_sm, (loc[0] - 25.0, loc[1] + 28.0, 0.0), rot=(0, yaw, 12.0), label=f"{name}_Weapon")

    # Distant mountain silhouette + ambient VFX
    _spawn_sm(assets.get("SM_Distant_MountainRing"), (600, 0, -200), no_collision=True)
    _spawn_ambient_vfx("Title_Campfire_Embers", "/Game/VFX/NS_Campfire_Embers", (470, 290, 45), (1.0, 0.45, 0.12, 1.0), 0.0)
    _spawn_ambient_vfx("Title_Academy_Motes", "/Game/VFX/NS_Academy_ManaMotes", (550, -180, 140), (0.2, 0.88, 1.0, 1.0), 0.0)

    cam = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.CameraActor, unreal.Vector(-310, 50, 148), _rot(pitch=-5.0, yaw=11.0, roll=0.0)
    )
    cam.set_actor_label("TitleCamera")
    _save_level(map_pkg)


def build_zero_academy_map(assets: dict[str, unreal.Object], mats: dict[str, unreal.MaterialInterface]) -> None:
    map_pkg = "/Game/Maps/L_Zero_Academy"
    world = _new_level(map_pkg)
    _set_gamemode(world)
    _spawn_atmosphere(sun_pitch=-24.0, sun_yaw=125.0, sun_color=(1.0, 0.894, 0.722), sun_intensity=6.5)

    # Zero's Room 9 (800x700x400)
    _spawn_box((0, 0, -10), (800, 700, 20), mats["MI_OakFloor"], label="Room9_Floor")
    _spawn_box((-235, -350, 200), (330, 30, 400), mats["MI_InteriorWall_Limestone"], label="Room9_WallSouth_L")
    _spawn_box((235, -350, 200), (330, 30, 400), mats["MI_InteriorWall_Limestone"], label="Room9_WallSouth_R")
    _spawn_sm(assets.get("SM_Gothic_Archway"), (0, -350, 0), rot=(0, 0, 0), scale=(0.55, 0.55, 0.78), label="Room9_WindowArch")
    _spawn_box((-400, 0, 200), (30, 700, 400), mats["MI_InteriorWall_Limestone"], label="Room9_WallWest")
    _spawn_box((400, 0, 200), (30, 700, 400), mats["MI_InteriorWall_Limestone"], label="Room9_WallEast")
    _spawn_box((-240, 350, 200), (320, 30, 400), mats["MI_InteriorWall_Limestone"], label="Room9_WallNorth_L")
    _spawn_box((240, 350, 200), (320, 30, 400), mats["MI_InteriorWall_Limestone"], label="Room9_WallNorth_R")
    _spawn_box((0, 350, 330), (160, 30, 140), mats["MI_InteriorWall_Limestone"], label="Room9_WallNorth_Top")
    _spawn_box((0, 0, 405), (820, 720, 24), mats["MI_InteriorRoof_DarkSlate"], label="Room9_Ceiling")
    for by in (-180, 0, 180):
        _spawn_sm(assets.get("SM_Room_CeilingBeam"), (0, by, 365), label=f"Room9_Beam_{by}")
    _spawn_sm(assets.get("SM_Gothic_WindowFrame"), (-385, 0, 140), rot=(0, 90, 0), label="Room9_RecessedWindow")
    _spawn_box((0, -334, 10), (760, 14, 20), mats["MI_Limestone"], label="Room9_Baseboard_S")
    _spawn_box((-384, 0, 10), (14, 670, 20), mats["MI_Limestone"], label="Room9_Baseboard_W")
    _spawn_box((384, 0, 10), (14, 670, 20), mats["MI_Limestone"], label="Room9_Baseboard_E")

    _spawn_box((0, 0, 1), (320, 240, 2), mats["MI_CrimsonFabric"], label="Room9_Rug", no_collision=True)
    _spawn_sm(assets.get("SM_Room_Bed"), (-240, -180, 0), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Room_Desk"), (240, -180, 0), rot=(0, -90, 0))
    _spawn_point_light((240, -180, 130), (0.25, 0.88, 1.0), intensity=450.0, radius=650.0, label="DeskManaLamp")
    _spawn_point_light((0, 0, 320), (1.0, 0.82, 0.60), intensity=900.0, radius=950.0, label="Room9_MainWarmLight")
    _spawn_sm(assets.get("SM_Room_Bookshelf"), (-355, 110, 0), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Room_Wardrobe"), (345, 110, 0), rot=(0, -90, 0))
    _spawn_sm(assets.get("SM_Academy_Banner"), (-375, 240, 120), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Academy_Banner"), (375, 240, 120), rot=(0, -90, 0))
    _spawn_sm(assets.get("SM_Zero_BoStaff"), (115, 295, 0), rot=(0, 0, 12))
    for sx in (-210, 210):
        _spawn_sm(assets.get("SM_Wall_Sconce"), (sx, 325, 210), rot=(0, 180, 0))
        _spawn_point_light((sx, 290, 230), (1.0, 0.82, 0.60), intensity=450.0, radius=600.0)

    unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PlayerStart, unreal.Vector(0, -30, 96), _rot(pitch=0.0, yaw=90.0, roll=0.0)
    )
    _spawn_door_portal(
        (0, 350, 0), (0, 0, 0),
        assets.get("SM_Door_Frame"), assets.get("SM_Door_Leaf_Oak"),
        "Open Door to Lumeris Courtyard",
        "Lumeris Academy — Grand Courtyard",
        "/Game/Audio/Music/Exploration/MUS_Exploration_96BPM_Am_Base",
    )

    # Terrace, Balustrades, Stairs & 160m Grand Courtyard
    _spawn_box((0, 950, -25), (1400, 1200, 50), mats["MI_Limestone"], label="Academy_Terrace")
    for by in (600, 1000, 1400):
        _spawn_sm(assets.get("SM_Stone_Balustrade"), (-680, by, 0), rot=(0, 90, 0))
        _spawn_sm(assets.get("SM_Stone_Balustrade"), (680, by, 0), rot=(0, 90, 0))
    for s in range(6):
        _spawn_box((0, 1600 + s * 90, -45 - s * 30), (900, 100, 40), mats["MI_Limestone"], label=f"Terrace_Step_{s}")

    _spawn_box((0, 9800, -245), (16000, 16000, 50), mats["MI_DarkSlate"], label="Courtyard_Floor")
    for idx in range(9):
        fy = 2250.0 + idx * 260.0
        _spawn_box((0, fy, -218), (520 if idx % 2 == 0 else 440, 210, 8), mats["MI_Limestone"], label=f"Courtyard_Flagstone_{idx}")

    _spawn_sm(assets.get("SM_Courtyard_Fountain"), (-950, 2900, -220), scale=(1.1, 1.1, 1.1))
    _spawn_sm(assets.get("SM_Courtyard_Fountain"), (950, 2900, -220), scale=(1.1, 1.1, 1.1))
    _spawn_sm(assets.get("SM_Rank_Crystal_Monument"), (0, 4600, -220), scale=(1.5, 1.5, 1.5), label="RankCrystalMonument")
    _spawn_point_light((0, 4600, 450), (0.15, 0.85, 1.0), intensity=2500.0, radius=3200.0)

    # 4 Rift Sentinels + 1 Rift Warden Mini-Boss + 8 Resonance Shards + 1 Trial Shrine
    sm_sentinel = assets.get("SM_Rift_Sentinel")
    sm_ring = assets.get("SM_Telegraph_Ring")
    sm_shard = assets.get("SM_Resonance_Shard")
    for idx, (ex, ey) in enumerate(((-520, 2850), (520, 2850), (-680, 3450), (680, 3450))):
        _spawn_enemy(f"Rift Sentinel {idx + 1}", sm_sentinel, sm_ring, (ex, ey, -220), yaw=-90.0, is_boss=False, max_hp=100.0, scale=1.0, aura_color=(0.15, 0.85, 1.0))
    _spawn_enemy("Rift Warden", sm_sentinel, sm_ring, (0, 4050, -110), yaw=-90.0, is_boss=True, max_hp=240.0, scale=1.45, aura_color=(0.75, 0.25, 1.0))

    for idx, pt in enumerate((
        (0, 750, 45), (-320, 1200, 45), (320, 1200, 45), (0, 2400, -165),
        (-950, 3100, -165), (950, 3100, -165), (-450, 3850, -165), (450, 3850, -165),
    )):
        _spawn_collectible(f"Academy_Shard_{idx + 1}", sm_shard, pt, is_shrine=False, scale=1.0, glow_color=(0.15, 0.88, 1.0))
    _spawn_collectible(
        "Academy_Trial_Shrine", assets.get("SM_Rank_Crystal_Monument"), (-380, 2500, -180),
        is_shrine=True, shrine_prompt="Activate Academy Trial Shrine (Heal & Reset Wave)", scale=0.32, glow_color=(0.3, 0.95, 1.0),
    )

    # 3 Lore Pedestals + 1 Fast-Travel Portal
    sm_pedestal = assets.get("SM_Lore_Pedestal")
    sm_portal = assets.get("SM_Waystone_Portal")
    _spawn_lore_actor(
        "Lore_Academy_01", sm_pedestal, (240, -100, 0), yaw=-90.0,
        lore_id="ACADEMY_01",
        lore_title="Room 9 — The Rank None Dossier",
        lore_body="Zero's combat evaluation remains sealed by the Lumeris High Council. Though his mana signature registers as Rank None, his precision timing allows him to sever enemy spell-forms mid-cast.",
        interact_prompt="Press [E] — Read Room 9 Dossier",
    )
    _spawn_lore_actor(
        "Lore_Academy_02", sm_pedestal, (380, 1050, 0), yaw=-90.0,
        lore_id="ACADEMY_02",
        lore_title="Lumeris Sky-Strings & Mana Cancellation",
        lore_body="The luminous sky-strings suspended above the Grand Courtyard stabilize the Academy's rift wards. Striking an enemy during their crimson telegraph window triggers a resonant Mana-Cancellation Counter.",
        interact_prompt="Press [E] — Read Sky-Strings Codex",
    )
    _spawn_lore_actor(
        "Lore_Academy_03", sm_pedestal, (520, 2550, -220), yaw=-90.0,
        lore_id="ACADEMY_03",
        lore_title="Echoes of the Crimson Sword",
        lore_body="Reports from the outer Crimson Forest speak of a scarlet blade that resonates with combat rhythm. When its bearer's Resonance peaks, the weapon awakens in pure crimson flame.",
        interact_prompt="Press [E] — Read Crimson Sword Archive",
    )
    _spawn_lore_actor(
        "Portal_Academy_To_Forest", sm_portal, (980, 3650, -220), yaw=-90.0,
        is_portal=True, target_map="/Game/Maps/L_Aria_Forest",
        interact_prompt="Press [E] — Fast Travel to Crimson Forest",
        light_color=(1.0, 0.45, 0.16),
    )

    spire_coords = [
        (-4200, 3600), (4200, 3600), (-5500, 7600), (5500, 7600),
        (-5500, 11800), (5500, 11800), (-3800, 15200), (3800, 15200),
    ]
    for sx, sy in spire_coords:
        _spawn_sm(assets.get("SM_Academy_Spire"), (sx, sy, -220), scale=(1.2, 1.2, 1.2))
        _spawn_sm(assets.get("SM_Mana_SkyString"), (sx * 0.5, sy, 2200), rot=(0, 0, 0), scale=(2.5, 1.5, 1.5), mat_override=mats["MI_ManaCyan"], no_collision=True)
    for sy in (3600, 7600, 11800, 15200):
        _spawn_sm(assets.get("SM_Mana_SkyString"), (0, sy, 2600), rot=(0, 0, 0), scale=(3.6, 1.5, 1.5), mat_override=mats["MI_ManaViolet"], no_collision=True)

    for cy in range(2600, 14500, 1800):
        _spawn_sm(assets.get("SM_Gothic_Archway"), (-2600, cy, -220), rot=(0, 90, 0))
        _spawn_sm(assets.get("SM_Gothic_Archway"), (2600, cy, -220), rot=(0, 90, 0))
        _spawn_sm(assets.get("SM_Courtyard_Tree"), (-1800, cy, -220))
        _spawn_sm(assets.get("SM_Courtyard_Tree"), (1800, cy, -220))
        _spawn_sm(assets.get("SM_Courtyard_Lantern"), (-1100, cy, -220))
        _spawn_sm(assets.get("SM_Courtyard_Lantern"), (1100, cy, -220))

    # Distant Mountain Ring + 6 Outer Spire Silhouettes (R=135m..190m) + Ambient Mana Motes
    _spawn_sm(assets.get("SM_Distant_MountainRing"), (0, 4000, -240), no_collision=True)
    for i in range(6):
        ang = math.radians(i * 60.0 + 25.0)
        dist = 14500.0 + (i % 2) * 3500.0
        _spawn_sm(assets.get("SM_Academy_Spire"), (math.cos(ang) * dist, 6000.0 + math.sin(ang) * dist, -240), scale=(1.5, 1.5, 1.6))
    for mx, my, mz in ((0, 4600, 140), (-950, 2900, 40), (950, 2900, 40), (0, 2800, 60)):
        _spawn_ambient_vfx(f"Academy_ManaMotes_{mx}_{my}", "/Game/VFX/NS_Academy_ManaMotes", (mx, my, mz), (0.25, 0.85, 1.0, 1.0), 0.0)

    _save_level(map_pkg)


def build_aria_forest_map(assets: dict[str, unreal.Object], mats: dict[str, unreal.MaterialInterface]) -> None:
    map_pkg = "/Game/Maps/L_Aria_Forest"
    world = _new_level(map_pkg)
    _set_gamemode(world)
    _spawn_atmosphere(sun_pitch=-24.0, sun_yaw=55.0, sun_color=(1.0, 0.894, 0.722), sun_intensity=6.5)

    _spawn_sm(assets.get("SM_Forest_Terrain"), (0, 0, 0), label="CrimsonForest_Terrain")
    _spawn_box((2800, 0, -110), (1400, 56000, 20), mats["M_CZ_Water_Animated"], label="Forest_StreamWater")
    _spawn_sm(assets.get("SM_Wood_Bridge"), (2800, 2200, -40), rot=(0, 0, 0), label="Forest_StreamBridge")

    # Stacked-Log Woodland Cabin raised (+16 cm) so ZERO forest grass pokes through floor
    cz = 16.0
    _spawn_box((0, 0, cz - 10.0), (760, 660, 20), mats["MI_OakFloor"], label="Cabin_Floor")
    _spawn_sm(assets.get("SM_Cabin_LogWall_Full"), (0, -325, cz), rot=(0, 0, 0), mat_override=mats["MI_InteriorWall_Timber"], label="Cabin_WallSouth")
    _spawn_sm(assets.get("SM_Cabin_LogWall_Window"), (-375, 0, cz), rot=(0, 90, 0), mat_override=mats["MI_InteriorWall_Timber"], label="Cabin_WallWest")
    _spawn_sm(assets.get("SM_Cabin_LogWall_Window"), (375, 0, cz), rot=(0, 90, 0), mat_override=mats["MI_InteriorWall_Timber"], label="Cabin_WallEast")
    _spawn_sm(assets.get("SM_Cabin_LogWall_Door"), (0, 325, cz), rot=(0, 0, 0), mat_override=mats["MI_InteriorWall_Timber"], label="Cabin_WallNorth")
    _spawn_sm(assets.get("SM_Cabin_Chimney"), (-430, -180, cz), label="Cabin_Chimney")
    _spawn_box((0, -185, 430 + cz), (780, 420, 22), mats["MI_InteriorRoof_Timber"], rot=(0, 0, -20.0), label="Cabin_Roof_W")
    _spawn_box((0, 185, 430 + cz), (780, 420, 22), mats["MI_InteriorRoof_Timber"], rot=(0, 0, 20.0), label="Cabin_Roof_E")
    # Overhanging eaves & timber porch support columns
    _spawn_box((0, -390, 355 + cz), (820, 40, 18), mats["MI_CabinTimber"], label="Cabin_Eave_S")
    _spawn_box((0, 390, 355 + cz), (820, 40, 18), mats["MI_CabinTimber"], label="Cabin_Eave_N")
    _spawn_box((-185, 650, cz + 120), (22, 22, 240), mats["MI_CabinTimber"], label="Cabin_PorchCol_W")
    _spawn_box((185, 650, cz + 120), (22, 22, 240), mats["MI_CabinTimber"], label="Cabin_PorchCol_E")
    # Hearth glow inside cabin by chimney
    _spawn_point_light((-335, -180, cz + 35), (1.0, 0.44, 0.12), intensity=650.0, radius=450.0, label="CabinHearthLight")
    _spawn_ambient_vfx("Cabin_Hearth_Embers", "/Game/VFX/NS_Campfire_Embers", (-335, -180, cz + 25), (1.0, 0.45, 0.10, 1.0), 0.0)

    _spawn_box((0, 0, cz + 1.5), (300, 220, 2), mats["MI_CrimsonFabric"], label="Cabin_WovenRug", no_collision=True)
    _spawn_sm(assets.get("SM_Cabin_Cot"), (-210, -180, cz), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Cabin_Table"), (150, 90, cz), rot=(0, 20, 0))
    _spawn_point_light((150, 90, 120 + cz), (1.0, 0.72, 0.40), intensity=550.0, radius=750.0, label="CabinLanternLight")
    _spawn_point_light((0, 0, 300 + cz), (1.0, 0.82, 0.60), intensity=850.0, radius=900.0, label="CabinMainWarmLight")
    _spawn_sm(assets.get("SM_Cabin_Crate"), (250, -210, cz))
    _spawn_sm(assets.get("SM_Cabin_Barrel"), (260, -110, cz))
    # Weapon rack & Crimson Swords moved to (-210, 160, 16) in clear interior sightline
    _spawn_sm(assets.get("SM_Cabin_WeaponRack"), (-210, 160, cz), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Crimson_Sword_Standard"), (-195, 125, 65 + cz), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Crimson_Sword_Awakened"), (-195, 195, 65 + cz), rot=(0, 90, 0))
    _spawn_sm(assets.get("SM_Crimson_Amulet"), (135, 80, 82 + cz))

    unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PlayerStart, unreal.Vector(0, -30, 112), _rot(pitch=0.0, yaw=90.0, roll=0.0)
    )
    _spawn_door_portal(
        (0, 325, cz), (0, 0, 0),
        assets.get("SM_Door_Frame"), assets.get("SM_Cabin_Door_Timber"),
        "Open Door to Crimson Forest",
        "Crimson Forest — Ember Clearing",
        "/Game/Audio/Music/Tension/MUS_Forest_104BPM_Em_Base",
    )

    _spawn_box((0, 500, cz - 10.0), (420, 350, 20), mats["MI_CabinTimber"], label="Cabin_Porch")
    _spawn_box((0, 710, 4.0), (240, 90, 8), mats["MI_CabinTimber"], label="Cabin_PorchStep")
    _spawn_sm(assets.get("SM_Cabin_Campfire"), (220, 880, 0), label="Cabin_Campfire")
    _spawn_point_light((220, 880, 90), (1.0, 0.42, 0.10), intensity=1400.0, radius=1300.0, label="CampfireLight")

    for idx in range(10):
        px = math.sin(idx * 0.45) * 140.0
        py = 760.0 + idx * 210.0
        _spawn_box((px, py, 2), (140, 130, 8), mats["MI_MossyRock"] if idx % 2 else mats["MI_Limestone"], rot=(0, idx * 14.0, 0), label=f"Forest_SteppingStone_{idx}")

    # 4 Corrupted Forest Stalkers + 1 Crimson Grove Guardian + 8 Shards + 1 Waystone Shrine
    sm_stalker = assets.get("SM_Forest_Stalker")
    sm_ring = assets.get("SM_Telegraph_Ring")
    sm_shard = assets.get("SM_Resonance_Shard")
    for idx, (ex, ey, ez) in enumerate(((-420, 1450, 0), (480, 1650, 0), (-620, 2100, 20), (620, 2150, 20))):
        _spawn_enemy(f"Corrupted Stalker {idx + 1}", sm_stalker, sm_ring, (ex, ey, ez), yaw=-90.0, is_boss=False, max_hp=100.0, scale=1.0, aura_color=(1.0, 0.35, 0.10))
    _spawn_enemy("Crimson Grove Guardian", sm_stalker, sm_ring, (-750, 2550, 80), yaw=-90.0, is_boss=True, max_hp=240.0, scale=1.45, aura_color=(1.0, 0.16, 0.12))

    for idx, pt in enumerate((
        (0, 560, 55), (-180, 1100, 55), (260, 1250, 55), (0, 1750, 55),
        (-480, 2250, 65), (540, 2350, 65), (-820, 2850, 95), (1200, 2700, 65),
    )):
        _spawn_collectible(f"Forest_Shard_{idx + 1}", sm_shard, pt, is_shrine=False, scale=1.0, glow_color=(1.0, 0.65, 0.18))
    _spawn_collectible(
        "Forest_Waystone_Shrine", sm_shard, (-240, 880, 30),
        is_shrine=True, shrine_prompt="Activate Forest Waystone Shrine (Heal & Reset Wave)", scale=1.8, glow_color=(1.0, 0.42, 0.14),
    )

    # 3 Lore Pedestals + 1 Fast-Travel Portal
    sm_pedestal = assets.get("SM_Lore_Pedestal")
    sm_portal = assets.get("SM_Waystone_Portal")
    _spawn_lore_actor(
        "Lore_Forest_01", sm_pedestal, (220, 200, cz), yaw=-110.0,
        lore_id="FOREST_01",
        lore_title="Aria's Field Notes — The Crimson Amulet",
        lore_body="Day 14: The Crimson Amulet pulses faster whenever the Rift Stalkers gather near the old stone arches. Keeping on the beat charges Resonance far quicker than brute force.",
        interact_prompt="Press [E] — Read Aria's Field Notes",
        light_color=(1.0, 0.55, 0.22),
    )
    _spawn_lore_actor(
        "Lore_Forest_02", sm_pedestal, (380, 1050, 0), yaw=-90.0,
        lore_id="FOREST_02",
        lore_title="The Awakened Blade",
        lore_body="When Resonance exceeds sixty percent, pressing [R] unleashes Crimson Awakening—transforming Aria's blade, amplifying her speed, and tearing through staggered foes.",
        interact_prompt="Press [E] — Read Awakened Blade Chronicle",
        light_color=(1.0, 0.42, 0.18),
    )
    _spawn_lore_actor(
        "Lore_Forest_03", sm_pedestal, (-520, 2100, 0), yaw=65.0,
        lore_id="FOREST_03",
        lore_title="Where the Forest Meets the Rift",
        lore_body="Beneath the Crimson Grove's golden canopy, ancient waystones still link directly to Lumeris Academy's Grand Courtyard—waiting for a resonance-attuned traveler.",
        interact_prompt="Press [E] — Read Ancient Waystone Inscription",
        light_color=(1.0, 0.60, 0.20),
    )
    _spawn_lore_actor(
        "Portal_Forest_To_Academy", sm_portal, (880, 2350, 0), yaw=-90.0,
        is_portal=True, target_map="/Game/Maps/L_Zero_Academy",
        interact_prompt="Press [E] — Fast Travel to Lumeris Academy",
        light_color=(0.25, 0.85, 1.0),
    )

    _spawn_sm(assets.get("SM_Ancient_Ruin_Arch"), (-800, 2200, 0), rot=(0, 25, 0))
    _spawn_sm(assets.get("SM_Ancient_Ruin_Arch"), (1400, 4800, 80), rot=(0, -20, 0))
    _spawn_sm(assets.get("SM_Ancient_Ruin_Arch"), (-2600, 3200, 40), rot=(0, 55, 0))

    # HISM Botanical Forest Scatter (trees, grass tufts, ferns, boulders, fallen logs)
    rng = random.Random(1337)

    def gen_tfs(count: int, min_r: float, max_r: float, min_s: float, max_s: float) -> list[unreal.Transform]:
        tfs = []
        for _ in range(count):
            ang = rng.uniform(0.0, math.tau)
            dist = rng.uniform(min_r, max_r)
            x, y = math.cos(ang) * dist, math.sin(ang) * dist
            clearing = max(0.0, min(1.0, (dist - 1800.0) / 2600.0))
            xm, ym = x * 0.01, y * 0.01
            z_m = (math.sin(xm * 0.025) * math.cos(ym * 0.022) * 3.8 + math.sin(xm * 0.06 + 1.2) * math.sin(ym * 0.055) * 1.4) * clearing
            z_m += max(0.0, (dist * 0.01 - 165.0) / 135.0) ** 1.7 * 48.0
            s = rng.uniform(min_s, max_s)
            tfs.append(unreal.Transform(
                unreal.Vector(x, y, z_m * 100.0 - 20.0),
                _rot(0.0, rng.uniform(0.0, 360.0), 0.0),
                unreal.Vector(s, s, s * rng.uniform(0.9, 1.15)),
            ))
        return tfs

    _add_hism_scatter("HISM_Pines", assets.get("SM_Tree_Pine"), gen_tfs(150, 2000.0, 22000.0, 0.85, 1.40))
    _add_hism_scatter("HISM_CrimsonOaks", assets.get("SM_Tree_CrimsonOak"), gen_tfs(130, 1900.0, 20000.0, 0.85, 1.35))
    _add_hism_scatter("HISM_Birches", assets.get("SM_Tree_Birch"), gen_tfs(95, 1850.0, 18000.0, 0.85, 1.25))
    _add_hism_scatter("HISM_GrassTufts", assets.get("SM_Grass_Tuft"), gen_tfs(900, 900.0, 11000.0, 0.9, 1.6), no_collision=True)
    _add_hism_scatter("HISM_Ferns", assets.get("SM_Fern_Cluster"), gen_tfs(160, 1100.0, 12000.0, 0.8, 1.5), no_collision=True)
    _add_hism_scatter("HISM_Boulders", assets.get("SM_Mossy_Boulder"), gen_tfs(48, 1600.0, 16000.0, 0.7, 1.7))
    _add_hism_scatter("HISM_FallenLogs", assets.get("SM_Fallen_Log"), gen_tfs(24, 1800.0, 12000.0, 0.9, 1.3))

    # Distant Mountain Ring + Campfire Embers & Forest Sun Motes
    _spawn_sm(assets.get("SM_Distant_MountainRing"), (0, 0, -50), no_collision=True)
    _spawn_ambient_vfx("Forest_Campfire_Embers", "/Game/VFX/NS_Campfire_Embers", (220, 880, 45), (1.0, 0.45, 0.10, 1.0), 0.0)
    for mx, my, mz in ((0, 1400, 110), (-800, 2200, 150), (1400, 2600, 140)):
        _spawn_ambient_vfx(f"Forest_SunMotes_{mx}_{my}", "/Game/VFX/NS_Forest_SunMotes", (mx, my, mz), (1.0, 0.85, 0.42, 1.0), 0.0)

    _save_level(map_pkg)


def main() -> None:
    unreal.log("[Wave1B] Importing PBR Textures...")
    textures = import_all_textures()

    unreal.log("[Wave1B] Building Compiled PBR & Botanical Master Materials...")
    mats = build_materials(textures)

    unreal.log("[Wave1B] Creating Niagara VFX Systems...")
    build_niagara_vfx()

    unreal.log("[Wave1B] Importing Characters, Weapons, Audio & High-Detail Kits...")
    assets = import_all_assets(mats)

    unreal.log("[Wave1B] Building /Game/Maps/L_TitleScreen...")
    build_title_screen_map(assets, mats)

    unreal.log("[Wave1B] Building /Game/Maps/L_Zero_Academy...")
    build_zero_academy_map(assets, mats)

    unreal.log("[Wave1B] Building /Game/Maps/L_Aria_Forest...")
    build_aria_forest_map(assets, mats)

    unreal.log("[Wave1B] High-fidelity playable worlds built & saved!")


if __name__ == "__main__":
    main()
