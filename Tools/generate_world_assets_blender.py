r"""Headless Blender 4.2 World & Hair Asset Generator for Crimson Zero (Wave 1A).

Run:
  "C:\Users\javic\AppData\Local\Programs\Blender Foundation\blender-4.2.9-windows-x64\blender.exe" --background --python Tools/generate_world_assets_blender.py

Generates 29 clean, UV-mapped, multi-material-slot FBXs (Z-up, cm scale in UE5,
grounded pivots at Z=0, hinge-edge pivots for doors, head-local space for hair):
  - Content/Characters/Aria/SM_Aria_Hair_LongSilk.fbx
  - Content/Characters/Zero/SM_Zero_Hair_ShortFlow.fbx
  - 14 Academy & Zero's Room FBXs in Content/Environments/Academy/FBX/
  - 13 Forest & Aria's Cabin FBXs in Content/Environments/Forest/FBX/
"""
from __future__ import annotations

import math
import random
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

ROOT = Path(__file__).resolve().parent.parent
ACADEMY_DIR = ROOT / "Content" / "Environments" / "Academy" / "FBX"
FOREST_DIR = ROOT / "Content" / "Environments" / "Forest" / "FBX"
SHARED_DIR = ROOT / "Content" / "Environments" / "Shared" / "FBX"


def reset_scene() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0


def get_or_create_mat(name: str, color: tuple[float, float, float, float] = (0.5, 0.5, 0.5, 1.0)) -> bpy.types.Material:
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name=name)
        mat.diffuse_color = color
    return mat


def ensure_uv_box(obj: bpy.types.Object, scale: float = 1.0) -> None:
    mesh = obj.data
    if not mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap")
    bm = bmesh.new()
    bm.from_mesh(mesh)
    uv_layer = bm.loops.layers.uv.verify()
    for face in bm.faces:
        n = face.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in face.loops:
            co = loop.vert.co * scale
            if az >= ax and az >= ay:
                loop[uv_layer].uv = (co.x, co.y)
            elif ax >= ay and ax >= az:
                loop[uv_layer].uv = (co.y, co.z)
            else:
                loop[uv_layer].uv = (co.x, co.z)
    bm.to_mesh(mesh)
    bm.free()


def finalize_and_export(
    objs: list[bpy.types.Object],
    out_path: Path,
    ground_z: bool = True,
    pivot_xy: tuple[float, float] | None = None,
    uv_scale: float = 1.0,
    smooth: bool = False,
) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    obj = bpy.context.active_object

    # Apply transforms
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    # Shift vertices for grounded pivot / custom XY pivot
    mesh = obj.data
    if ground_z or pivot_xy is not None:
        min_z = min((v.co.z for v in mesh.vertices), default=0.0)
        dx = -pivot_xy[0] if pivot_xy is not None else 0.0
        dy = -pivot_xy[1] if pivot_xy is not None else 0.0
        dz = -min_z if ground_z else 0.0
        if abs(dx) > 1e-6 or abs(dy) > 1e-6 or abs(dz) > 1e-6:
            for v in mesh.vertices:
                v.co.x += dx
                v.co.y += dy
                v.co.z += dz

    ensure_uv_box(obj, scale=uv_scale)
    if smooth:
        for p in mesh.polygons:
            p.use_smooth = True
    mesh.update()

    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.ops.export_scene.fbx(
        filepath=str(out_path),
        use_selection=True,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_ALL",
        global_scale=1.0,
        axis_forward="-Y",
        axis_up="Z",
        object_types={"MESH"},
        use_mesh_modifiers=True,
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        bake_anim=False,
    )
    print(f"[Wave1A] Exported {out_path.relative_to(ROOT)} ({out_path.stat().st_size // 1024} KB)")


def add_box(
    bm: bmesh.types.BMesh,
    size: tuple[float, float, float],
    center: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rot_deg: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat_idx: int = 0,
) -> None:
    mat = Matrix.Translation(center) @ Euler([math.radians(a) for a in rot_deg]).to_matrix().to_4x4()
    ret = bmesh.ops.create_cube(bm, size=1.0)
    verts = ret["verts"]
    sx, sy, sz = size
    for v in verts:
        v.co.x *= sx
        v.co.y *= sy
        v.co.z *= sz
        v.co = mat @ v.co
    for f in bm.faces:
        if all(v in verts for v in f.verts):
            f.material_index = mat_idx


def add_cylinder(
    bm: bmesh.types.BMesh,
    radius1: float,
    radius2: float,
    depth: float,
    segments: int = 12,
    center: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rot_deg: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat_idx: int = 0,
) -> None:
    mat = Matrix.Translation(center) @ Euler([math.radians(a) for a in rot_deg]).to_matrix().to_4x4()
    ret = bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segments,
        radius1=radius1,
        radius2=radius2,
        depth=depth,
        matrix=mat,
    )
    verts = set(ret["verts"])
    for f in bm.faces:
        if all(v in verts for v in f.verts):
            f.material_index = mat_idx


def make_obj_from_bm(
    name: str,
    bm: bmesh.types.BMesh,
    mats: list[tuple[str, tuple[float, float, float, float]]],
) -> bpy.types.Object:
    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for m_name, m_col in mats:
        obj.data.materials.append(get_or_create_mat(m_name, m_col))
    return obj


# ==============================================================================
# 1. HAIR STATIC MESHES FROM STRANDFLUID CURVES
# ==============================================================================

