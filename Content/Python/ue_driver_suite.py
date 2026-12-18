"""Deterministic Unreal Engine 5.6/5.8 Editor helpers for visual verification & fast look-dev.

Runs strictly on the Unreal Editor Game Thread via ``antigravity_ue_bridge.py``.
Prioritizes fast-iteration primitives (Dynamic Material Instances, Material Parameter
Collections, Post-Process Volumes, Driver cameras/poses) and never edits Master Material graphs.
"""
from __future__ import annotations

import glob
import os
import re
from typing import Any

import unreal


def _get_editor_subsystem(cls_name: str) -> Any:
    cls = getattr(unreal, cls_name, None)
    if cls is None:
        return None
    try:
        return unreal.get_editor_subsystem(cls)
    except Exception:
        return None


def _get_world() -> Any:
    sub = _get_editor_subsystem("UnrealEditorSubsystem")
    if sub is not None:
        for fn in ("get_game_world", "get_editor_world"):
            getter = getattr(sub, fn, None)
            if callable(getter):
                w = getter()
                if w is not None:
                    return w
    try:
        return unreal.EditorLevelLibrary.get_editor_world()
    except Exception:
        return None


def _get_all_actors() -> list[Any]:
    sub = _get_editor_subsystem("EditorActorSubsystem")
    if sub is not None and hasattr(sub, "get_all_level_actors"):
        return list(sub.get_all_level_actors())
    return list(unreal.EditorLevelLibrary.get_all_level_actors())


def _find_actor(name_or_label: str) -> Any:
    if not name_or_label:
        return None
    needle = name_or_label.strip().lower()
    actors = _get_all_actors()
    for a in actors:
        if a.get_actor_label().lower() == needle or a.get_name().lower() == needle:
            return a
    for a in actors:
        if needle in a.get_actor_label().lower() or needle in a.get_name().lower():
            return a
    return None


def _pick_subject_actor(target_actor: str = "") -> Any:
    if target_actor:
        found = _find_actor(target_actor)
        if found is not None:
            return found
    for a in _get_all_actors():
        cls_name = a.get_class().get_name()
        if "SkeletalMesh" in cls_name or "Character" in cls_name:
            return a
    for a in _get_all_actors():
        if a.get_components_by_class(unreal.MeshComponent):
            lbl = a.get_actor_label().lower()
            if "floor" not in lbl and "sky" not in lbl:
                return a
    return None


def _set_viewport_camera(loc: unreal.Vector, target: unreal.Vector) -> dict[str, Any]:
    rot = unreal.MathLibrary.find_look_at_rotation(loc, target)
    sub = _get_editor_subsystem("UnrealEditorSubsystem")
    if sub is not None and hasattr(sub, "set_level_viewport_camera_info"):
        sub.set_level_viewport_camera_info(loc, rot)
    else:
        unreal.EditorLevelLibrary.set_level_viewport_camera_info(loc, rot)
    return {
        "location": [round(loc.x, 3), round(loc.y, 3), round(loc.z, 3)],
        "rotation": [round(rot.pitch, 3), round(rot.yaw, 3), round(rot.roll, 3)],
        "target": [round(target.x, 3), round(target.y, 3), round(target.z, 3)],
    }


