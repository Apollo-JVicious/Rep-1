"""StrandFluid 3D (.hairbin v1) Groom Inspector & Stager for Crimson Zero.

Usage:
  py Tools/import_strandfluid_groom.py --inspect-only
  py Tools/import_strandfluid_groom.py --stage-groom long_silk [--allow-large]
"""
from __future__ import annotations

import argparse
import json
import shutil
import struct
import sys
from pathlib import Path
from typing import Any

MAGIC_HAIR = 0x52494148  # 'HAIR' little-endian
VERSION_V1 = 1
DEFAULT_SOURCE_ROOT = Path(r"C:\Users\javic\.gemini\antigravity\scratch\hair-fluid-engine\public\assets\grooms")
MAX_STAGE_MB = 25.0


def expected_hairbin_bytes(num_guides: int, num_strands: int, segments_per_strand: int) -> int:
    return (
        32
        + num_guides * segments_per_strand * 16
        + num_guides * 8
        + num_strands * 8
        + num_strands * 16
        + num_strands * segments_per_strand * 16
    )


def inspect_groom(groom_dir: Path) -> dict[str, Any]:
    errors: list[str] = []
    manifest_path = groom_dir / "groom.manifest.json"
    hairbin_path = groom_dir / "groom.hairbin"

    if not manifest_path.is_file():
        errors.append(f"Missing groom.manifest.json in {groom_dir}")
    if not hairbin_path.is_file():
        errors.append(f"Missing groom.hairbin in {groom_dir}")

    if errors:
        return {"name": groom_dir.name, "ok": False, "errors": errors}

    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        return {"name": groom_dir.name, "ok": False, "errors": [f"Invalid JSON: {exc}"]}

    bin_size = hairbin_path.stat().st_size
    if bin_size < 32:
        return {"name": groom_dir.name, "ok": False, "errors": [f"groom.hairbin too small ({bin_size} bytes)"]}

    with hairbin_path.open("rb") as f:
        header = struct.unpack("<8I", f.read(32))

    magic, version, num_guides, num_strands, segments_per_strand, flags, _rsv0, _rsv1 = header
    if magic != MAGIC_HAIR:
        errors.append(f"Invalid magic 0x{magic:08X} (expected 0x{MAGIC_HAIR:08X})")
    if version != VERSION_V1:
        errors.append(f"Unsupported version {version} (expected {VERSION_V1})")

    exp_bytes = expected_hairbin_bytes(num_guides, num_strands, segments_per_strand)
    if bin_size != exp_bytes:
        errors.append(f"Byte length mismatch: actual={bin_size}, expected={exp_bytes}")

    if manifest.get("numGuides") != num_guides:
        errors.append(f"Manifest numGuides={manifest.get('numGuides')} != header {num_guides}")
    if manifest.get("numStrands") != num_strands:
        errors.append(f"Manifest numStrands={manifest.get('numStrands')} != header {num_strands}")
    if manifest.get("segmentsPerStrand") != segments_per_strand:
        errors.append(f"Manifest segmentsPerStrand={manifest.get('segmentsPerStrand')} != header {segments_per_strand}")
    if "hairbinBytes" in manifest and manifest["hairbinBytes"] != bin_size:
        errors.append(f"Manifest hairbinBytes={manifest['hairbinBytes']} != file {bin_size}")

    colliders = manifest.get("colliders", {})
    ellipsoids = len(colliders.get("ellipsoids", []))
    capsules = len(colliders.get("capsules", []))
    body_profiles = sorted((manifest.get("collidersByBody") or {}).keys())
    lods = [lod.get("id", "?") for lod in manifest.get("lods", [])]

    return {
        "name": groom_dir.name,
        "ok": len(errors) == 0,
        "magic": f"0x{magic:08X}",
        "version": version,
        "flags": flags,
        "guides": num_guides,
        "strands": num_strands,
        "segments": segments_per_strand,
        "colliders": {"ellipsoids": ellipsoids, "capsules": capsules, "body_profiles": body_profiles},
        "lods": lods,
        "size_bytes": bin_size,
        "size_mb": round(bin_size / (1024 * 1024), 2),
        "errors": errors,
    }


def inspect_all(source_root: Path) -> tuple[bool, dict[str, Any]]:
    if not source_root.is_dir():
        return False, {"ok": False, "error": f"Source root not found: {source_root}", "grooms": []}

    groom_dirs = sorted(p for p in source_root.iterdir() if p.is_dir())
    results = [inspect_groom(d) for d in groom_dirs]
    all_ok = len(results) > 0 and all(r["ok"] for r in results)
    return all_ok, {
        "ok": all_ok,
        "source_root": str(source_root),
        "groom_count": len(results),
        "grooms": results,
    }


def stage_groom(source_root: Path, project_dir: Path, groom_name: str, allow_large: bool) -> tuple[bool, dict[str, Any]]:
    groom_dir = source_root / groom_name
    info = inspect_groom(groom_dir)
    if not info["ok"]:
        return False, {"ok": False, "action": "stage", **info}

    if info["size_mb"] > MAX_STAGE_MB and not allow_large:
        return False, {
            "ok": False,
            "action": "stage",
            "name": groom_name,
            "size_mb": info["size_mb"],
            "error": f"Groom exceeds {MAX_STAGE_MB} MB limit ({info['size_mb']} MB). Re-run with --allow-large to override.",
        }

    dest_dir = project_dir / "Content" / "Grooms" / groom_name
    dest_dir.mkdir(parents=True, exist_ok=True)
    for fname in ("groom.manifest.json", "groom.hairbin"):
        shutil.copy2(groom_dir / fname, dest_dir / fname)

    return True, {
        "ok": True,
        "action": "stage",
        "name": groom_name,
        "destination": str(dest_dir),
        "size_mb": info["size_mb"],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Inspect or stage StrandFluid 3D (.hairbin v1) grooms.")
    parser.add_argument("--source", type=str, default=str(DEFAULT_SOURCE_ROOT), help="Path to hair-fluid-engine grooms root.")
    parser.add_argument("--inspect-only", action="store_true", help="Inspect all grooms and validate .hairbin headers/sizes.")
    parser.add_argument("--stage-groom", type=str, default=None, help="Copy a single validated groom into Content/Grooms/<name>/")
    parser.add_argument("--allow-large", action="store_true", help="Allow staging grooms larger than 25 MB.")
    args = parser.parse_args(argv)

    source_root = Path(args.source).resolve()
    project_dir = Path(__file__).resolve().parent.parent

    if args.stage_groom and not args.inspect_only:
        ok, report = stage_groom(source_root, project_dir, args.stage_groom, args.allow_large)
        print(json.dumps(report, indent=2))
        return 0 if ok else 1

    ok, report = inspect_all(source_root)
    print(json.dumps(report, indent=2))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