def export_hair_from_strandfluid(
    blend_path: Path,
    curves_obj_name: str,
    out_fbx: Path,
    max_strands: int,
    sample_pts: int,
    root_width: float,
    tip_width: float,
    mat_name: str,
) -> None:
    bpy.ops.wm.open_mainfile(filepath=str(blend_path))
    curves_obj = bpy.data.objects[curves_obj_name]
    arm_obj = bpy.data.objects["SmartRigArmature"]
    head_bone = arm_obj.pose.bones["head"]
    head_world = arm_obj.matrix_world @ head_bone.matrix

    # Handle Zero's blend where matrix_world was identity while matrix_basis held world-aligned coords
    c_world = curves_obj.matrix_world.copy()
    if c_world.translation.length < 1e-4 and curves_obj.matrix_basis.translation.length > 0.1:
        c_world = curves_obj.matrix_basis.copy()

    # Keep Z-up upright orientation, centered at head bone world origin (skull center = (0,0,0))
    rel_mat = Matrix.Translation(-head_world.translation) @ c_world

    curves = curves_obj.data.curves
    total = len(curves)
    step = max(1, total // max_strands)

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()

    for idx in range(0, total, step):
        curve = curves[idx]
        pts_raw = [rel_mat @ p.position for p in curve.points]
        if len(pts_raw) < 2:
            continue

        # Resample to sample_pts along curve
        pts = []
        for s in range(sample_pts):
            t = s / (sample_pts - 1)
            f_idx = t * (len(pts_raw) - 1)
            i0 = int(f_idx)
            i1 = min(i0 + 1, len(pts_raw) - 1)
            frac = f_idx - i0
            pts.append(pts_raw[i0].lerp(pts_raw[i1], frac))

        # Build 3-sided tapered prism/ribbon along strand
        rings: list[list[bmesh.types.BMVert]] = []
        for s, p in enumerate(pts):
            v_coord = s / (sample_pts - 1)
            tangent = (pts[min(s + 1, len(pts) - 1)] - pts[max(s - 1, 0)]).normalized()
            if tangent.length < 1e-5:
                tangent = Vector((0.0, 0.0, -1.0))
            ref = Vector((0.0, 1.0, 0.0)) if abs(tangent.y) < 0.9 else Vector((1.0, 0.0, 0.0))
            side = tangent.cross(ref).normalized()
            up_n = side.cross(tangent).normalized()

            w = root_width * (1.0 - v_coord) + tip_width * v_coord
            v_l = bm.verts.new(p - side * w)
            v_r = bm.verts.new(p + side * w)
            v_b = bm.verts.new(p + up_n * (w * 0.45))
            rings.append([v_l, v_r, v_b])

        for s in range(len(rings) - 1):
            v0_l, v0_r, v0_b = rings[s]
            v1_l, v1_r, v1_b = rings[s + 1]
            v0_uv = s / (len(rings) - 1)
            v1_uv = (s + 1) / (len(rings) - 1)

            for (a, b, c, d, u0, u1) in (
                (v0_l, v0_r, v1_r, v1_l, 0.0, 1.0),
                (v0_r, v0_b, v1_b, v1_r, 0.5, 1.0),
                (v0_b, v0_l, v1_l, v1_b, 0.0, 0.5),
            ):
                try:
                    face = bm.faces.new((a, b, c, d))
                    face.material_index = 0
                    uvs = [(u0, v0_uv), (u1, v0_uv), (u1, v1_uv), (u0, v1_uv)]
                    for loop, uv in zip(face.loops, uvs):
                        loop[uv_layer].uv = uv
                except ValueError:
                    pass

    mesh = bpy.data.meshes.new(out_fbx.stem)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()

    hair_obj = bpy.data.objects.new(out_fbx.stem, mesh)
    bpy.context.collection.objects.link(hair_obj)
    hair_obj.data.materials.append(get_or_create_mat(mat_name, (0.08, 0.08, 0.10, 1.0)))

    out_fbx.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    hair_obj.select_set(True)
    bpy.context.view_layer.objects.active = hair_obj
    bpy.ops.export_scene.fbx(
        filepath=str(out_fbx),
        use_selection=True,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_ALL",
        global_scale=1.0,
        axis_forward="-Y",
        axis_up="Z",
        object_types={"MESH"},
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        bake_anim=False,
    )
    print(f"[Wave1A] Exported Hair {out_fbx.relative_to(ROOT)} ({out_fbx.stat().st_size // 1024} KB, {len(mesh.polygons)} polys)")


# ==============================================================================
# 2. ACADEMY & ZERO'S ROOM KIT
# ==============================================================================

def build_academy_kit() -> None:
    m_stone = ("M_Limestone", (0.72, 0.68, 0.60, 1.0))
    m_dark_stone = ("M_DarkSlate", (0.18, 0.20, 0.25, 1.0))
    m_oak = ("M_OakWood", (0.28, 0.16, 0.09, 1.0))
    m_lacquer = ("M_LacquerWood", (0.12, 0.06, 0.05, 1.0))
    m_brass = ("M_Brass", (0.82, 0.65, 0.25, 1.0))
    m_crimson = ("M_CrimsonFabric", (0.55, 0.06, 0.09, 1.0))
    m_gold = ("M_GoldTrim", (0.90, 0.72, 0.28, 1.0))
    m_cyan = ("M_ManaCyan", (0.15, 0.82, 0.98, 1.0))
    m_paper = ("M_Parchment", (0.85, 0.80, 0.68, 1.0))
    m_bark = ("M_TreeBark", (0.22, 0.16, 0.11, 1.0))
    m_foliage = ("M_CypressFoliage", (0.12, 0.28, 0.14, 1.0))

    # 1. SM_Zero_BoStaff (185cm = 1.85m lacquered wood + brass ferrules)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.017, 0.017, 1.85, segments=14, center=(0, 0, 0.925), mat_idx=0)
    add_cylinder(bm, 0.020, 0.020, 0.09, segments=14, center=(0, 0, 0.045), mat_idx=1)
    add_cylinder(bm, 0.020, 0.020, 0.09, segments=14, center=(0, 0, 1.805), mat_idx=1)
    add_cylinder(bm, 0.019, 0.019, 0.22, segments=14, center=(0, 0, 0.925), mat_idx=1)
    obj = make_obj_from_bm("SM_Zero_BoStaff", bm, [m_lacquer, m_brass])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Zero_BoStaff.fbx")

    # 2. SM_Gothic_Archway (4.2m wide x 5.2m tall)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.6, 0.6, 3.6), center=(-1.8, 0, 1.8), mat_idx=0)
    add_box(bm, (0.6, 0.6, 3.6), center=(1.8, 0, 1.8), mat_idx=0)
    add_box(bm, (0.8, 0.8, 0.35), center=(-1.8, 0, 0.175), mat_idx=1)
    add_box(bm, (0.8, 0.8, 0.35), center=(1.8, 0, 0.175), mat_idx=1)
    # Pointed arch segments
    for i in range(6):
        t = i / 5.0
        ang = math.radians(15 + t * 60)
        x = -1.8 + math.cos(ang) * 1.8
        z = 3.6 + math.sin(ang) * 1.6
        add_box(bm, (0.55, 0.62, 0.55), center=(x, 0, z), rot_deg=(0, -math.degrees(ang), 0), mat_idx=0)
        add_box(bm, (0.55, 0.62, 0.55), center=(-x, 0, z), rot_deg=(0, math.degrees(ang), 0), mat_idx=0)
    add_box(bm, (0.5, 0.72, 0.5), center=(0, 0, 5.15), mat_idx=1)
    obj = make_obj_from_bm("SM_Gothic_Archway", bm, [m_stone, m_dark_stone])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Gothic_Archway.fbx")

    # 3. SM_Academy_Spire (38m tall ornate spire)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 4.2, 3.6, 14.0, segments=8, center=(0, 0, 7.0), mat_idx=0)
    add_cylinder(bm, 3.9, 3.2, 10.0, segments=8, center=(0, 0, 19.0), mat_idx=1)
    add_cylinder(bm, 3.4, 0.15, 14.0, segments=8, center=(0, 0, 31.0), mat_idx=2)
    add_cylinder(bm, 4.5, 4.5, 0.8, segments=8, center=(0, 0, 14.0), mat_idx=3)
    add_cylinder(bm, 3.6, 3.6, 0.6, segments=8, center=(0, 0, 24.0), mat_idx=3)
    obj = make_obj_from_bm("SM_Academy_Spire", bm, [m_stone, m_dark_stone, m_crimson, m_gold])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Academy_Spire.fbx", uv_scale=0.2)

    # 4. SM_Mana_SkyString (24m glowing sky-string catenary ribbon)
    reset_scene()
    bm = bmesh.new()
    segs = 24
    for i in range(segs):
        t = (i + 0.5) / segs
        x = (t - 0.5) * 24.0
        z = 0.25 + (t - 0.5) ** 2 * 4.5
        slope = math.degrees(math.atan(9.0 * (t - 0.5) / 24.0))
        add_box(bm, (1.08, 0.08, 0.08), center=(x, 0, z), rot_deg=(0, -slope, 0), mat_idx=0)
    obj = make_obj_from_bm("SM_Mana_SkyString", bm, [m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Mana_SkyString.fbx")

    # 5. SM_Rank_Crystal_Monument (8.5m pedestal + floating obelisk crystal)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 3.5, 3.0, 0.6, segments=8, center=(0, 0, 0.3), mat_idx=0)
    add_cylinder(bm, 2.4, 2.0, 1.4, segments=8, center=(0, 0, 1.3), mat_idx=1)
    add_cylinder(bm, 1.8, 1.8, 0.25, segments=8, center=(0, 0, 2.1), mat_idx=2)
    # Floating crystal
    add_cylinder(bm, 0.05, 0.85, 2.6, segments=6, center=(0, 0, 4.2), mat_idx=3)
    add_cylinder(bm, 0.85, 0.05, 2.8, segments=6, center=(0, 0, 6.9), mat_idx=3)
    obj = make_obj_from_bm("SM_Rank_Crystal_Monument", bm, [m_stone, m_dark_stone, m_gold, m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Rank_Crystal_Monument.fbx")

    # 6. SM_Room_Bed (2.1m x 1.2m x 0.9m)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (2.1, 1.2, 0.28), center=(0, 0, 0.24), mat_idx=0)
    add_box(bm, (0.12, 1.24, 0.95), center=(-1.0, 0, 0.475), mat_idx=0)
    add_box(bm, (0.10, 1.24, 0.55), center=(1.0, 0, 0.275), mat_idx=0)
    add_box(bm, (1.92, 1.08, 0.22), center=(0, 0, 0.46), mat_idx=1)
    add_box(bm, (1.35, 1.12, 0.24), center=(0.25, 0, 0.47), mat_idx=2)
    add_box(bm, (0.42, 0.78, 0.14), center=(-0.68, 0, 0.62), mat_idx=1)
    obj = make_obj_from_bm("SM_Room_Bed", bm, [m_oak, m_paper, m_crimson])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Bed.fbx")

    # 7. SM_Room_Desk (1.6m x 0.75m x 0.78m + lamp)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.6, 0.75, 0.06), center=(0, 0, 0.75), mat_idx=0)
    for lx in (-0.72, 0.72):
        for ly in (-0.30, 0.30):
            add_box(bm, (0.07, 0.07, 0.72), center=(lx, ly, 0.36), mat_idx=0)
    # Brass + cyan mana desk lamp
    add_cylinder(bm, 0.10, 0.08, 0.04, segments=12, center=(0.55, -0.18, 0.80), mat_idx=1)
    add_cylinder(bm, 0.02, 0.02, 0.34, segments=10, center=(0.55, -0.18, 0.98), mat_idx=1)
    add_cylinder(bm, 0.12, 0.07, 0.16, segments=12, center=(0.55, -0.18, 1.18), mat_idx=2)
    obj = make_obj_from_bm("SM_Room_Desk", bm, [m_oak, m_brass, m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Desk.fbx")

    # 8. SM_Room_Bookshelf (1.4m x 0.4m x 2.2m)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.4, 0.04, 2.2), center=(0, 0.18, 1.1), mat_idx=0)
    add_box(bm, (0.05, 0.40, 2.2), center=(-0.675, 0, 1.1), mat_idx=0)
    add_box(bm, (0.05, 0.40, 2.2), center=(0.675, 0, 1.1), mat_idx=0)
    for sz in (0.08, 0.58, 1.08, 1.58, 2.16):
        add_box(bm, (1.32, 0.38, 0.04), center=(0, 0, sz), mat_idx=0)
    # Books
    rng = random.Random(42)
    for sz in (0.10, 0.60, 1.10, 1.60):
        x = -0.58
        while x < 0.54:
            bw = rng.uniform(0.04, 0.07)
            bh = rng.uniform(0.24, 0.34)
            m_idx = 1 if rng.random() < 0.45 else 2
            add_box(bm, (bw, 0.24, bh), center=(x + bw * 0.5, 0.02, sz + bh * 0.5), mat_idx=m_idx)
            x += bw + 0.012
    obj = make_obj_from_bm("SM_Room_Bookshelf", bm, [m_oak, m_crimson, m_paper])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Bookshelf.fbx")

    # 9. SM_Room_Wardrobe (1.3m x 0.6m x 2.2m)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.3, 0.6, 2.15), center=(0, 0, 1.075), mat_idx=0)
    add_box(bm, (1.38, 0.66, 0.08), center=(0, 0, 2.19), mat_idx=1)
    add_box(bm, (0.04, 0.05, 0.16), center=(-0.08, -0.32, 1.05), mat_idx=2)
    add_box(bm, (0.04, 0.05, 0.16), center=(0.08, -0.32, 1.05), mat_idx=2)
    obj = make_obj_from_bm("SM_Room_Wardrobe", bm, [m_oak, m_dark_stone, m_brass])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Wardrobe.fbx")

    # 10. SM_Wall_Sconce
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.14, 0.04, 0.36), center=(0, 0.02, 0.18), mat_idx=0)
    add_box(bm, (0.05, 0.22, 0.05), center=(0, -0.10, 0.16), mat_idx=0)
    add_cylinder(bm, 0.07, 0.09, 0.18, segments=10, center=(0, -0.20, 0.26), mat_idx=1)
    obj = make_obj_from_bm("SM_Wall_Sconce", bm, [m_brass, m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Wall_Sconce.fbx")

    # 11. SM_Door_Frame (1.4m opening, 2.5m tall)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.18, 0.32, 2.6), center=(-0.79, 0, 1.3), mat_idx=0)
    add_box(bm, (0.18, 0.32, 2.6), center=(0.79, 0, 1.3), mat_idx=0)
    add_box(bm, (1.76, 0.36, 0.22), center=(0, 0, 2.61), mat_idx=1)
    obj = make_obj_from_bm("SM_Door_Frame", bm, [m_stone, m_dark_stone])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Door_Frame.fbx")

    # 12. SM_Door_Leaf_Oak (1.38m wide x 2.48m tall, pivot on hinge edge X=0, Y=0, Z=0)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.38, 0.08, 2.48), center=(0.69, 0, 1.24), mat_idx=0)
    add_box(bm, (1.38, 0.10, 0.08), center=(0.69, 0, 0.45), mat_idx=1)
    add_box(bm, (1.38, 0.10, 0.08), center=(0.69, 0, 2.05), mat_idx=1)
    add_box(bm, (0.08, 0.14, 0.18), center=(1.24, 0, 1.15), mat_idx=1)
    obj = make_obj_from_bm("SM_Door_Leaf_Oak", bm, [m_oak, m_brass])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Door_Leaf_Oak.fbx", ground_z=True, pivot_xy=(0.0, 0.0))

    # 13. SM_Academy_Banner (0.9m x 2.4m)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.03, 0.03, 1.1, segments=10, center=(0, 0, 2.38), rot_deg=(0, 90, 0), mat_idx=1)
    add_box(bm, (0.86, 0.03, 2.25), center=(0, 0, 1.22), mat_idx=0)
    add_box(bm, (0.28, 0.04, 0.42), center=(0, 0, 1.45), rot_deg=(0, 45, 0), mat_idx=1)
    obj = make_obj_from_bm("SM_Academy_Banner", bm, [m_crimson, m_gold])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Academy_Banner.fbx")

    # 14. SM_Courtyard_Tree (7.5m cypress)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.28, 0.12, 2.2, segments=10, center=(0, 0, 1.1), mat_idx=0)
    for idx, (r1, r2, h, zc) in enumerate(((1.15, 0.85, 2.2, 2.8), (0.95, 0.55, 2.2, 4.4), (0.62, 0.06, 2.0, 6.2))):
        add_cylinder(bm, r1, r2, h, segments=10, center=(0, 0, zc), mat_idx=1)
    obj = make_obj_from_bm("SM_Courtyard_Tree", bm, [m_bark, m_foliage])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Courtyard_Tree.fbx")


# ==============================================================================
# 3. FOREST & ARIA'S CABIN KIT
# ==============================================================================

def build_forest_kit() -> None:
    m_grass = ("M_ForestGround", (0.16, 0.25, 0.12, 1.0))
    m_path = ("M_DirtPath", (0.28, 0.20, 0.14, 1.0))
    m_bark = ("M_ForestBark", (0.20, 0.14, 0.10, 1.0))
    m_birch_bark = ("M_BirchBark", (0.82, 0.80, 0.74, 1.0))
    m_pine = ("M_PineNeedles", (0.09, 0.22, 0.11, 1.0))
    m_crimson_leaf = ("M_CrimsonFoliage", (0.58, 0.12, 0.09, 1.0))
    m_gold_leaf = ("M_GoldenFoliage", (0.76, 0.52, 0.14, 1.0))
    m_rock = ("M_MossyRock", (0.24, 0.26, 0.22, 1.0))
    m_timber = ("M_CabinTimber", (0.30, 0.19, 0.11, 1.0))
    m_iron = ("M_WroughtIron", (0.14, 0.14, 0.16, 1.0))
    m_ember = ("M_EmberGlow", (1.0, 0.38, 0.08, 1.0))
    m_cloth = ("M_CabinCloth", (0.48, 0.15, 0.12, 1.0))

    # 1. SM_Forest_Terrain (600m x 600m undulating valley, flat central clearing around (0,0,0), stream bed, distant ridges)
    reset_scene()
    bm = bmesh.new()
    grid_n = 96
    size = 600.0
    half = size * 0.5
    verts_grid: list[list[bmesh.types.BMVert]] = []
    for iy in range(grid_n + 1):
        row = []
        y = -half + (iy / grid_n) * size
        for ix in range(grid_n + 1):
            x = -half + (ix / grid_n) * size
            r = math.hypot(x, y)
            # Flat cabin clearing within r < 18m, smooth blend up to 40m
            clearing = max(0.0, min(1.0, (r - 18.0) / 26.0))
            hills = (
                math.sin(x * 0.025) * math.cos(y * 0.022) * 3.8
                + math.sin(x * 0.06 + 1.2) * math.sin(y * 0.055) * 1.4
            ) * clearing
            # Distant mountain rim beyond r > 170m
            rim = max(0.0, (r - 170.0) / 130.0) ** 1.7 * 44.0
            # Winding stream bed along x = 28 + 14*sin(y*0.02)
            stream_x = 28.0 + 14.0 * math.sin(y * 0.02)
            d_stream = abs(x - stream_x)
            stream_carve = -2.2 * math.exp(-(d_stream * d_stream) / 36.0) * max(0.0, min(1.0, (r - 14.0) / 12.0))
            z = hills + rim + stream_carve
            row.append(bm.verts.new((x, y, z)))
        verts_grid.append(row)

    for iy in range(grid_n):
        for ix in range(grid_n):
            v00 = verts_grid[iy][ix]
            v10 = verts_grid[iy][ix + 1]
            v11 = verts_grid[iy + 1][ix + 1]
            v01 = verts_grid[iy + 1][ix]
            f = bm.faces.new((v00, v10, v11, v01))
            cx = (v00.co.x + v11.co.x) * 0.5
            cy = (v00.co.y + v11.co.y) * 0.5
            stream_x = 28.0 + 14.0 * math.sin(cy * 0.02)
            # Path / stream bed material vs grass
            if abs(cx - stream_x) < 5.5 or (abs(cx) < 2.2 and -22.0 < cy < 0.0):
                f.material_index = 1
            else:
                f.material_index = 0

    obj = make_obj_from_bm("SM_Forest_Terrain", bm, [m_grass, m_path])
    # Do NOT ground_z on terrain so Z=0 remains the flat cabin clearing!
    finalize_and_export([obj], FOREST_DIR / "SM_Forest_Terrain.fbx", ground_z=False, uv_scale=0.05)

    # 2. SM_Tree_Pine (11.5m tall, root-flared trunk + 6 organic layered bough clusters, smooth shaded)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.56, 0.30, 1.4, segments=12, center=(0, 0, 0.7), mat_idx=0)
    add_cylinder(bm, 0.30, 0.12, 4.0, segments=12, center=(0, 0, 3.3), mat_idx=0)
    rng = random.Random(101)
    for r1, h, zc in ((2.6, 3.2, 4.0), (2.2, 3.0, 5.6), (1.8, 2.8, 7.2), (1.4, 2.6, 8.7), (1.0, 2.2, 10.0), (0.65, 1.8, 11.1)):
        ret = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=12, radius1=r1, radius2=0.08, depth=h, matrix=Matrix.Translation((0, 0, zc)))
        verts = set(ret["verts"])
        for v in verts:
            v.co.x *= rng.uniform(0.88, 1.12)
            v.co.y *= rng.uniform(0.88, 1.12)
        for f in bm.faces:
            if all(v in verts for v in f.verts):
                f.material_index = 1
    obj = make_obj_from_bm("SM_Tree_Pine", bm, [m_bark, m_pine])
    finalize_and_export([obj], FOREST_DIR / "SM_Tree_Pine.fbx", smooth=True)

    # 3. SM_Tree_CrimsonOak (9.5m tall, root-flared trunk + 7 deformed organic crown clusters, smooth shaded)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.85, 0.44, 1.5, segments=12, center=(0, 0, 0.75), mat_idx=0)
    add_cylinder(bm, 0.44, 0.24, 3.4, segments=12, center=(0, 0, 3.1), mat_idx=0)
    rng = random.Random(202)
    clusters = (
        (0.0, 0.0, 5.8, 2.9, 2.1),
        (-1.6, 0.9, 5.1, 2.1, 1.7),
        (1.7, -0.8, 5.3, 2.2, 1.7),
        (0.4, 1.5, 6.7, 2.2, 1.6),
        (-0.8, -1.4, 5.5, 1.9, 1.5),
        (1.1, 1.1, 6.1, 1.8, 1.5),
        (0.0, -0.2, 7.3, 1.7, 1.4),
    )
    for cx, cy, cz, rx, rz in clusters:
        ret = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
        verts = set(ret["verts"])
        for v in verts:
            wob = rng.uniform(0.84, 1.16)
            v.co.x = v.co.x * rx * wob + cx
            v.co.y = v.co.y * rx * wob + cy
            v.co.z = v.co.z * rz * wob + cz
        for f in bm.faces:
            if all(v in verts for v in f.verts):
                f.material_index = 1
    obj = make_obj_from_bm("SM_Tree_CrimsonOak", bm, [m_bark, m_crimson_leaf])
    finalize_and_export([obj], FOREST_DIR / "SM_Tree_CrimsonOak.fbx", smooth=True)

    # 4. SM_Tree_Birch (9.2m tall, root-flared slender trunk + 5 deformed golden-leaf clusters, smooth shaded)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.36, 0.19, 1.2, segments=12, center=(0, 0, 0.6), mat_idx=0)
    add_cylinder(bm, 0.19, 0.09, 4.2, segments=12, center=(0, 0, 3.2), mat_idx=0)
    rng = random.Random(303)
    for cx, cy, cz, rad in ((0, 0, 6.3, 1.9), (-1.1, 0.7, 5.4, 1.4), (1.1, -0.6, 5.6, 1.5), (-0.4, -0.9, 6.6, 1.3), (0.6, 0.8, 7.1, 1.2)):
        ret = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=rad)
        verts = set(ret["verts"])
        for v in verts:
            wob = rng.uniform(0.85, 1.15)
            v.co.x = v.co.x * wob + cx
            v.co.y = v.co.y * wob + cy
            v.co.z = v.co.z * wob * 0.85 + cz
        for f in bm.faces:
            if all(v in verts for v in f.verts):
                f.material_index = 1
    obj = make_obj_from_bm("SM_Tree_Birch", bm, [m_birch_bark, m_gold_leaf])
    finalize_and_export([obj], FOREST_DIR / "SM_Tree_Birch.fbx", smooth=True)

    # 5. SM_Mossy_Boulder
    reset_scene()
    bm = bmesh.new()
    ret = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.2)
    rng = random.Random(7)
    for v in ret["verts"]:
        v.co.x *= 1.25 * rng.uniform(0.85, 1.15)
        v.co.y *= 1.05 * rng.uniform(0.85, 1.15)
        v.co.z *= 0.72 * rng.uniform(0.85, 1.15)
    for f in bm.faces:
        f.material_index = 1 if f.normal.z > 0.45 else 0
    obj = make_obj_from_bm("SM_Mossy_Boulder", bm, [m_rock, m_pine])
    finalize_and_export([obj], FOREST_DIR / "SM_Mossy_Boulder.fbx")

    # 6. SM_Fern_Cluster
    reset_scene()
    bm = bmesh.new()
    for i in range(7):
        ang = i * (360.0 / 7.0)
        rad = math.radians(ang)
        add_box(
            bm,
            (0.95, 0.24, 0.03),
            center=(math.cos(rad) * 0.42, math.sin(rad) * 0.42, 0.30),
            rot_deg=(0, -28, ang),
            mat_idx=0,
        )
    obj = make_obj_from_bm("SM_Fern_Cluster", bm, [m_pine])
    finalize_and_export([obj], FOREST_DIR / "SM_Fern_Cluster.fbx")

    # 7. SM_Cabin_Campfire (stone ring + logs + glowing embers)
    reset_scene()
    bm = bmesh.new()
    for i in range(10):
        ang = math.radians(i * 36.0)
        add_box(bm, (0.28, 0.22, 0.18), center=(math.cos(ang) * 0.65, math.sin(ang) * 0.65, 0.09), rot_deg=(0, 0, i * 36.0), mat_idx=0)
    for i in range(4):
        ang = i * 45.0
        add_cylinder(bm, 0.07, 0.06, 0.9, segments=8, center=(0, 0, 0.14), rot_deg=(75, 0, ang), mat_idx=1)
    add_cylinder(bm, 0.36, 0.15, 0.22, segments=10, center=(0, 0, 0.11), mat_idx=2)
    obj = make_obj_from_bm("SM_Cabin_Campfire", bm, [m_rock, m_timber, m_ember])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Campfire.fbx")

    # 8. SM_Cabin_Cot
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (2.0, 0.95, 0.18), center=(0, 0, 0.30), mat_idx=0)
    for lx in (-0.90, 0.90):
        for ly in (-0.40, 0.40):
            add_box(bm, (0.07, 0.07, 0.28), center=(lx, ly, 0.14), mat_idx=0)
    add_box(bm, (1.88, 0.86, 0.14), center=(0, 0, 0.44), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Cot", bm, [m_timber, m_cloth])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Cot.fbx")

    # 9. SM_Cabin_Table (map table + brass lantern)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.55, 0.95, 0.07), center=(0, 0, 0.76), mat_idx=0)
    for lx in (-0.66, 0.66):
        for ly in (-0.38, 0.38):
            add_box(bm, (0.09, 0.09, 0.74), center=(lx, ly, 0.37), mat_idx=0)
    # Lantern
    add_cylinder(bm, 0.10, 0.10, 0.04, segments=10, center=(0.45, -0.22, 0.81), mat_idx=1)
    add_cylinder(bm, 0.08, 0.08, 0.18, segments=10, center=(0.45, -0.22, 0.92), mat_idx=2)
    add_cylinder(bm, 0.11, 0.03, 0.09, segments=10, center=(0.45, -0.22, 1.05), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Table", bm, [m_timber, m_iron, m_ember])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Table.fbx")

    # 10. SM_Cabin_WeaponRack
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.5, 0.36, 0.08), center=(0, 0, 0.04), mat_idx=0)
    add_box(bm, (0.08, 0.10, 1.55), center=(-0.68, 0, 0.80), mat_idx=0)
    add_box(bm, (0.08, 0.10, 1.55), center=(0.68, 0, 0.80), mat_idx=0)
    add_box(bm, (1.44, 0.08, 0.08), center=(0, 0, 0.65), mat_idx=0)
    add_box(bm, (1.44, 0.08, 0.08), center=(0, 0, 1.35), mat_idx=0)
    add_box(bm, (1.40, 0.12, 0.04), center=(0, 0, 1.56), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_WeaponRack", bm, [m_timber, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_WeaponRack.fbx")

    # 11. SM_Cabin_Door_Timber (hinge-pivoted at X=0, Y=0, Z=0)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.30, 0.08, 2.38), center=(0.65, 0, 1.19), mat_idx=0)
    add_box(bm, (1.30, 0.11, 0.09), center=(0.65, 0, 0.45), mat_idx=1)
    add_box(bm, (1.30, 0.11, 0.09), center=(0.65, 0, 1.92), mat_idx=1)
    add_box(bm, (0.08, 0.14, 0.16), center=(1.16, 0, 1.12), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Door_Timber", bm, [m_timber, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Door_Timber.fbx", ground_z=True, pivot_xy=(0.0, 0.0))

    # 12. SM_Cabin_Crate
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.85, 0.85, 0.85), center=(0, 0, 0.425), mat_idx=0)
    add_box(bm, (0.89, 0.89, 0.08), center=(0, 0, 0.08), mat_idx=1)
    add_box(bm, (0.89, 0.89, 0.08), center=(0, 0, 0.77), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Crate", bm, [m_timber, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Crate.fbx")

    # 13. SM_Ancient_Ruin_Arch (5.0m wide x 5.4m tall)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.85, 0.85, 3.8), center=(-2.0, 0, 1.9), mat_idx=0)
    add_box(bm, (0.85, 0.85, 3.4), center=(2.0, 0, 1.7), mat_idx=0)
    add_box(bm, (5.2, 0.95, 0.75), center=(0, 0, 4.15), rot_deg=(0, 2.5, 0), mat_idx=0)
    add_box(bm, (1.1, 1.1, 0.40), center=(-2.0, 0, 0.2), mat_idx=1)
    add_box(bm, (1.1, 1.1, 0.40), center=(2.0, 0, 0.2), mat_idx=1)
    obj = make_obj_from_bm("SM_Ancient_Ruin_Arch", bm, [m_rock, m_pine])
    finalize_and_export([obj], FOREST_DIR / "SM_Ancient_Ruin_Arch.fbx")