def _place_test_cam(preset: str, target_actor: str = "", distance_scale: float = 1.0, yaw_deg: float = 0.0) -> dict[str, Any]:
    import math

    actor = _pick_subject_actor(target_actor)
    if actor is not None:
        origin, extent = actor.get_actor_bounds(False)
        fwd = actor.get_actor_forward_vector()
        actor_label = actor.get_actor_label()
    else:
        origin = unreal.Vector(0.0, 0.0, 90.0)
        extent = unreal.Vector(50.0, 50.0, 90.0)
        fwd = unreal.Vector(1.0, 0.0, 0.0)
        actor_label = "(origin fallback)"

    radius = max(extent.x, extent.y, extent.z, 25.0)
    scale = max(0.1, float(distance_scale or 1.0))

    p_low = preset.strip().lower()
    if p_low == "testcam_closeup":
        focus = unreal.Vector(origin.x, origin.y, origin.z + extent.z * 0.52)
        dist = max(45.0, radius * 0.85) * scale
        dir_vec = unreal.Vector(fwd.x, fwd.y, 0.08).normal()
    elif p_low == "testcam_fullbody":
        focus = unreal.Vector(origin.x, origin.y, origin.z)
        dist = max(140.0, radius * 2.45) * scale
        dir_vec = unreal.Vector(fwd.x, fwd.y, 0.14).normal()
    elif p_low == "testcam_orbit":
        focus = unreal.Vector(origin.x, origin.y, origin.z)
        dist = max(160.0, radius * 2.65) * scale
        rad = math.radians(float(yaw_deg))
        dir_vec = unreal.Vector(math.cos(rad), math.sin(rad), 0.22).normal()
    else:  # TestCam_Wide or default
        focus = unreal.Vector(origin.x, origin.y, origin.z + extent.z * 0.1)
        dist = max(280.0, radius * 4.2) * scale
        dir_vec = unreal.Vector(fwd.x * 0.75 + 0.35, fwd.y * 0.75 + 0.35, 0.28).normal()

    cam_loc = focus + dir_vec * dist
    cam_info = _set_viewport_camera(cam_loc, focus)
    cam_info["preset"] = preset
    cam_info["subject"] = actor_label
    return cam_info


def capture_viewport(
    out_path: str = "",
    width: int = 1280,
    height: int = 720,
    camera_preset: str = "",
    target_actor: str = "",
) -> dict[str, Any]:
    """Capture the active Unreal Editor viewport to PNG without blocking the Slate tick."""
    w = max(64, int(width))
    h = max(64, int(height))

    cam_info = None
    if camera_preset:
        cam_info = _place_test_cam(camera_preset, target_actor=target_actor)

    if not out_path:
        ss_dir = os.path.join(unreal.Paths.project_saved_dir(), "Screenshots", "AntigravityMCP")
        os.makedirs(ss_dir, exist_ok=True)
        out_path = os.path.join(ss_dir, "viewport_capture.png")
    else:
        out_path = os.path.abspath(out_path)
        os.makedirs(os.path.dirname(out_path), exist_ok=True)

    if os.path.exists(out_path):
        try:
            os.remove(out_path)
        except OSError:
            pass

    method = "AutomationLibrary.take_high_res_screenshot"
    auto_lib = getattr(unreal, "AutomationLibrary", None)
    if auto_lib is not None and hasattr(auto_lib, "take_high_res_screenshot"):
        auto_lib.take_high_res_screenshot(w, h, out_path)
    else:
        method = "HighResShot"
        world = _get_world()
        unreal.SystemLibrary.execute_console_command(
            world, f'HighResShot {w}x{h} filename="{out_path}"'
        )

    return {
        "ok": True,
        "method": method,
        "out_path": out_path,
        "width": w,
        "height": h,
        "camera": cam_info,
    }


def run_console_command(command: str) -> dict[str, Any]:
    """Execute an Unreal console command (e.g. viewmode lit, viewmode unlit, stat fps)."""
    cmd = (command or "").strip()
    if not cmd:
        return {"ok": False, "error": "Empty console command."}
    world = _get_world()
    unreal.SystemLibrary.execute_console_command(world, cmd)
    return {"ok": True, "command": cmd, "world": world.get_name() if world else "None"}


def _to_linear_color(val: Any) -> unreal.LinearColor:
    if isinstance(val, (list, tuple)):
        r = float(val[0]) if len(val) > 0 else 1.0
        g = float(val[1]) if len(val) > 1 else r
        b = float(val[2]) if len(val) > 2 else r
        a = float(val[3]) if len(val) > 3 else 1.0
        return unreal.LinearColor(r, g, b, a)
    return unreal.LinearColor(1.0, 1.0, 1.0, 1.0)


