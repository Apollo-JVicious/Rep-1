"""Flow Music Pipeline Sync & Validator for Crimson Zero (UE 5.8).

Dual-mode script:
  1. Standalone validation (`--validate-only`):
     - Validates Content/Audio/audio_manifest.json against AdaptiveMusicSubsystem.cpp schema
     - Verifies WAV naming conventions:
         * Music: MUS_<State>_<BPM>BPM_<Key>_<StemRole>.wav
         * SFX:   SFX_<Category>_<Action>_<Var>.wav
     - Flags any WAVs exceeding max_repo_wav_mb (default 35 MB) for offload to AudioMasters_Local/
  2. UE 5.8 Editor batch import (when run inside Unreal Python without `--validate-only`):
     - Imports Music and SFX WAVs into /Game/Audio/Music/... and /Game/Audio/SFX/...
     - Configures looping on Music stems and routes sound_submix_object to SMX_Music / SMX_SFX
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Any

MUSIC_WAV_RE = re.compile(
    r"^MUS_(Title|Exploration|Tension|Forest|Combat|Boss|Stingers)_\d+BPM_[A-Za-z0-9#]+_[A-Za-z0-9]+\.wav$"
)
SFX_WAV_RE = re.compile(r"^SFX_[A-Za-z0-9]+_[A-Za-z0-9]+_[A-Za-z0-9]+\.wav$")

REQUIRED_TOP_KEYS = (
    "schema_version",
    "naming_convention",
    "master_backup_dir",
    "max_repo_wav_mb",
    "tracks",
)
REQUIRED_TRACK_KEYS = (
    "track_id",
    "state",
    "bpm",
    "time_sig_num",
    "time_sig_den",
    "key",
    "loop_start_bar",
    "loop_end_bar",
    "pickup_beats",
    "transition_quantization",
    "master_backup_ref",
    "stems",
)
REQUIRED_STEM_KEYS = (
    "role",
    "wav_path",
    "min_intensity",
    "max_intensity",
    "fade_beats",
)
VALID_STATES = {"Exploration", "Tension", "Combat", "Boss"}


def resolve_project_dir(explicit_root: str | None = None) -> Path:
    if explicit_root:
        return Path(explicit_root).resolve()
    return Path(__file__).resolve().parent.parent


def validate_manifest(manifest_path: Path) -> tuple[dict[str, Any] | None, list[str]]:
    errors: list[str] = []
    if not manifest_path.is_file():
        return None, [f"Manifest not found: {manifest_path}"]

    try:
        data = json.loads(manifest_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        return None, [f"Invalid JSON in {manifest_path}: {exc}"]

    if not isinstance(data, dict):
        return None, ["Manifest root must be a JSON object"]

    for key in REQUIRED_TOP_KEYS:
        if key not in data:
            errors.append(f"Missing top-level key: '{key}'")

    tracks = data.get("tracks")
    if not isinstance(tracks, list) or len(tracks) == 0:
        errors.append("'tracks' must be a non-empty list")
        return data, errors

    for idx, track in enumerate(tracks):
        if not isinstance(track, dict):
            errors.append(f"tracks[{idx}] must be an object")
            continue
        for key in REQUIRED_TRACK_KEYS:
            if key not in track:
                errors.append(f"tracks[{idx}] missing key: '{key}'")
        state = track.get("state")
        if state not in VALID_STATES:
            errors.append(f"tracks[{idx}] invalid state '{state}' (expected one of {sorted(VALID_STATES)})")
        stems = track.get("stems")
        if not isinstance(stems, list) or len(stems) == 0:
            errors.append(f"tracks[{idx}] ('{track.get('track_id', '?')}') must have a non-empty 'stems' list")
            continue
        for s_idx, stem in enumerate(stems):
            if not isinstance(stem, dict):
                errors.append(f"tracks[{idx}].stems[{s_idx}] must be an object")
                continue
            for key in REQUIRED_STEM_KEYS:
                if key not in stem:
                    errors.append(f"tracks[{idx}].stems[{s_idx}] missing key: '{key}'")
            wav_path = stem.get("wav_path", "")
            wav_name = Path(wav_path).name
            if not MUSIC_WAV_RE.match(wav_name):
                errors.append(
                    f"tracks[{idx}].stems[{s_idx}] wav_path '{wav_path}' violates MUS_<State>_<BPM>BPM_<Key>_<StemRole>.wav"
                )

    return data, errors


def validate_wav_tree(project_dir: Path, max_repo_wav_mb: float, master_backup_dir: str) -> dict[str, Any]:
    music_dir = project_dir / "Content" / "Audio" / "Music"
    sfx_dir = project_dir / "Content" / "Audio" / "SFX"
    max_bytes = int(max_repo_wav_mb * 1024 * 1024)

    naming_errors: list[str] = []
    oversized_wavs: list[dict[str, Any]] = []
    music_wavs: list[Path] = sorted(music_dir.rglob("*.wav")) if music_dir.exists() else []
    sfx_wavs: list[Path] = sorted(sfx_dir.rglob("*.wav")) if sfx_dir.exists() else []

    for wav in music_wavs:
        if not MUSIC_WAV_RE.match(wav.name):
            naming_errors.append(
                f"Music WAV naming violation: {wav.relative_to(project_dir)} (expected MUS_<State>_<BPM>BPM_<Key>_<StemRole>.wav)"
            )
        size = wav.stat().st_size
        if size > max_bytes:
            oversized_wavs.append({
                "path": str(wav.relative_to(project_dir)),
                "size_mb": round(size / (1024 * 1024), 2),
                "action": f"Offload to {master_backup_dir}/",
            })

    for wav in sfx_wavs:
        if not SFX_WAV_RE.match(wav.name):
            naming_errors.append(
                f"SFX WAV naming violation: {wav.relative_to(project_dir)} (expected SFX_<Category>_<Action>_<Var>.wav)"
            )
        size = wav.stat().st_size
        if size > max_bytes:
            oversized_wavs.append({
                "path": str(wav.relative_to(project_dir)),
                "size_mb": round(size / (1024 * 1024), 2),
                "action": f"Offload to {master_backup_dir}/",
            })

    return {
        "music_wav_count": len(music_wavs),
        "sfx_wav_count": len(sfx_wavs),
        "naming_errors": naming_errors,
        "oversized_wavs": oversized_wavs,
        "music_wavs": [str(p) for p in music_wavs],
        "sfx_wavs": [str(p) for p in sfx_wavs],
    }


def run_validation(project_dir: Path) -> tuple[bool, dict[str, Any]]:
    manifest_path = project_dir / "Content" / "Audio" / "audio_manifest.json"
    manifest, manifest_errors = validate_manifest(manifest_path)
    max_mb = float(manifest.get("max_repo_wav_mb", 35)) if manifest else 35.0
    backup_dir = str(manifest.get("master_backup_dir", "AudioMasters_Local")) if manifest else "AudioMasters_Local"

    tree_report = validate_wav_tree(project_dir, max_mb, backup_dir)
    ok = (len(manifest_errors) == 0) and (len(tree_report["naming_errors"]) == 0) and (len(tree_report["oversized_wavs"]) == 0)
    report = {
        "ok": ok,
        "manifest_path": str(manifest_path),
        "track_count": len(manifest.get("tracks", [])) if manifest else 0,
        "manifest_errors": manifest_errors,
        "music_wav_count": tree_report["music_wav_count"],
        "sfx_wav_count": tree_report["sfx_wav_count"],
        "naming_errors": tree_report["naming_errors"],
        "oversized_wavs": tree_report["oversized_wavs"],
    }
    return ok, report


def _ue_ensure_dir(pkg: str) -> None:
    import unreal

    if not unreal.EditorAssetLibrary.does_directory_exist(pkg):
        unreal.EditorAssetLibrary.make_directory(pkg)


def _ue_ensure_submix(name: str, pkg_submix: str = "/Game/Audio/Submixes"):
    import unreal

    _ue_ensure_dir(pkg_submix)
    full = f"{pkg_submix}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        return unreal.EditorAssetLibrary.load_asset(full)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    smx = tools.create_asset(name, pkg_submix, unreal.SoundSubmix, unreal.SoundSubmixFactory())
    unreal.EditorAssetLibrary.save_loaded_asset(smx)
    return smx


def run_ue5_import(project_dir: Path) -> dict[str, Any]:
    import unreal

    ok, report = run_validation(project_dir)
    if report["manifest_errors"] or report["naming_errors"]:
        unreal.log_error(f"[FlowMusicSync] Validation failed: {json.dumps(report)}")
        return {"ok": False, "imported": 0, **report}

    smx_music = _ue_ensure_submix("SMX_Music")
    smx_sfx = _ue_ensure_submix("SMX_SFX")
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

    imported_assets: list[str] = []
    skipped_oversized: list[str] = [item["path"] for item in report["oversized_wavs"]]

    audio_root = project_dir / "Content" / "Audio"
    for category_root, is_music in ((audio_root / "Music", True), (audio_root / "SFX", False)):
        if not category_root.exists():
            continue
        for wav in sorted(category_root.rglob("*.wav")):
            rel = str(wav.relative_to(project_dir))
            if rel in skipped_oversized:
                unreal.log_warning(f"[FlowMusicSync] Skipping oversized WAV (>35 MB): {rel}")
                continue

            sub_rel = wav.parent.relative_to(project_dir / "Content")
            dest_pkg = "/Game/" + "/".join(sub_rel.parts)
            _ue_ensure_dir(dest_pkg)
            asset_path = f"{dest_pkg}/{wav.stem}"

            task = unreal.AssetImportTask()
            task.set_editor_property("filename", str(wav))
            task.set_editor_property("destination_path", dest_pkg)
            task.set_editor_property("destination_name", wav.stem)
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", True)
            asset_tools.import_asset_tasks([task])

            sw = unreal.EditorAssetLibrary.load_asset(asset_path)
            if sw:
                is_stinger = "Stingers" in wav.parts
                should_loop = (is_music and not is_stinger) or wav.stem.endswith("_Loop")
                sw.set_editor_property("looping", should_loop)
                sw.set_editor_property("sound_submix_object", smx_music if is_music else smx_sfx)
                unreal.EditorAssetLibrary.save_loaded_asset(sw)
                imported_assets.append(asset_path)

    return {
        "ok": ok,
        "imported_count": len(imported_assets),
        "imported_assets": imported_assets,
        "skipped_oversized": skipped_oversized,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Crimson Zero Flow Music manifest validator & UE 5.8 WAV importer.")
    parser.add_argument("--validate-only", action="store_true", help="Validate audio_manifest.json and WAV tree without importing.")
    parser.add_argument("--project-dir", type=str, default=None, help="Optional UE project root path.")
    args = parser.parse_args(argv)

    project_dir = resolve_project_dir(args.project_dir)

    if args.validate_only:
        ok, report = run_validation(project_dir)
        print(json.dumps(report, indent=2))
        return 0 if ok else 1

    try:
        import unreal  # type: ignore  # noqa: F401
    except ImportError:
        ok, report = run_validation(project_dir)
        report["note"] = "unreal module unavailable outside UE 5.8 Editor; ran validation only."
        print(json.dumps(report, indent=2))
        return 0 if ok else 1

    result = run_ue5_import(project_dir)
    print(json.dumps(result, indent=2))
    return 0 if result.get("ok", False) else 1


if __name__ == "__main__":
    sys.exit(main())