def build_shared_kit() -> None:
    m_slate = ("M_DarkSlate", (0.16, 0.18, 0.24, 1.0))
    m_gold = ("M_GoldTrim", (0.92, 0.74, 0.26, 1.0))
    m_cyan = ("M_ManaCyan", (0.15, 0.85, 1.0, 1.0))
    m_crimson = ("M_CrimsonGlow", (0.95, 0.18, 0.12, 1.0))
    m_bark = ("M_ForestBark", (0.20, 0.14, 0.10, 1.0))
    m_moss = ("M_MossyRock", (0.20, 0.28, 0.18, 1.0))
    m_ember = ("M_EmberGlow", (1.0, 0.38, 0.08, 1.0))

    # 1. SM_Rift_Sentinel (2.4m tall armored floating Gothic crystal sentinel)
    reset_scene()
    bm = bmesh.new()
    # Lower crystal spire + armored torso + pauldrons + helm + 4 orbiting wing-blades + glowing core
    add_cylinder(bm, 0.04, 0.36, 0.90, segments=6, center=(0, 0, 0.65), mat_idx=2)
    add_box(bm, (0.58, 0.42, 0.82), center=(0, 0, 1.48), mat_idx=0)
    add_box(bm, (0.96, 0.48, 0.26), center=(0, 0, 1.82), mat_idx=1)
    add_cylinder(bm, 0.22, 0.05, 0.50, segments=6, center=(0, 0, 2.18), mat_idx=0)
    add_cylinder(bm, 0.18, 0.18, 0.20, segments=8, center=(0, -0.18, 1.50), rot_deg=(90, 0, 0), mat_idx=2)
    for sx in (-0.72, 0.72):
        add_box(bm, (0.12, 0.22, 1.15), center=(sx, 0.10, 1.60), rot_deg=(0, 14 if sx > 0 else -14, 0), mat_idx=0)
        add_box(bm, (0.06, 0.16, 0.85), center=(sx * 1.25, 0.18, 1.42), rot_deg=(0, 22 if sx > 0 else -22, 0), mat_idx=2)
    obj = make_obj_from_bm("SM_Rift_Sentinel", bm, [m_slate, m_gold, m_cyan])
    finalize_and_export([obj], SHARED_DIR / "SM_Rift_Sentinel.fbx")

    # 2. SM_Forest_Stalker (2.2m horned woodland shadow-golem with mossy bark plates & ember eyes)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.30, 0.30, 0.85), center=(-0.26, 0, 0.425), mat_idx=0)
    add_box(bm, (0.30, 0.30, 0.85), center=(0.26, 0, 0.425), mat_idx=0)
    add_box(bm, (0.92, 0.56, 0.86), center=(0, 0, 1.28), mat_idx=0)
    add_box(bm, (1.06, 0.62, 0.30), center=(0, 0, 1.62), mat_idx=1)
    add_box(bm, (0.28, 0.28, 0.92), center=(-0.62, -0.08, 1.18), rot_deg=(12, 0, 0), mat_idx=0)
    add_box(bm, (0.28, 0.28, 0.92), center=(0.62, -0.08, 1.18), rot_deg=(12, 0, 0), mat_idx=0)
    add_box(bm, (0.44, 0.42, 0.42), center=(0, -0.06, 1.92), mat_idx=1)
    for hx in (-0.22, 0.22):
        add_cylinder(bm, 0.08, 0.015, 0.55, segments=8, center=(hx, -0.04, 2.24), rot_deg=(-15, 22 if hx > 0 else -22, 0), mat_idx=0)
    for ex in (-0.11, 0.11):
        add_box(bm, (0.09, 0.06, 0.06), center=(ex, -0.28, 1.95), mat_idx=2)
    obj = make_obj_from_bm("SM_Forest_Stalker", bm, [m_bark, m_moss, m_ember])
    finalize_and_export([obj], SHARED_DIR / "SM_Forest_Stalker.fbx")

    # 3. SM_Resonance_Shard (faceted crystal diamond surrounded by angled gold-mana ring)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.01, 0.26, 0.42, segments=6, center=(0, 0, 0.35), mat_idx=0)
    add_cylinder(bm, 0.26, 0.01, 0.46, segments=6, center=(0, 0, 0.79), mat_idx=0)
    # Angled gold ring built from 16 segments
    segs = 16
    rad = 0.44
    tilt = Euler((math.radians(28), math.radians(18), 0)).to_matrix().to_4x4()
    for i in range(segs):
        a0 = (i / segs) * math.tau
        cx = math.cos(a0) * rad
        cy = math.sin(a0) * rad
        p = Matrix.Translation((0, 0, 0.56)) @ tilt @ Vector((cx, cy, 0))
        add_box(bm, (0.05, 0.18, 0.05), center=(p.x, p.y, p.z), rot_deg=(28, 18, math.degrees(a0)), mat_idx=1)
    obj = make_obj_from_bm("SM_Resonance_Shard", bm, [m_cyan, m_gold])
    finalize_and_export([obj], SHARED_DIR / "SM_Resonance_Shard.fbx", smooth=True)

    # 4. SM_Telegraph_Ring (clean flat circular rune ring mesh, radius 140cm = 1.4m)
    reset_scene()
    bm = bmesh.new()
    segs = 32
    r_out = 1.40
    r_in = 1.18
    for i in range(segs):
        a0 = (i / segs) * math.tau
        a1 = ((i + 1) / segs) * math.tau
        v0 = bm.verts.new((math.cos(a0) * r_in, math.sin(a0) * r_in, 0.02))
        v1 = bm.verts.new((math.cos(a0) * r_out, math.sin(a0) * r_out, 0.02))
        v2 = bm.verts.new((math.cos(a1) * r_out, math.sin(a1) * r_out, 0.02))
        v3 = bm.verts.new((math.cos(a1) * r_in, math.sin(a1) * r_in, 0.02))
        f = bm.faces.new((v0, v1, v2, v3))
        f.material_index = 0
    obj = make_obj_from_bm("SM_Telegraph_Ring", bm, [m_crimson])
    finalize_and_export([obj], SHARED_DIR / "SM_Telegraph_Ring.fbx", ground_z=False)