def _driver_test_pose(params: dict[str, Any]) -> dict[str, Any]:
    actor_name = params.get("actor_name", "")
    anim_path = params.get("anim_asset", "")
    time_sec = float(params.get("time_sec", 0.0))
    actor = _pick_subject_actor(actor_name)
    if actor is None:
        return {"ok": False, "error": f"Actor not found: {actor_name!r}"}
    comps = actor.get_components_by_class(unreal.SkeletalMeshComponent)
    if not comps:
        return {"ok": False, "error": f"Actor {actor.get_actor_label()} has no SkeletalMeshComponent."}
    skel = comps[0]
    if hasattr(skel, "set_animation_mode"):
        skel.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    if anim_path:
        anim = unreal.EditorAssetLibrary.load_asset(anim_path)
        if anim is None:
            return {"ok": False, "error": f"Could not load animation asset: {anim_path}"}
        skel.set_animation(anim)
    if hasattr(skel, "set_play_rate"):
        skel.set_play_rate(0.0)
    if hasattr(skel, "set_position"):
        skel.set_position(time_sec, False)
    if hasattr(skel, "tick_pose"):
        skel.tick_pose(0.0, True)
    if hasattr(skel, "refresh_bone_transforms"):
        skel.refresh_bone_transforms()
    return {
        "ok": True,
        "action": "TestPose",
        "actor": actor.get_actor_label(),
        "anim_asset": anim_path,
        "time_sec": time_sec,
    }


def _driver_set_dmi_param(params: dict[str, Any]) -> dict[str, Any]:
    actor_name = params.get("actor_name", "")
    slot = int(params.get("slot", 0))
    param_name = params.get("param_name", "")
    value = params.get("value")
    actor = _pick_subject_actor(actor_name)
    if actor is None:
        return {"ok": False, "error": f"Actor not found: {actor_name!r}"}
    comps = actor.get_components_by_class(unreal.MeshComponent)
    if not comps:
        return {"ok": False, "error": f"Actor {actor.get_actor_label()} has no MeshComponent."}
    comp = comps[0]
    mat = comp.get_material(slot)
    if not isinstance(mat, unreal.MaterialInstanceDynamic):
        mat = comp.create_dynamic_material_instance(slot, mat)
    if mat is None:
        return {"ok": False, "error": f"Could not obtain MaterialInstanceDynamic at slot {slot}."}
    if isinstance(value, (list, tuple)):
        mat.set_vector_parameter_value(param_name, _to_linear_color(value))
        kind = "vector"
    else:
        mat.set_scalar_parameter_value(param_name, float(value))
        kind = "scalar"
    return {
        "ok": True,
        "action": "SetDMIParam",
        "actor": actor.get_actor_label(),
        "slot": slot,
        "param_name": param_name,
        "kind": kind,
        "value": value,
    }


def _driver_set_mpc_param(params: dict[str, Any]) -> dict[str, Any]:
    mpc_path = params.get("mpc_asset", "")
    param_name = params.get("param_name", "")
    value = params.get("value")
    mpc = unreal.EditorAssetLibrary.load_asset(mpc_path)
    if mpc is None:
        return {"ok": False, "error": f"Could not load MaterialParameterCollection: {mpc_path}"}
    world = _get_world()
    if isinstance(value, (list, tuple)):
        unreal.MaterialLibrary.set_vector_parameter_value(world, mpc, param_name, _to_linear_color(value))
        kind = "vector"
    else:
        unreal.MaterialLibrary.set_scalar_parameter_value(world, mpc, param_name, float(value))
        kind = "scalar"
    return {
        "ok": True,
        "action": "SetMPCParam",
        "mpc_asset": mpc_path,
        "param_name": param_name,
        "kind": kind,
        "value": value,
    }


def _driver_set_post_process(params: dict[str, Any]) -> dict[str, Any]:
    vol_name = params.get("volume_name", "")
    vol = _find_actor(vol_name) if vol_name else None
    if vol is None:
        for a in _get_all_actors():
            if isinstance(a, unreal.PostProcessVolume):
                vol = a
                break
    if vol is None:
        return {"ok": False, "error": "No PostProcessVolume found in current level."}
    settings = vol.settings
    updated: list[str] = []
    field_map = {
        "exposure_bias": ("override_auto_exposure_bias", "auto_exposure_bias"),
        "bloom_intensity": ("override_bloom_intensity", "bloom_intensity"),
        "bloom_threshold": ("override_bloom_threshold", "bloom_threshold"),
        "vignette_intensity": ("override_vignette_intensity", "vignette_intensity"),
    }
    for key, (ov_attr, val_attr) in field_map.items():
        if key in params and hasattr(settings, val_attr):
            if hasattr(settings, ov_attr):
                setattr(settings, ov_attr, True)
            setattr(settings, val_attr, float(params[key]))
            updated.append(key)
    vol.settings = settings
    return {"ok": True, "action": "SetPostProcess", "volume": vol.get_actor_label(), "updated": updated}


