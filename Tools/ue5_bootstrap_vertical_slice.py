"""Headless UE 5.8 Bootstrapper for Crimson Zero Vertical Slice.

Creates:
  1. /Game/Materials/MPC_DitherOcclusion (MaterialParameterCollection)
  2. /Game/Materials/MF_CrimsonDitherOcclusion (MaterialFunction with DitherTemporalAA opacity mask)
  3. /Game/Audio/Submixes/{SMX_Master, SMX_Music, SMX_SFX, SMX_Voice}
  4. /Game/Audio/MetaSounds/MS_CrimsonZeroMusic (MetaSound Source via MetaSoundBuilderSubsystem)

Run headless via UnrealEditor-Cmd.exe:
  UnrealEditor-Cmd.exe CrimsonZero.uproject -run=pythonscript -script="Tools/ue5_bootstrap_vertical_slice.py"
"""
from __future__ import annotations

import json
import unreal

PKG_MAT = "/Game/Materials"
PKG_AUDIO = "/Game/Audio"
PKG_SUBMIX = "/Game/Audio/Submixes"
PKG_METASOUNDS = "/Game/Audio/MetaSounds"


def _ensure_dir(pkg: str) -> None:
    if not unreal.EditorAssetLibrary.does_directory_exist(pkg):
        unreal.EditorAssetLibrary.make_directory(pkg)


def create_mpc_dither_occlusion() -> unreal.MaterialParameterCollection:
    full = f"{PKG_MAT}/MPC_DitherOcclusion"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        return unreal.EditorAssetLibrary.load_asset(full)

    _ensure_dir(PKG_MAT)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mpc = tools.create_asset(
        "MPC_DitherOcclusion",
        PKG_MAT,
        unreal.MaterialParameterCollection,
        unreal.MaterialParameterCollectionFactoryNew(),
    )

    def vec(name: str, val: tuple[float, float, float, float]):
        p = unreal.CollectionVectorParameter()
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", unreal.LinearColor(*val))
        return p

    def scl(name: str, val: float):
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", float(val))
        return p

    mpc.set_editor_property(
        "vector_parameters",
        [
            vec("CameraPos", (0.0, 240.0, 145.0, 1.0)),
            vec("TargetPos", (0.0, 0.0, 75.0, 1.0)),
        ],
    )
    mpc.set_editor_property(
        "scalar_parameters",
        [
            scl("CutawayRadius", 85.0),
            scl("FadeSoftness", 45.0),
            scl("MinOpacity", 0.14),
            scl("CutawayEnabled", 1.0),
        ],
    )
    unreal.EditorAssetLibrary.save_loaded_asset(mpc)
    return mpc