def main() -> None:
    print("[Wave1A] Exporting StrandFluid Hair Static Meshes...")
    export_hair_from_strandfluid(
        ROOT / "Content" / "Characters" / "Aria" / "Meshy_Aria_Rigged" / "Aria_UE5_StrandFluid.blend",
        "Hair_LongSilk",
        ROOT / "Content" / "Characters" / "Aria" / "SM_Aria_Hair_LongSilk.fbx",
        max_strands=1400,
        sample_pts=10,
        root_width=0.0085,
        tip_width=0.0018,
        mat_name="M_AriaHair",
    )
    export_hair_from_strandfluid(
        ROOT / "Content" / "Characters" / "Zero" / "Meshy_Zero_Rigged" / "Zero_UE5_StrandFluid.blend",
        "Hair_ShortFlow",
        ROOT / "Content" / "Characters" / "Zero" / "SM_Zero_Hair_ShortFlow.fbx",
        max_strands=1100,
        sample_pts=8,
        root_width=0.0075,
        tip_width=0.0016,
        mat_name="M_ZeroHair",
    )

    print("[Wave1A] Building Academy & Zero's Room Kit...")
    build_academy_kit()

    print("[Wave1A] Building Forest & Aria's Cabin Kit...")
    build_forest_kit()

    print("[Wave1A] Building Shared Combat & Collectible Kit...")
    build_shared_kit()
    print("[Wave1A] All 33 FBXs generated cleanly!")


if __name__ == "__main__":
    main()