def _driver_test_lighting(params: dict[str, Any]) -> dict[str, Any]:
    preset = str(params.get("preset", "neutral")).strip().lower()
    if preset == "unlit":
        return run_console_command("viewmode unlit")
    run_console_command("viewmode lit")
    presets = {
        "neutral": {"dir_intensity": 3.2, "dir_color": [1.0, 0.98, 0.95], "exposure_bias": 0.0, "bloom_intensity": 0.45},
        "dramatic": {"dir_intensity": 5.5, "dir_color": [0.78, 0.88, 1.0], "exposure_bias": -0.35, "bloom_intensity": 0.85},
        "overload": {"dir_intensity": 2.2, "dir_color": [1.0, 0.30, 0.35], "exposure_bias": 0.20, "bloom_intensity": 1.35},
    }
    cfg = presets.get(preset, presets["neutral"])
    touched = 0
    for a in _get_all_actors():
        if isinstance(a, unreal.DirectionalLight):
            lc = a.light_component
            lc.set_intensity(cfg["dir_intensity"])
            lc.set_light_color(_to_linear_color(cfg["dir_color"]))
            touched += 1
    pp_res = _driver_set_post_process({
        "exposure_bias": cfg["exposure_bias"],
        "bloom_intensity": cfg["bloom_intensity"],
    })
    return {
        "ok": True,
        "action": "TestLighting",
        "preset": preset,
        "directional_lights_updated": touched,
        "post_process": pp_res,
    }


def _driver_test_vfx(params: dict[str, Any]) -> dict[str, Any]:
    actor_name = params.get("actor_name", "")
    op = str(params.get("operation", "reset")).strip().lower()
    niagara_cls = getattr(unreal, "NiagaraComponent", None)
    if niagara_cls is None:
        return {"ok": False, "error": "NiagaraComponent class is not available in this project."}
    actor = _find_actor(actor_name) if actor_name else None
    targets = [actor] if actor is not None else [a for a in _get_all_actors() if a.get_components_by_class(niagara_cls)]
    if not targets:
        return {"ok": False, "error": f"No Niagara actors found matching {actor_name!r}."}
    affected: list[str] = []
    user_params = params.get("user_params") or {}
    for a in targets:
        for comp in a.get_components_by_class(niagara_cls):
            for k, v in user_params.items():
                if isinstance(v, (list, tuple)) and len(v) == 4 and hasattr(comp, "set_variable_linear_color"):
                    comp.set_variable_linear_color(k, _to_linear_color(v))
                elif isinstance(v, (list, tuple)) and len(v) == 3 and hasattr(comp, "set_variable_vec3"):
                    comp.set_variable_vec3(k, unreal.Vector(float(v[0]), float(v[1]), float(v[2])))
                elif hasattr(comp, "set_variable_float"):
                    comp.set_variable_float(k, float(v))
            if op == "activate":
                comp.activate(True)
            elif op == "deactivate":
                comp.deactivate()
            else:
                if hasattr(comp, "reset_system"):
                    comp.reset_system()
                comp.activate(True)
            affected.append(a.get_actor_label())
    return {"ok": True, "action": "TestVFX", "operation": op, "affected": affected}


def run_driver_command(action: str, params: dict[str, Any] | None = None) -> dict[str, Any]:
    """Dispatch deterministic look-dev / QA driver actions without waiting on timers."""
    act = (action or "").strip()
    p = params or {}
    low = act.lower()
    if low in ("testcam_closeup", "testcam_fullbody", "testcam_wide", "testcam_orbit"):
        cam = _place_test_cam(
            act,
            target_actor=str(p.get("target_actor", "")),
            distance_scale=float(p.get("distance_scale", 1.0)),
            yaw_deg=float(p.get("yaw_deg", 0.0)),
        )
        return {"ok": True, "action": act, "camera": cam}
    if low == "testpose":
        return _driver_test_pose(p)
    if low == "testlighting":
        return _driver_test_lighting(p)
    if low == "testvfx":
        return _driver_test_vfx(p)
    if low == "setdmiparam":
        return _driver_set_dmi_param(p)
    if low == "setmpcparam":
        return _driver_set_mpc_param(p)
    if low == "setpostprocess":
        return _driver_set_post_process(p)
    return {
        "ok": False,
        "error": f"Unknown driver action: {act}",
        "supported": [
            "TestCam_Closeup", "TestCam_FullBody", "TestCam_Wide", "TestCam_Orbit",
            "TestPose", "TestLighting", "TestVFX", "SetDMIParam", "SetMPCParam", "SetPostProcess",
        ],
    }