def create_mf_crimson_dither_occlusion(
    mpc_dither: unreal.MaterialParameterCollection,
) -> unreal.MaterialFunction:
    full = f"{PKG_MAT}/MF_CrimsonDitherOcclusion"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        return unreal.EditorAssetLibrary.load_asset(full)

    _ensure_dir(PKG_MAT)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mf = tools.create_asset(
        "MF_CrimsonDitherOcclusion",
        PKG_MAT,
        unreal.MaterialFunction,
        unreal.MaterialFunctionFactoryNew(),
    )
    mel = unreal.MaterialEditingLibrary

    def make_in(name: str, default_val: float, y: int):
        inp = mel.create_material_expression_in_function(mf, unreal.MaterialExpressionFunctionInput, -920, y)
        inp.set_editor_property("input_name", name)
        inp.set_editor_property("input_type", unreal.FunctionInputType.FUNCTION_INPUT_SCALAR)
        inp.set_editor_property("use_preview_value_as_default", True)
        c_def = mel.create_material_expression_in_function(mf, unreal.MaterialExpressionConstant, -1120, y)
        c_def.set_editor_property("r", float(default_val))
        mel.connect_material_expressions(c_def, "", inp, "Preview")
        return inp

    in_wall_alpha = make_in("WallFadeAlpha", 1.0, -240)
    in_strength = make_in("CutawayStrength", 1.0, -100)

    def mpc_param(pname: str, y: int):
        node = mel.create_material_expression_in_function(mf, unreal.MaterialExpressionCollectionParameter, -920, y)
        node.set_editor_property("collection", mpc_dither)
        node.set_editor_property("parameter_name", pname)
        return node

    wpos = mel.create_material_expression_in_function(mf, unreal.MaterialExpressionWorldPosition, -920, 40)
    cam_pos = mpc_param("CameraPos", 160)
    tgt_pos = mpc_param("TargetPos", 280)
    radius = mpc_param("CutawayRadius", 400)
    soft = mpc_param("FadeSoftness", 520)
    min_op = mpc_param("MinOpacity", 640)
    enabled = mpc_param("CutawayEnabled", 760)

    custom = mel.create_material_expression_in_function(mf, unreal.MaterialExpressionCustom, -520, 220)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom.set_editor_property(
        "code",
        """
float3 A = CamPos.xyz;
float3 B = TgtPos.xyz;
float3 AB = B - A;
float lenSq = max(dot(AB, AB), 1.0);
float t = clamp(dot(WorldPos - A, AB) / lenSq, 0.0, 1.0);
float3 closest = A + AB * t;
float dist = length(WorldPos - closest);
float inFront = step(t, 0.90);
float radial = smoothstep(Radius, Radius + max(Softness, 1.0), dist);
float capsule = lerp(1.0, lerp(MinOp, 1.0, radial), inFront * Enabled * Strength);
return saturate(capsule * WallAlpha);
""".strip(),
    )

    custom_inputs = []
    for in_name in ("WorldPos", "CamPos", "TgtPos", "Radius", "Softness", "MinOp", "Enabled", "WallAlpha", "Strength"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", in_name)
        custom_inputs.append(ci)
    custom.set_editor_property("inputs", custom_inputs)

    mel.connect_material_expressions(wpos, "", custom, "WorldPos")
    mel.connect_material_expressions(cam_pos, "", custom, "CamPos")
    mel.connect_material_expressions(tgt_pos, "", custom, "TgtPos")
    mel.connect_material_expressions(radius, "", custom, "Radius")
    mel.connect_material_expressions(soft, "", custom, "Softness")
    mel.connect_material_expressions(min_op, "", custom, "MinOp")
    mel.connect_material_expressions(enabled, "", custom, "Enabled")
    mel.connect_material_expressions(in_wall_alpha, "", custom, "WallAlpha")
    mel.connect_material_expressions(in_strength, "", custom, "Strength")

    out = mel.create_material_expression_in_function(mf, unreal.MaterialExpressionFunctionOutput, 160, 220)
    out.set_editor_property("output_name", "OpacityMask")

    # Wire capsule alpha through DitherTemporalAA for masked opacity output
    dither_cls = getattr(unreal, "MaterialExpressionDitherTemporalAA", None)
    wired_dither = False
    if dither_cls is not None:
        try:
            dither_node = mel.create_material_expression_in_function(mf, dither_cls, -180, 220)
            for pin_name in ("Alpha Threshold", "AlphaThreshold", "Alpha"):
                if mel.connect_material_expressions(custom, "", dither_node, pin_name):
                    wired_dither = True
                    break
            if wired_dither:
                mel.connect_material_expressions(dither_node, "", out, "")
        except Exception as exc:
            unreal.log_warning(f"[Bootstrap] DitherTemporalAA wiring fallback: {exc}")
            wired_dither = False

    if not wired_dither:
        mel.connect_material_expressions(custom, "", out, "")

    mel.update_material_function(mf)
    unreal.EditorAssetLibrary.save_loaded_asset(mf)
    return mf


def create_submixes() -> dict[str, unreal.SoundSubmix]:
    _ensure_dir(PKG_SUBMIX)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    factory = unreal.SoundSubmixFactory()

    def make_smx(name: str) -> unreal.SoundSubmix:
        full = f"{PKG_SUBMIX}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(full):
            return unreal.EditorAssetLibrary.load_asset(full)
        smx = tools.create_asset(name, PKG_SUBMIX, unreal.SoundSubmix, factory)
        unreal.EditorAssetLibrary.save_loaded_asset(smx)
        return smx

    return {
        "master": make_smx("SMX_Master"),
        "music": make_smx("SMX_Music"),
        "sfx": make_smx("SMX_SFX"),
        "voice": make_smx("SMX_Voice"),
    }


def create_starter_metasound(submixes: dict[str, unreal.SoundSubmix]) -> dict[str, object]:
    _ensure_dir(PKG_METASOUNDS)
    ms_path = f"{PKG_METASOUNDS}/MS_CrimsonZeroMusic"
    if unreal.EditorAssetLibrary.does_asset_exist(ms_path):
        return {"metasound": ms_path, "created": True, "already_existed": True}

    ms_sub = unreal.get_engine_subsystem(unreal.MetaSoundBuilderSubsystem)
    ms_ed = unreal.get_editor_subsystem(unreal.MetaSoundEditorSubsystem)

    builder, on_play_out, _on_fin_in, audio_out_inputs, _res = ms_sub.create_source_builder(
        "MS_CrimsonZeroMusic_Builder",
        unreal.MetaSoundOutputAudioFormat.STEREO,
        False,
    )

    lit_one, _ = ms_sub.create_float_meta_sound_literal(1.0)
    lit_zero, _ = ms_sub.create_float_meta_sound_literal(0.0)
    lit_state, _ = ms_sub.create_int_meta_sound_literal(1)

    builder.add_graph_input_node("StateIndex", "Int32", lit_state, False)
    builder.add_graph_input_node("CombatIntensity", "Float", lit_zero, False)
    try:
        builder.add_graph_input_node("Trigger_StateSwap", "Trigger", unreal.MetasoundFrontendLiteral(), False)
    except Exception as exc:
        unreal.log_warning(f"[Bootstrap] Trigger_StateSwap input note: {exc}")

    in_base, _ = builder.add_graph_input_node("LayerGain_Base", "Float", lit_one, False)
    builder.add_graph_input_node("LayerGain_Drums", "Float", lit_zero, False)
    builder.add_graph_input_node("LayerGain_Bass", "Float", lit_zero, False)
    builder.add_graph_input_node("LayerGain_Lead", "Float", lit_zero, False)

    # Wire a stereo Wave Player -> Multiply (Audio by Float) -> Audio Out so the graph is valid
    try:
        wp_cls = unreal.MetasoundFrontendClassName(namespace="UE", name="Wave Player", variant="Stereo")
        wp_node, wp_res = builder.add_node_by_class_name(wp_cls, 1)
        if wp_res == unreal.MetaSoundBuilderResult.SUCCEEDED:
            wp_play_in, _ = builder.find_node_input_by_name(wp_node, "Play")
            wp_loop_in, _ = builder.find_node_input_by_name(wp_node, "Loop")
            lit_true, _ = ms_sub.create_bool_meta_sound_literal(True)
            builder.set_node_input_default(wp_loop_in, lit_true)
            builder.connect_nodes(on_play_out, wp_play_in)

            wp_out_l, _ = builder.find_node_output_by_name(wp_node, "Out Left")
            wp_out_r, _ = builder.find_node_output_by_name(wp_node, "Out Right")

            mul_a_cls = unreal.MetasoundFrontendClassName(namespace="UE", name="Multiply", variant="Audio by Float")
            mul_l, _ = builder.add_node_by_class_name(mul_a_cls, 1)
            mul_r, _ = builder.add_node_by_class_name(mul_a_cls, 1)
            for mnode, src_out, dst_idx in ((mul_l, wp_out_l, 0), (mul_r, wp_out_r, 1)):
                in_aud, _ = builder.find_node_input_by_name(mnode, "PrimaryOperand")
                in_flt, _ = builder.find_node_input_by_name(mnode, "AdditionalOperands")
                m_out, _ = builder.find_node_output_by_name(mnode, "Out")
                builder.connect_nodes(src_out, in_aud)
                builder.connect_nodes(in_base, in_flt)
                if dst_idx < len(audio_out_inputs):
                    builder.connect_nodes(m_out, audio_out_inputs[dst_idx])
    except Exception as exc:
        unreal.log_warning(f"[Bootstrap] MetaSound node wiring note: {exc}")

    _doc, build_res = ms_ed.build_to_asset(builder, "CrimsonZero", "MS_CrimsonZeroMusic", PKG_METASOUNDS, None)
    ms_asset = unreal.EditorAssetLibrary.load_asset(ms_path)
    if ms_asset:
        ms_asset.set_editor_property("sound_submix_object", submixes["music"])
        unreal.EditorAssetLibrary.save_loaded_asset(ms_asset)

    return {
        "metasound": ms_path,
        "created": unreal.EditorAssetLibrary.does_asset_exist(ms_path),
        "build_result": str(build_res),
    }


def run() -> dict[str, object]:
    mpc = create_mpc_dither_occlusion()
    mf = create_mf_crimson_dither_occlusion(mpc)
    submixes = create_submixes()
    ms_info = create_starter_metasound(submixes)
    return {
        "ok": True,
        "mpc": mpc.get_path_name() if mpc else None,
        "material_function": mf.get_path_name() if mf else None,
        "submixes": sorted(submixes.keys()),
        **ms_info,
    }


if __name__ == "__main__":
    print(json.dumps(run(), indent=2))
