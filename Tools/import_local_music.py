"""Idempotent UE 5.8 Python script to import Content/Audio WAVs into /Game/Audio/...

Imports:
  - Content/Audio/Music/<State>/*.wav -> /Game/Audio/Music/<State>/<Asset> (looping=True, SMX_Music)
  - Content/Audio/SFX/<Category>/*.wav -> /Game/Audio/SFX/<Category>/<Asset> (looping=False, SMX_SFX)
"""
from __future__ import annotations

import json
from pathlib import Path
from typing import Any
import unreal


def _ensure_dir(pkg: str) -> None:
    if not unreal.EditorAssetLibrary.does_directory_exist(pkg):
        unreal.EditorAssetLibrary.make_directory(pkg)


def _load_or_create_submix(name: str, pkg_submix: str = "/Game/Audio/Submixes") -> unreal.SoundSubmix | None:
    _ensure_dir(pkg_submix)
    full = f"{pkg_submix}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        return unreal.EditorAssetLibrary.load_asset(full)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    smx = tools.create_asset(name, pkg_submix, unreal.SoundSubmix, unreal.SoundSubmixFactory())
    if smx:
        unreal.EditorAssetLibrary.save_loaded_asset(smx)
    return smx


def import_all_audio(project_dir: Path | None = None) -> dict[str, Any]:
    proj = project_dir.resolve() if project_dir else Path(unreal.Paths.project_dir()).resolve()
    audio_root = proj / "Content" / "Audio"
    smx_music = _load_or_create_submix("SMX_Music")
    smx_sfx = _load_or_create_submix("SMX_SFX")
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

    imported: list[str] = []
    skipped_existing: list[str] = []

    for sub_dir, is_music in ((audio_root / "Music", True), (audio_root / "SFX", False)):
        if not sub_dir.exists():
            continue
        for wav in sorted(sub_dir.rglob("*.wav")):
            rel_from_content = wav.parent.relative_to(proj / "Content")
            dest_pkg = "/Game/" + "/".join(rel_from_content.parts)
            _ensure_dir(dest_pkg)
            asset_path = f"{dest_pkg}/{wav.stem}"

            if not unreal.EditorAssetLibrary.does_asset_exist(asset_path):
                task = unreal.AssetImportTask()
                task.set_editor_property("filename", str(wav))
                task.set_editor_property("destination_path", dest_pkg)
                task.set_editor_property("destination_name", wav.stem)
                task.set_editor_property("replace_existing", False)
                task.set_editor_property("automated", True)
                task.set_editor_property("save", True)
                asset_tools.import_asset_tasks([task])
                imported.append(asset_path)
            else:
                skipped_existing.append(asset_path)

            sw = unreal.EditorAssetLibrary.load_asset(asset_path)
            if sw:
                is_stinger = "Stingers" in wav.parts
                should_loop = (is_music and not is_stinger) or wav.stem.endswith("_Loop")
                sw.set_editor_property("looping", should_loop)
                submix = smx_music if is_music else smx_sfx
                if submix:
                    sw.set_editor_property("sound_submix_object", submix)
                unreal.EditorAssetLibrary.save_loaded_asset(sw)

    return {
        "ok": True,
        "imported_count": len(imported),
        "existing_count": len(skipped_existing),
        "imported": imported,
        "existing": skipped_existing,
    }


if __name__ == "__main__":
    print(json.dumps(import_all_audio(), indent=2))