def check_scene_bounds(actor_filter: str = "") -> dict[str, Any]:
    """Inspect level actor bounds, classes, and Master Material vs Material Instance usage."""
    flt = (actor_filter or "").strip().lower()
    rows: list[dict[str, Any]] = []
    for a in _get_all_actors():
        label = a.get_actor_label()
        if flt and flt not in label.lower() and flt not in a.get_name().lower():
            continue
        origin, extent = a.get_actor_bounds(False)
        mats: list[dict[str, Any]] = []
        master_warnings = 0
        for comp in a.get_components_by_class(unreal.MeshComponent):
            for idx in range(comp.get_num_materials()):
                m = comp.get_material(idx)
                m_cls = m.get_class().get_name() if m else "None"
                is_inst = m is not None and isinstance(m, unreal.MaterialInterface) and isinstance(m, unreal.MaterialInstance)
                if m is not None and not is_inst:
                    master_warnings += 1
                mats.append({
                    "slot": idx,
                    "name": m.get_name() if m else "None",
                    "class": m_cls,
                    "is_instance": bool(is_inst),
                })
        rows.append({
            "label": label,
            "class": a.get_class().get_name(),
            "origin_cm": [round(origin.x, 2), round(origin.y, 2), round(origin.z, 2)],
            "extent_cm": [round(extent.x, 2), round(extent.y, 2), round(extent.z, 2)],
            "size_cm": [round(extent.x * 2, 2), round(extent.y * 2, 2), round(extent.z * 2, 2)],
            "materials": mats,
            "master_material_direct_count": master_warnings,
        })
    return {"ok": True, "count": len(rows), "actors": rows}


def read_output_log(
    tail_lines: int = 120,
    filter_mode: str = "all",
    pattern: str = "",
) -> dict[str, Any]:
    """Read and filter the newest Unreal Editor log from Saved/Logs."""
    log_dir = os.path.join(unreal.Paths.project_saved_dir(), "Logs")
    return read_log_from_dir(log_dir, tail_lines=tail_lines, filter_mode=filter_mode, pattern=pattern)


def read_log_from_dir(
    log_dir: str,
    tail_lines: int = 120,
    filter_mode: str = "all",
    pattern: str = "",
) -> dict[str, Any]:
    """Pure-Python log reader usable both inside Unreal Editor and offline via MCP."""
    if not os.path.isdir(log_dir):
        return {"ok": False, "error": f"Log directory does not exist: {log_dir}"}
    candidates = [
        p for p in glob.glob(os.path.join(log_dir, "*.log"))
        if os.path.isfile(p)
    ]
    if not candidates:
        return {"ok": False, "error": f"No .log files found under {log_dir}"}
    latest = max(candidates, key=os.path.getmtime)
    with open(latest, "r", encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()

    mode = (filter_mode or "all").strip().lower()
    mode_patterns = {
        "errors": r"(?i)\b(error|fatal|exception|ensure|assert|failed)\b",
        "warnings": r"(?i)\b(warning|error|fatal|exception)\b",
        "shaders": r"(?i)(LogShaderCompilers|ShaderCompiling|SM5|SM6|HLSL|Material).*?(Error|Warning|Failed|Compiled)",
        "python": r"(?i)LogPython",
        "niagara": r"(?i)LogNiagara",
    }
    rx_mode = re.compile(mode_patterns[mode]) if mode in mode_patterns else None
    rx_user = re.compile(pattern, re.IGNORECASE) if pattern else None

    filtered: list[str] = []
    for ln in lines:
        if rx_mode and not rx_mode.search(ln):
            continue
        if rx_user and not rx_user.search(ln):
            continue
        filtered.append(ln)

    n = max(1, min(1000, int(tail_lines)))
    tail = filtered[-n:]
    return {
        "ok": True,
        "log_file": latest,
        "total_lines": len(lines),
        "matched_lines": len(filtered),
        "returned_lines": len(tail),
        "lines": tail,
    }
