r"""High-Fidelity Headless Blender 4.2 World & Asset Generator for Crimson Zero.

Run:
  "C:\Users\javic\AppData\Local\Programs\Blender Foundation\blender-4.2.9-windows-x64\blender.exe" --background --python Tools/generate_world_assets_blender.py

Generates UV-mapped, multi-material-slot FBXs (Z-up, cm scale in UE5,
grounded Z=0 pivots, hinge-edge pivots for doors, 0 .blend1 backups):
  - Hair: Content/Characters/{Aria,Zero}/SM_*_Hair_*.fbx
  - Academy Kit (17 FBXs): Content/Environments/Academy/FBX/
  - Forest & Cabin Kit (21 FBXs): Content/Environments/Forest/FBX/
  - Shared Combat & Collectible Kit (4 FBXs): Content/Environments/Shared/FBX/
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


def ensure_uv_box_missing(obj: bpy.types.Object, scale: float = 0.5) -> None:
    """Populate box UVs only on faces whose loops still have (0,0) UVs (preserves explicit 0..1 card UVs)."""
    mesh = obj.data
    if not mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap")
    bm = bmesh.new()
    bm.from_mesh(mesh)
    uv_layer = bm.loops.layers.uv.verify()
    for face in bm.faces:
        # Check if face already has non-zero explicit UVs (e.g. botanical leaf cards)
        has_uv = any(loop[uv_layer].uv.length > 1e-4 for loop in face.loops)
        if has_uv:
            continue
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
    uv_scale: float = 0.5,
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

    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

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

    ensure_uv_box_missing(obj, scale=uv_scale)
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
) -> list[bmesh.types.BMVert]:
    mat = Matrix.Translation(center) @ Euler([math.radians(a) for a in rot_deg]).to_matrix().to_4x4()
    ret = bmesh.ops.create_cube(bm, size=1.0)
    verts = ret["verts"]
    sx, sy, sz = size
    for v in verts:
        v.co.x *= sx
        v.co.y *= sy
        v.co.z *= sz
        v.co = mat @ v.co
    vset = set(verts)
    for f in bm.faces:
        if all(v in vset for v in f.verts):
            f.material_index = mat_idx
    return verts


def add_cylinder(
    bm: bmesh.types.BMesh,
    radius1: float,
    radius2: float,
    depth: float,
    segments: int = 12,
    center: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rot_deg: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat_idx: int = 0,
) -> list[bmesh.types.BMVert]:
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
    verts = ret["verts"]
    vset = set(verts)
    for f in bm.faces:
        if all(v in vset for v in f.verts):
            f.material_index = mat_idx
    return verts


def add_tapered_limb(
    bm: bmesh.types.BMesh,
    pts: list[Vector],
    radii: list[float],
    segments: int = 8,
    mat_idx: int = 0,
    uv_layer=None,
) -> None:
    """Build a smooth cylindrical limb along 3D polyline with cylindrical UVs."""
    rings: list[list[bmesh.types.BMVert]] = []
    cum_len = 0.0
    v_coords = [0.0]
    for i in range(1, len(pts)):
        cum_len += (pts[i] - pts[i - 1]).length
        v_coords.append(cum_len)

    for i, p in enumerate(pts):
        tang = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if tang.length < 1e-5:
            tang = Vector((0, 0, 1))
        ref = Vector((1, 0, 0)) if abs(tang.x) < 0.85 else Vector((0, 1, 0))
        u_ax = tang.cross(ref).normalized()
        v_ax = tang.cross(u_ax).normalized()
        r = radii[i]
        ring = []
        for s in range(segments):
            ang = (s / segments) * math.tau
            pos = p + (u_ax * math.cos(ang) + v_ax * math.sin(ang)) * r
            ring.append(bm.verts.new(pos))
        rings.append(ring)

    for i in range(len(rings) - 1):
        r0, r1 = rings[i], rings[i + 1]
        v0, v1 = v_coords[i] * 0.5, v_coords[i + 1] * 0.5
        for s in range(segments):
            sn = (s + 1) % segments
            u0, u1 = s / segments, (s + 1) / segments
            f = bm.faces.new((r0[s], r0[sn], r1[sn], r1[s]))
            f.material_index = mat_idx
            if uv_layer is not None:
                for loop, uv in zip(f.loops, ((u0, v0), (u1, v0), (u1, v1), (u0, v1))):
                    loop[uv_layer].uv = uv


def add_foliage_card(
    bm: bmesh.types.BMesh,
    uv_layer,
    center: Vector,
    rot_deg: tuple[float, float, float],
    width: float,
    height: float,
    arch: float = 0.16,
    mat_idx: int = 1,
) -> None:
    """Create a curved 2x2 quad botanical foliage card with exact 0..1 UVs."""
    mat = Matrix.Translation(center) @ Euler([math.radians(a) for a in rot_deg]).to_matrix().to_4x4()
    grid_v: list[list[bmesh.types.BMVert]] = []
    for iy in range(3):
        ty = iy / 2.0
        y = (ty - 0.5) * height
        row = []
        for ix in range(3):
            tx = ix / 2.0
            x = (tx - 0.5) * width
            z = -arch * ((tx - 0.5) ** 2 * 2.0 + (ty - 0.5) ** 2 * 2.0) * min(width, height)
            row.append(bm.verts.new(mat @ Vector((x, y, z))))
        grid_v.append(row)

    for iy in range(2):
        for ix in range(2):
            v00 = grid_v[iy][ix]
            v10 = grid_v[iy][ix + 1]
            v11 = grid_v[iy + 1][ix + 1]
            v01 = grid_v[iy + 1][ix]
            f = bm.faces.new((v00, v10, v11, v01))
            f.material_index = mat_idx
            uvs = [
                (ix / 2.0, iy / 2.0),
                ((ix + 1) / 2.0, iy / 2.0),
                ((ix + 1) / 2.0, (iy + 1) / 2.0),
                (ix / 2.0, (iy + 1) / 2.0),
            ]
            for loop, uv in zip(f.loops, uvs):
                loop[uv_layer].uv = uv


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
# 1. HAIR STATIC MESHES (preserved for asset completeness)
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
    if not blend_path.is_file():
        return
    bpy.ops.wm.open_mainfile(filepath=str(blend_path))
    curves_obj = bpy.data.objects[curves_obj_name]
    arm_obj = bpy.data.objects["SmartRigArmature"]
    head_bone = arm_obj.pose.bones["head"]
    head_world = arm_obj.matrix_world @ head_bone.matrix

    c_world = curves_obj.matrix_world.copy()
    if c_world.translation.length < 1e-4 and curves_obj.matrix_basis.translation.length > 0.1:
        c_world = curves_obj.matrix_basis.copy()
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
        pts = []
        for s in range(sample_pts):
            t = s / (sample_pts - 1)
            f_idx = t * (len(pts_raw) - 1)
            i0 = int(f_idx)
            i1 = min(i0 + 1, len(pts_raw) - 1)
            pts.append(pts_raw[i0].lerp(pts_raw[i1], f_idx - i0))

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
            rings.append([bm.verts.new(p - side * w), bm.verts.new(p + side * w), bm.verts.new(p + up_n * (w * 0.45))])

        for s in range(len(rings) - 1):
            v0_l, v0_r, v0_b = rings[s]
            v1_l, v1_r, v1_b = rings[s + 1]
            v0_uv, v1_uv = s / (len(rings) - 1), (s + 1) / (len(rings) - 1)
            for (a, b, c, d, u0, u1) in (
                (v0_l, v0_r, v1_r, v1_l, 0.0, 1.0),
                (v0_r, v0_b, v1_b, v1_r, 0.5, 1.0),
                (v0_b, v0_l, v1_l, v1_b, 0.0, 0.5),
            ):
                try:
                    face = bm.faces.new((a, b, c, d))
                    for loop, uv in zip(face.loops, ((u0, v0_uv), (u1, v0_uv), (u1, v1_uv), (u0, v1_uv))):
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
    print(f"[Wave1A] Exported Hair {out_fbx.relative_to(ROOT)} ({out_path_kb(out_fbx)} KB)")


def out_path_kb(p: Path) -> int:
    return p.stat().st_size // 1024 if p.exists() else 0


# ==============================================================================
# 2. GOTHIC LUMERIS ACADEMY & ZERO'S ROOM 9 KIT (17 FBXs)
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
    m_stained = ("M_StainedGlass", (0.32, 0.72, 0.95, 1.0))
    m_paper = ("M_Parchment", (0.85, 0.80, 0.68, 1.0))
    m_bark = ("M_BirchBark", (0.45, 0.40, 0.34, 1.0))
    m_foliage = ("M_FoliageBirch", (0.22, 0.42, 0.18, 1.0))
    m_iron = ("M_WroughtIron", (0.14, 0.14, 0.16, 1.0))
    m_water = ("M_WaterSurface", (0.10, 0.35, 0.45, 1.0))

    # 1. SM_Zero_BoStaff (185cm)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.017, 0.017, 1.85, segments=14, center=(0, 0, 0.925), mat_idx=0)
    add_cylinder(bm, 0.021, 0.019, 0.11, segments=14, center=(0, 0, 0.055), mat_idx=1)
    add_cylinder(bm, 0.019, 0.021, 0.11, segments=14, center=(0, 0, 1.795), mat_idx=1)
    add_cylinder(bm, 0.020, 0.020, 0.24, segments=14, center=(0, 0, 0.925), mat_idx=1)
    obj = make_obj_from_bm("SM_Zero_BoStaff", bm, [m_lacquer, m_brass])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Zero_BoStaff.fbx", smooth=True)

    # 2. SM_Gothic_Archway (fluted twin columns, carved capitals, ribbed voussoirs & keystone)
    reset_scene()
    bm = bmesh.new()
    for sx in (-1.85, 1.85):
        add_box(bm, (0.82, 0.82, 0.32), center=(sx, 0, 0.16), mat_idx=1)
        add_box(bm, (0.70, 0.70, 0.22), center=(sx, 0, 0.43), mat_idx=0)
        # Twin fluted columns
        for dy in (-0.16, 0.16):
            add_cylinder(bm, 0.22, 0.20, 3.1, segments=12, center=(sx, dy, 2.08), mat_idx=0)
        add_box(bm, (0.78, 0.78, 0.28), center=(sx, 0, 3.75), mat_idx=1)
    for i in range(7):
        t = i / 6.0
        ang = math.radians(12 + t * 62)
        x = -1.85 + math.cos(ang) * 1.85
        z = 3.85 + math.sin(ang) * 1.75
        add_box(bm, (0.48, 0.66, 0.52), center=(x, 0, z), rot_deg=(0, -math.degrees(ang), 0), mat_idx=0)
        add_box(bm, (0.48, 0.66, 0.52), center=(-x, 0, z), rot_deg=(0, math.degrees(ang), 0), mat_idx=0)
    add_box(bm, (0.46, 0.76, 0.62), center=(0, 0, 5.52), mat_idx=1)
    obj = make_obj_from_bm("SM_Gothic_Archway", bm, [m_stone, m_dark_stone])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Gothic_Archway.fbx")

    # 3. SM_Academy_Spire (stepped octagonal plinth, 4 flying buttresses, lancet stained glass, gallery, ribbed slate spire & gilded finial)
    reset_scene()
    bm = bmesh.new()
    # Stepped octagonal plinth
    add_cylinder(bm, 5.4, 5.0, 1.4, segments=8, center=(0, 0, 0.7), mat_idx=1)
    add_cylinder(bm, 4.7, 4.4, 1.2, segments=8, center=(0, 0, 2.0), mat_idx=0)
    # Main tower shaft + 8 fluted pilasters
    add_cylinder(bm, 3.9, 3.5, 14.5, segments=8, center=(0, 0, 9.8), mat_idx=0)
    for i in range(8):
        ang = i * 45.0
        rad = math.radians(ang)
        px, py = math.cos(rad) * 3.7, math.sin(rad) * 3.7
        add_box(bm, (0.45, 0.45, 14.5), center=(px, py, 9.8), rot_deg=(0, 0, ang), mat_idx=0)
    # 4 arched flying buttresses
    for i in range(4):
        ang = i * 90.0 + 45.0
        rad = math.radians(ang)
        add_box(bm, (1.6, 0.65, 8.5), center=(math.cos(rad) * 4.5, math.sin(rad) * 4.5, 6.2), rot_deg=(0, 0, ang), mat_idx=1)
        add_box(bm, (2.2, 0.50, 0.55), center=(math.cos(rad) * 3.9, math.sin(rad) * 3.9, 11.2), rot_deg=(0, -28, ang), mat_idx=0)
    # Lancet stained-glass windows on 4 faces
    for i in range(4):
        ang = i * 90.0
        rad = math.radians(ang)
        wx, wy = math.cos(rad) * 3.55, math.sin(rad) * 3.55
        add_box(bm, (0.25, 1.15, 5.4), center=(wx, wy, 12.2), rot_deg=(0, 0, ang), mat_idx=4)
    # Corbelled gallery + ribbed slate spire + gilded arcane finial
    add_cylinder(bm, 4.3, 4.3, 1.1, segments=8, center=(0, 0, 17.6), mat_idx=1)
    add_cylinder(bm, 3.8, 3.2, 7.0, segments=8, center=(0, 0, 21.6), mat_idx=0)
    add_cylinder(bm, 3.9, 3.9, 0.6, segments=8, center=(0, 0, 25.3), mat_idx=3)
    add_cylinder(bm, 3.5, 0.14, 14.0, segments=8, center=(0, 0, 32.6), mat_idx=1)
    add_cylinder(bm, 0.32, 0.04, 3.2, segments=8, center=(0, 0, 41.0), mat_idx=3)
    obj = make_obj_from_bm("SM_Academy_Spire", bm, [m_stone, m_dark_stone, m_crimson, m_gold, m_stained])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Academy_Spire.fbx", uv_scale=0.18)

    # 4. SM_Mana_SkyString (twisted luminous double-helix catenary arc)
    reset_scene()
    bm = bmesh.new()
    segs = 32
    for strand in (0, 1):
        phase = strand * math.pi
        for i in range(segs):
            t = (i + 0.5) / segs
            x = (t - 0.5) * 24.0
            twist = t * math.tau * 3.0 + phase
            y = math.cos(twist) * 0.22
            z = 0.25 + (t - 0.5) ** 2 * 4.5 + math.sin(twist) * 0.18
            slope = math.degrees(math.atan(9.0 * (t - 0.5) / 24.0))
            add_box(bm, (0.85, 0.07, 0.07), center=(x, y, z), rot_deg=(0, -slope, 0), mat_idx=0)
    obj = make_obj_from_bm("SM_Mana_SkyString", bm, [m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Mana_SkyString.fbx")

    # 5. SM_Rank_Crystal_Monument (stepped dais, 4 rune obelisks, levitating crystal core, twin gold astrolabe rings)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 3.8, 3.4, 0.5, segments=8, center=(0, 0, 0.25), mat_idx=0)
    add_cylinder(bm, 3.0, 2.7, 0.6, segments=8, center=(0, 0, 0.80), mat_idx=1)
    add_cylinder(bm, 2.3, 2.3, 0.25, segments=8, center=(0, 0, 1.22), mat_idx=2)
    for i in range(4):
        ang = i * 90.0 + 45.0
        rad = math.radians(ang)
        ox, oy = math.cos(rad) * 2.5, math.sin(rad) * 2.5
        add_box(bm, (0.48, 0.48, 3.4), center=(ox, oy, 2.4), rot_deg=(0, 0, ang), mat_idx=1)
        add_cylinder(bm, 0.34, 0.04, 0.8, segments=4, center=(ox, oy, 4.5), rot_deg=(0, 0, ang + 45), mat_idx=2)
    # Levitating faceted crystal core
    add_cylinder(bm, 0.04, 0.92, 2.6, segments=6, center=(0, 0, 4.2), mat_idx=3)
    add_cylinder(bm, 0.92, 0.04, 2.8, segments=6, center=(0, 0, 6.9), mat_idx=3)
    # Twin concentric gold astrolabe rings
    for ring_rad, tilt_deg in ((2.1, (26, 12, 0)), (1.65, (-32, 22, 15))):
        tilt = Euler([math.radians(a) for a in tilt_deg]).to_matrix().to_4x4()
        for i in range(20):
            a0 = (i / 20) * math.tau
            p = Matrix.Translation((0, 0, 5.5)) @ tilt @ Vector((math.cos(a0) * ring_rad, math.sin(a0) * ring_rad, 0))
            add_box(bm, (0.10, 0.68, 0.10), center=(p.x, p.y, p.z), rot_deg=(tilt_deg[0], tilt_deg[1], math.degrees(a0)), mat_idx=2)
    obj = make_obj_from_bm("SM_Rank_Crystal_Monument", bm, [m_stone, m_dark_stone, m_gold, m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Rank_Crystal_Monument.fbx")

    # 6. SM_Stone_Balustrade (4m ornate balustrade)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (4.0, 0.36, 0.18), center=(0, 0, 0.09), mat_idx=1)
    add_box(bm, (4.0, 0.38, 0.16), center=(0, 0, 1.05), mat_idx=0)
    add_box(bm, (0.44, 0.44, 1.22), center=(-1.8, 0, 0.61), mat_idx=0)
    add_box(bm, (0.44, 0.44, 1.22), center=(1.8, 0, 0.61), mat_idx=0)
    for bx in (-1.2, -0.6, 0.0, 0.6, 1.2):
        add_cylinder(bm, 0.09, 0.07, 0.80, segments=10, center=(bx, 0, 0.58), mat_idx=0)
    obj = make_obj_from_bm("SM_Stone_Balustrade", bm, [m_stone, m_dark_stone])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Stone_Balustrade.fbx")

    # 7. SM_Courtyard_Lantern (3.6m lamppost)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.32, 0.24, 0.5, segments=8, center=(0, 0, 0.25), mat_idx=0)
    add_cylinder(bm, 0.10, 0.07, 2.8, segments=10, center=(0, 0, 1.85), mat_idx=1)
    add_cylinder(bm, 0.22, 0.26, 0.36, segments=6, center=(0, 0, 3.40), mat_idx=2)
    add_cylinder(bm, 0.30, 0.04, 0.28, segments=6, center=(0, 0, 3.72), mat_idx=1)
    obj = make_obj_from_bm("SM_Courtyard_Lantern", bm, [m_stone, m_iron, m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Courtyard_Lantern.fbx")

    # 8. SM_Courtyard_Fountain (tiered ornate stone water basin)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 2.8, 2.9, 0.55, segments=16, center=(0, 0, 0.275), mat_idx=0)
    add_cylinder(bm, 2.5, 2.5, 0.08, segments=16, center=(0, 0, 0.48), mat_idx=2)
    add_cylinder(bm, 0.65, 0.45, 1.3, segments=12, center=(0, 0, 1.0), mat_idx=1)
    add_cylinder(bm, 1.35, 1.50, 0.25, segments=16, center=(0, 0, 1.72), mat_idx=0)
    add_cylinder(bm, 0.30, 0.15, 0.90, segments=10, center=(0, 0, 2.25), mat_idx=1)
    obj = make_obj_from_bm("SM_Courtyard_Fountain", bm, [m_stone, m_dark_stone, m_water])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Courtyard_Fountain.fbx", smooth=True)

    # 9. SM_Courtyard_Tree (carved planter + sculpted trunk + 75+ foliage cards)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    add_cylinder(bm, 1.15, 1.25, 0.55, segments=8, center=(0, 0, 0.275), mat_idx=2)
    add_tapered_limb(bm, [Vector((0, 0, 0.4)), Vector((0.05, 0, 1.8)), Vector((-0.05, 0.08, 3.2))], [0.28, 0.20, 0.12], segments=10, mat_idx=0, uv_layer=uv_layer)
    rng = random.Random(55)
    for b in range(5):
        ang = b * 72.0
        rad = math.radians(ang)
        p0 = Vector((0, 0, 2.7))
        p1 = Vector((math.cos(rad) * 1.1, math.sin(rad) * 1.1, 3.9))
        add_tapered_limb(bm, [p0, p1], [0.12, 0.05], segments=6, mat_idx=0, uv_layer=uv_layer)
    for _ in range(80):
        ang = rng.uniform(0, math.tau)
        r = rng.uniform(0.3, 1.9)
        z = rng.uniform(3.1, 5.4)
        add_foliage_card(
            bm, uv_layer,
            Vector((math.cos(ang) * r, math.sin(ang) * r, z)),
            (rng.uniform(-42, 42), rng.uniform(-35, 35), rng.uniform(0, 360)),
            rng.uniform(0.85, 1.35), rng.uniform(0.85, 1.35), arch=0.18, mat_idx=1,
        )
    obj = make_obj_from_bm("SM_Courtyard_Tree", bm, [m_bark, m_foliage, m_stone])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Courtyard_Tree.fbx", smooth=True)

    # 10. SM_Room_Bed (four-poster oak frame + sculpted draped duvet & pillows)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (2.15, 1.28, 0.26), center=(0, 0, 0.28), mat_idx=0)
    for px in (-1.02, 1.02):
        for py in (-0.58, 0.58):
            add_cylinder(bm, 0.055, 0.045, 1.95 if px < 0 else 1.65, segments=10, center=(px, py, 0.97 if px < 0 else 0.82), mat_idx=0)
    add_box(bm, (0.08, 1.18, 0.90), center=(-1.02, 0, 0.72), mat_idx=0)
    add_box(bm, (1.94, 1.12, 0.24), center=(0, 0, 0.50), mat_idx=1)
    add_box(bm, (1.42, 1.18, 0.28), center=(0.24, 0, 0.53), mat_idx=2)
    add_box(bm, (0.44, 0.46, 0.14), center=(-0.70, -0.26, 0.68), rot_deg=(0, 12, 6), mat_idx=1)
    add_box(bm, (0.44, 0.46, 0.14), center=(-0.70, 0.26, 0.68), rot_deg=(0, 12, -6), mat_idx=1)
    obj = make_obj_from_bm("SM_Room_Bed", bm, [m_oak, m_paper, m_crimson])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Bed.fbx")

    # 11. SM_Room_Desk (turned legs, open grimoire, scroll, brass crystal lamp)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.65, 0.78, 0.06), center=(0, 0, 0.76), mat_idx=0)
    add_box(bm, (1.52, 0.68, 0.14), center=(0, 0, 0.66), mat_idx=0)
    for lx in (-0.72, 0.72):
        for ly in (-0.30, 0.30):
            add_cylinder(bm, 0.045, 0.032, 0.73, segments=10, center=(lx, ly, 0.365), mat_idx=0)
    # Open grimoire & scroll
    add_box(bm, (0.22, 0.30, 0.03), center=(-0.22, -0.05, 0.80), rot_deg=(0, -10, 8), mat_idx=3)
    add_box(bm, (0.22, 0.30, 0.03), center=(0.00, -0.05, 0.80), rot_deg=(0, 10, 8), mat_idx=3)
    # Brass crystal lamp
    add_cylinder(bm, 0.10, 0.08, 0.04, segments=12, center=(0.56, -0.18, 0.81), mat_idx=1)
    add_cylinder(bm, 0.02, 0.02, 0.34, segments=10, center=(0.56, -0.18, 0.99), mat_idx=1)
    add_cylinder(bm, 0.12, 0.07, 0.18, segments=12, center=(0.56, -0.18, 1.19), mat_idx=2)
    obj = make_obj_from_bm("SM_Room_Desk", bm, [m_oak, m_brass, m_cyan, m_paper])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Desk.fbx")

    # 12. SM_Room_Bookshelf (arched bookcase with 32 varied books)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.44, 0.04, 2.25), center=(0, 0.18, 1.125), mat_idx=0)
    add_box(bm, (0.06, 0.42, 2.25), center=(-0.69, 0, 1.125), mat_idx=0)
    add_box(bm, (0.06, 0.42, 2.25), center=(0.69, 0, 1.125), mat_idx=0)
    for sz in (0.08, 0.58, 1.08, 1.58, 2.18):
        add_box(bm, (1.34, 0.40, 0.045), center=(0, 0, sz), mat_idx=0)
    rng = random.Random(42)
    for sz in (0.10, 0.60, 1.10, 1.60):
        x = -0.58
        while x < 0.54:
            bw, bh = rng.uniform(0.04, 0.068), rng.uniform(0.24, 0.36)
            add_box(bm, (bw, 0.25, bh), center=(x + bw * 0.5, 0.02, sz + bh * 0.5), mat_idx=1 if rng.random() < 0.45 else 2)
            x += bw + 0.012
    obj = make_obj_from_bm("SM_Room_Bookshelf", bm, [m_oak, m_crimson, m_paper])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Bookshelf.fbx")

    # 13. SM_Room_Wardrobe
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.34, 0.62, 2.18), center=(0, 0, 1.09), mat_idx=0)
    add_box(bm, (1.42, 0.68, 0.09), center=(0, 0, 2.22), mat_idx=1)
    add_box(bm, (0.04, 0.05, 0.18), center=(-0.08, -0.33, 1.05), mat_idx=2)
    add_box(bm, (0.04, 0.05, 0.18), center=(0.08, -0.33, 1.05), mat_idx=2)
    obj = make_obj_from_bm("SM_Room_Wardrobe", bm, [m_oak, m_dark_stone, m_brass])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_Wardrobe.fbx")

    # 14. SM_Wall_Sconce
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.14, 0.04, 0.38), center=(0, 0.02, 0.19), mat_idx=0)
    add_box(bm, (0.05, 0.24, 0.05), center=(0, -0.10, 0.16), mat_idx=0)
    add_cylinder(bm, 0.07, 0.09, 0.18, segments=10, center=(0, -0.21, 0.26), mat_idx=1)
    obj = make_obj_from_bm("SM_Wall_Sconce", bm, [m_brass, m_cyan])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Wall_Sconce.fbx")

    # 15. SM_Door_Frame
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.18, 0.34, 2.6), center=(-0.79, 0, 1.3), mat_idx=0)
    add_box(bm, (0.18, 0.34, 2.6), center=(0.79, 0, 1.3), mat_idx=0)
    add_box(bm, (1.76, 0.38, 0.22), center=(0, 0, 2.61), mat_idx=1)
    obj = make_obj_from_bm("SM_Door_Frame", bm, [m_stone, m_dark_stone])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Door_Frame.fbx")

    # 16. SM_Door_Leaf_Oak (hinge-pivoted at X=0, Y=0, Z=0)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.38, 0.08, 2.48), center=(0.69, 0, 1.24), mat_idx=0)
    add_box(bm, (1.38, 0.10, 0.08), center=(0.69, 0, 0.45), mat_idx=1)
    add_box(bm, (1.38, 0.10, 0.08), center=(0.69, 0, 2.05), mat_idx=1)
    add_box(bm, (0.08, 0.14, 0.18), center=(1.24, 0, 1.15), mat_idx=1)
    obj = make_obj_from_bm("SM_Door_Leaf_Oak", bm, [m_oak, m_brass])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Door_Leaf_Oak.fbx", ground_z=True, pivot_xy=(0.0, 0.0))

    # 17. SM_Academy_Banner
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.03, 0.03, 1.12, segments=10, center=(0, 0, 2.38), rot_deg=(0, 90, 0), mat_idx=1)
    add_box(bm, (0.86, 0.03, 2.25), center=(0, 0, 1.22), mat_idx=0)
    add_box(bm, (0.28, 0.04, 0.42), center=(0, 0, 1.45), rot_deg=(0, 45, 0), mat_idx=1)
    obj = make_obj_from_bm("SM_Academy_Banner", bm, [m_crimson, m_gold])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Academy_Banner.fbx")

    # 18. SM_Room_CeilingBeam (7.8m oak/stone ceiling beam with corbelled ends)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (7.8, 0.32, 0.34), center=(0, 0, 0.25), mat_idx=0)
    add_box(bm, (0.55, 0.38, 0.42), center=(-3.65, 0, 0.21), mat_idx=1)
    add_box(bm, (0.55, 0.38, 0.42), center=(3.65, 0, 0.21), mat_idx=1)
    add_box(bm, (7.4, 0.36, 0.06), center=(0, 0, 0.06), mat_idx=2)
    obj = make_obj_from_bm("SM_Room_CeilingBeam", bm, [m_oak, m_stone, m_brass])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Room_CeilingBeam.fbx")

    # 19. SM_Gothic_WindowFrame (carved Gothic recessed window frame + lancet mullion + stained glass accent)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.28, 1.80, 0.18), center=(0, 0, 0.09), mat_idx=1)
    add_box(bm, (0.24, 0.22, 2.20), center=(0, -0.78, 1.18), mat_idx=0)
    add_box(bm, (0.24, 0.22, 2.20), center=(0, 0.78, 1.18), mat_idx=0)
    add_box(bm, (0.24, 1.80, 0.22), center=(0, 0, 2.28), mat_idx=0)
    add_box(bm, (0.14, 0.10, 2.05), center=(0, 0, 1.18), mat_idx=1)
    add_box(bm, (0.06, 1.36, 2.00), center=(0.04, 0, 1.18), mat_idx=2)
    obj = make_obj_from_bm("SM_Gothic_WindowFrame", bm, [m_stone, m_dark_stone, m_stained])
    finalize_and_export([obj], ACADEMY_DIR / "SM_Gothic_WindowFrame.fbx")


# ==============================================================================
# 3. FOREST, BOTANICAL TREES & STACKED-LOG CABIN KIT (21 FBXs)
# ==============================================================================

def build_forest_kit() -> None:
    m_grass = ("M_ForestGround", (0.16, 0.25, 0.12, 1.0))
    m_path = ("M_DirtPath", (0.28, 0.20, 0.14, 1.0))
    m_bark = ("M_ForestBark", (0.20, 0.14, 0.10, 1.0))
    m_birch_bark = ("M_BirchBark", (0.82, 0.80, 0.74, 1.0))
    m_fol_pine = ("M_FoliagePine", (0.09, 0.22, 0.11, 1.0))
    m_fol_crimson = ("M_FoliageCrimson", (0.58, 0.12, 0.09, 1.0))
    m_fol_birch = ("M_FoliageBirch", (0.76, 0.52, 0.14, 1.0))
    m_fol_grass = ("M_FoliageGrass", (0.18, 0.34, 0.12, 1.0))
    m_rock = ("M_MossyRock", (0.24, 0.26, 0.22, 1.0))
    m_timber = ("M_CabinTimber", (0.30, 0.19, 0.11, 1.0))
    m_iron = ("M_WroughtIron", (0.14, 0.14, 0.16, 1.0))
    m_ember = ("M_EmberGlow", (1.0, 0.38, 0.08, 1.0))
    m_cloth = ("M_CabinCloth", (0.48, 0.15, 0.12, 1.0))
    m_stone = ("M_Limestone", (0.62, 0.58, 0.52, 1.0))

    # 1. SM_Forest_Terrain (160x160 grid, 600m x 600m valley)
    reset_scene()
    bm = bmesh.new()
    grid_n = 160
    size = 600.0
    half = size * 0.5
    verts_grid: list[list[bmesh.types.BMVert]] = []
    for iy in range(grid_n + 1):
        row = []
        y = -half + (iy / grid_n) * size
        for ix in range(grid_n + 1):
            x = -half + (ix / grid_n) * size
            r = math.hypot(x, y)
            clearing = max(0.0, min(1.0, (r - 18.0) / 26.0))
            hills = (
                math.sin(x * 0.025) * math.cos(y * 0.022) * 3.8
                + math.sin(x * 0.06 + 1.2) * math.sin(y * 0.055) * 1.4
            ) * clearing
            rim = max(0.0, (r - 165.0) / 135.0) ** 1.7 * 48.0
            stream_x = 28.0 + 14.0 * math.sin(y * 0.02)
            d_stream = abs(x - stream_x)
            stream_carve = -2.2 * math.exp(-(d_stream * d_stream) / 36.0) * max(0.0, min(1.0, (r - 14.0) / 12.0))
            row.append(bm.verts.new((x, y, hills + rim + stream_carve)))
        verts_grid.append(row)

    for iy in range(grid_n):
        for ix in range(grid_n):
            v00, v10, v11, v01 = verts_grid[iy][ix], verts_grid[iy][ix + 1], verts_grid[iy + 1][ix + 1], verts_grid[iy + 1][ix]
            f = bm.faces.new((v00, v10, v11, v01))
            cx = (v00.co.x + v11.co.x) * 0.5
            cy = (v00.co.y + v11.co.y) * 0.5
            stream_x = 28.0 + 14.0 * math.sin(cy * 0.02)
            f.material_index = 1 if (abs(cx - stream_x) < 5.5 or (abs(cx) < 2.2 and 3.0 < cy < 26.0)) else 0
    obj = make_obj_from_bm("SM_Forest_Terrain", bm, [m_grass, m_path])
    finalize_and_export([obj], FOREST_DIR / "SM_Forest_Terrain.fbx", ground_z=False, uv_scale=0.05, smooth=True)

    # 2. SM_Tree_CrimsonOak (gnarled root-flared trunk + 5 primary limbs + 12 secondary branches + 110+ curved leaf-cluster cards)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(202)
    add_tapered_limb(
        bm,
        [Vector((0, 0, 0)), Vector((0.08, -0.05, 1.3)), Vector((-0.06, 0.06, 2.8)), Vector((0, 0, 4.1))],
        [0.72, 0.44, 0.34, 0.24],
        segments=10, mat_idx=0, uv_layer=uv_layer,
    )
    branch_tips: list[Vector] = []
    for p_idx in range(5):
        ang = p_idx * 72.0 + rng.uniform(-12, 12)
        rad = math.radians(ang)
        p0 = Vector((0, 0, 3.7))
        p1 = Vector((math.cos(rad) * 1.6, math.sin(rad) * 1.6, 5.2 + rng.uniform(-0.3, 0.4)))
        p2 = Vector((math.cos(rad) * 2.8, math.sin(rad) * 2.8, 6.2 + rng.uniform(-0.4, 0.6)))
        add_tapered_limb(bm, [p0, p1, p2], [0.22, 0.13, 0.06], segments=7, mat_idx=0, uv_layer=uv_layer)
        branch_tips.append(p2)
        for s_idx in range(2):
            sub_ang = ang + (-32 if s_idx == 0 else 32)
            srad = math.radians(sub_ang)
            sp = p1 + Vector((math.cos(srad) * 1.4, math.sin(srad) * 1.4, rng.uniform(0.7, 1.3)))
            add_tapered_limb(bm, [p1, sp], [0.11, 0.04], segments=5, mat_idx=0, uv_layer=uv_layer)
            branch_tips.append(sp)
    # 115 curved intersecting botanical leaf cards around branch tips & upper crown
    for i in range(115):
        tip = branch_tips[i % len(branch_tips)]
        pos = tip + Vector((rng.uniform(-1.3, 1.3), rng.uniform(-1.3, 1.3), rng.uniform(-0.7, 1.1)))
        add_foliage_card(
            bm, uv_layer, pos,
            (rng.uniform(-45, 45), rng.uniform(-35, 35), rng.uniform(0, 360)),
            rng.uniform(1.15, 1.85), rng.uniform(1.15, 1.85), arch=0.18, mat_idx=1,
        )
    obj = make_obj_from_bm("SM_Tree_CrimsonOak", bm, [m_bark, m_fol_crimson])
    finalize_and_export([obj], FOREST_DIR / "SM_Tree_CrimsonOak.fbx", smooth=True)

    # 3. SM_Tree_Pine (16m tapering bark trunk + 9 whorls of drooping branches + 120 layered botanical pine-bough cards)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(101)
    add_tapered_limb(
        bm,
        [Vector((0, 0, 0)), Vector((0, 0, 2.2)), Vector((0.05, 0, 7.5)), Vector((0, 0, 13.5)), Vector((0, 0, 15.8))],
        [0.52, 0.34, 0.22, 0.10, 0.03],
        segments=10, mat_idx=0, uv_layer=uv_layer,
    )
    for w in range(9):
        t = w / 8.0
        wz = 3.4 + t * 11.4
        b_len = (1.0 - t * 0.72) * 3.1
        n_limbs = 5 if w < 6 else 4
        for k in range(n_limbs):
            ang = k * (360.0 / n_limbs) + w * 28.0
            rad = math.radians(ang)
            p0 = Vector((0, 0, wz))
            p1 = Vector((math.cos(rad) * b_len * 0.6, math.sin(rad) * b_len * 0.6, wz - 0.35))
            p2 = Vector((math.cos(rad) * b_len, math.sin(rad) * b_len, wz - 0.75))
            add_tapered_limb(bm, [p0, p1, p2], [0.09, 0.05, 0.02], segments=5, mat_idx=0, uv_layer=uv_layer)
            for frac in (0.45, 0.75, 1.0):
                cp = p0.lerp(p2, frac)
                add_foliage_card(
                    bm, uv_layer, cp,
                    (rng.uniform(12, 32), rng.uniform(-18, 18), ang + rng.uniform(-25, 25)),
                    rng.uniform(1.1, 1.65) * (1.0 - t * 0.4), rng.uniform(1.2, 1.75) * (1.0 - t * 0.4),
                    arch=0.16, mat_idx=1,
                )
    obj = make_obj_from_bm("SM_Tree_Pine", bm, [m_bark, m_fol_pine])
    finalize_and_export([obj], FOREST_DIR / "SM_Tree_Pine.fbx", smooth=True)

    # 4. SM_Tree_Birch (forked birch trunk + 90 fluttering golden birch leaf cards)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(303)
    add_tapered_limb(bm, [Vector((0, 0, 0)), Vector((0.06, 0, 1.6)), Vector((-0.08, 0.05, 4.2))], [0.28, 0.17, 0.11], segments=9, mat_idx=0, uv_layer=uv_layer)
    forks = []
    for f_idx in range(4):
        ang = f_idx * 90.0 + 20.0
        rad = math.radians(ang)
        p0 = Vector((-0.08, 0.05, 3.8))
        p1 = Vector((math.cos(rad) * 1.1, math.sin(rad) * 1.1, 6.2))
        p2 = Vector((math.cos(rad) * 1.9, math.sin(rad) * 1.9, 8.1))
        add_tapered_limb(bm, [p0, p1, p2], [0.10, 0.06, 0.025], segments=6, mat_idx=0, uv_layer=uv_layer)
        forks.extend([p1, p2])
    for i in range(92):
        tp = forks[i % len(forks)]
        pos = tp + Vector((rng.uniform(-1.1, 1.1), rng.uniform(-1.1, 1.1), rng.uniform(-0.8, 1.0)))
        add_foliage_card(
            bm, uv_layer, pos,
            (rng.uniform(-45, 45), rng.uniform(-35, 35), rng.uniform(0, 360)),
            rng.uniform(0.95, 1.45), rng.uniform(0.95, 1.45), arch=0.16, mat_idx=1,
        )
    obj = make_obj_from_bm("SM_Tree_Birch", bm, [m_birch_bark, m_fol_birch])
    finalize_and_export([obj], FOREST_DIR / "SM_Tree_Birch.fbx", smooth=True)

    # 5. SM_Grass_Tuft (multi-blade arched grass/wildflower tuft, M_FoliageGrass)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    for i in range(6):
        ang = i * 60.0
        add_foliage_card(bm, uv_layer, Vector((0, 0, 0.36)), (82, 0, ang), 0.72, 0.72, arch=0.10, mat_idx=0)
    obj = make_obj_from_bm("SM_Grass_Tuft", bm, [m_fol_grass])
    finalize_and_export([obj], FOREST_DIR / "SM_Grass_Tuft.fbx", smooth=True)

    # 6. SM_Fern_Cluster (ribbed fern cluster, M_FoliagePine)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    for i in range(7):
        ang = i * (360.0 / 7.0)
        rad = math.radians(ang)
        add_foliage_card(bm, uv_layer, Vector((math.cos(rad) * 0.40, math.sin(rad) * 0.40, 0.28)), (28, 0, ang), 0.65, 0.95, arch=0.18, mat_idx=0)
    obj = make_obj_from_bm("SM_Fern_Cluster", bm, [m_fol_pine])
    finalize_and_export([obj], FOREST_DIR / "SM_Fern_Cluster.fbx", smooth=True)

    # 7. SM_Mossy_Boulder (subdivided noise-sculpted craggy boulder)
    reset_scene()
    bm = bmesh.new()
    ret = bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.25)
    rng = random.Random(7)
    for v in ret["verts"]:
        n = math.sin(v.co.x * 2.5) * math.cos(v.co.y * 2.2) * 0.18
        v.co.x *= (1.28 + n) * rng.uniform(0.92, 1.08)
        v.co.y *= (1.06 + n) * rng.uniform(0.92, 1.08)
        v.co.z *= (0.74 + abs(n)) * rng.uniform(0.92, 1.08)
    for f in bm.faces:
        f.material_index = 1 if f.normal.z > 0.45 else 0
    obj = make_obj_from_bm("SM_Mossy_Boulder", bm, [m_rock, m_grass])
    finalize_and_export([obj], FOREST_DIR / "SM_Mossy_Boulder.fbx", smooth=True)

    # 8. SM_Fallen_Log (mossy fallen trunk)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    add_tapered_limb(bm, [Vector((-2.4, 0, 0.34)), Vector((0, 0.08, 0.32)), Vector((2.4, -0.05, 0.28))], [0.38, 0.34, 0.28], segments=12, mat_idx=0, uv_layer=uv_layer)
    obj = make_obj_from_bm("SM_Fallen_Log", bm, [m_bark, m_rock])
    finalize_and_export([obj], FOREST_DIR / "SM_Fallen_Log.fbx", smooth=True)

    # 9. SM_Wood_Bridge (arched timber bridge with side railings, 14m span over stream)
    reset_scene()
    bm = bmesh.new()
    planks = 24
    for i in range(planks):
        t = (i + 0.5) / planks
        x = (t - 0.5) * 14.0
        z = 0.25 + (1.0 - ((t - 0.5) * 2.0) ** 2) * 1.15
        slope = math.degrees(math.atan(-4.6 * (t - 0.5) / 7.0))
        add_box(bm, (0.52, 3.2, 0.14), center=(x, 0, z), rot_deg=(0, -slope, 0), mat_idx=0)
    for px in (-6.6, -3.3, 0.0, 3.3, 6.6):
        pz = 0.25 + (1.0 - (px / 7.0) ** 2) * 1.15
        for py in (-1.52, 1.52):
            add_box(bm, (0.18, 0.18, 1.15), center=(px, py, pz + 0.55), mat_idx=0)
            add_box(bm, (0.22, 0.22, 0.12), center=(px, py, pz + 1.15), mat_idx=1)
    for py in (-1.52, 1.52):
        for s in range(12):
            t = (s + 0.5) / 12.0
            x = (t - 0.5) * 13.6
            z = 1.32 + (1.0 - ((t - 0.5) * 2.0) ** 2) * 1.15
            slope = math.degrees(math.atan(-4.6 * (t - 0.5) / 7.0))
            add_box(bm, (1.18, 0.12, 0.10), center=(x, py, z), rot_deg=(0, -slope, 0), mat_idx=0)
    obj = make_obj_from_bm("SM_Wood_Bridge", bm, [m_timber, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Wood_Bridge.fbx")

    # 10. Stacked-Log Cabin Walls & Chimney (saddle-notched horizontal round logs)
    def build_log_wall(name: str, width: float, height: float, opening: tuple[float, float, float, float] | None = None):
        reset_scene()
        bm = bmesh.new()
        log_d = 0.28
        rows = int(height / log_d)
        for r in range(rows):
            lz = (r + 0.5) * log_d
            if opening is None:
                add_cylinder(bm, 0.15, 0.15, width + 0.45, segments=10, center=(0, 0, lz), rot_deg=(0, 90, 0), mat_idx=0)
            else:
                ox0, ox1, oz0, oz1 = opening
                if lz < oz0 or lz > oz1:
                    add_cylinder(bm, 0.15, 0.15, width + 0.45, segments=10, center=(0, 0, lz), rot_deg=(0, 90, 0), mat_idx=0)
                else:
                    left_w = (ox0 + width * 0.5) + 0.22
                    right_w = (width * 0.5 - ox1) + 0.22
                    if left_w > 0.2:
                        add_cylinder(bm, 0.15, 0.15, left_w, segments=10, center=(-width * 0.5 - 0.22 + left_w * 0.5, 0, lz), rot_deg=(0, 90, 0), mat_idx=0)
                    if right_w > 0.2:
                        add_cylinder(bm, 0.15, 0.15, right_w, segments=10, center=(width * 0.5 + 0.22 - right_w * 0.5, 0, lz), rot_deg=(0, 90, 0), mat_idx=0)
        obj = make_obj_from_bm(name, bm, [m_timber])
        finalize_and_export([obj], FOREST_DIR / f"{name}.fbx", smooth=True)

    build_log_wall("SM_Cabin_LogWall_Full", 7.5, 3.6, None)
    build_log_wall("SM_Cabin_LogWall_Door", 7.5, 3.6, (-0.85, 0.85, 0.0, 2.55))
    build_log_wall("SM_Cabin_LogWall_Window", 6.5, 3.6, (-0.95, 0.95, 1.05, 2.45))

    # 11. SM_Cabin_Chimney (river-stone chimney stack, 5.2m tall)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.45, 1.15, 1.8), center=(0, 0, 0.9), mat_idx=0)
    add_box(bm, (1.10, 0.90, 2.2), center=(0, 0, 2.9), mat_idx=0)
    add_box(bm, (0.88, 0.78, 1.2), center=(0, 0, 4.6), mat_idx=0)
    add_box(bm, (1.02, 0.92, 0.16), center=(0, 0, 5.22), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Chimney", bm, [m_rock, m_stone])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Chimney.fbx")

    # 12. SM_Cabin_Campfire (14 sculpted river stones, split firewood, ember bed, iron tripod & kettle)
    reset_scene()
    bm = bmesh.new()
    for i in range(14):
        ang = math.radians(i * (360.0 / 14.0))
        add_box(bm, (0.26, 0.20, 0.17), center=(math.cos(ang) * 0.68, math.sin(ang) * 0.68, 0.085), rot_deg=(0, 0, i * 25.7), mat_idx=0)
    for i in range(5):
        add_cylinder(bm, 0.065, 0.055, 0.85, segments=8, center=(0, 0, 0.14), rot_deg=(76, 0, i * 36.0), mat_idx=1)
    add_cylinder(bm, 0.38, 0.16, 0.20, segments=10, center=(0, 0, 0.10), mat_idx=2)
    # Iron tripod & hanging kettle
    for i in range(3):
        ang = i * 120.0
        rad = math.radians(ang)
        add_cylinder(bm, 0.025, 0.020, 1.55, segments=8, center=(math.cos(rad) * 0.42, math.sin(rad) * 0.42, 0.72), rot_deg=(24, 0, ang + 90), mat_idx=3)
    add_cylinder(bm, 0.18, 0.14, 0.28, segments=12, center=(0, 0, 0.68), mat_idx=3)
    obj = make_obj_from_bm("SM_Cabin_Campfire", bm, [m_rock, m_timber, m_ember, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Campfire.fbx")

    # 13-19. Cabin Cot, Table, WeaponRack, Door, Crate, Barrel, Ruin Arch
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (2.0, 0.95, 0.18), center=(0, 0, 0.30), mat_idx=0)
    for lx in (-0.90, 0.90):
        for ly in (-0.40, 0.40):
            add_box(bm, (0.07, 0.07, 0.28), center=(lx, ly, 0.14), mat_idx=0)
    add_box(bm, (1.88, 0.86, 0.14), center=(0, 0, 0.44), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Cot", bm, [m_timber, m_cloth])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Cot.fbx")

    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.55, 0.95, 0.07), center=(0, 0, 0.76), mat_idx=0)
    for lx in (-0.66, 0.66):
        for ly in (-0.38, 0.38):
            add_box(bm, (0.09, 0.09, 0.74), center=(lx, ly, 0.37), mat_idx=0)
    add_cylinder(bm, 0.10, 0.10, 0.04, segments=10, center=(0.45, -0.22, 0.81), mat_idx=1)
    add_cylinder(bm, 0.08, 0.08, 0.18, segments=10, center=(0.45, -0.22, 0.92), mat_idx=2)
    add_cylinder(bm, 0.11, 0.03, 0.09, segments=10, center=(0.45, -0.22, 1.05), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Table", bm, [m_timber, m_iron, m_ember])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Table.fbx")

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

    reset_scene()
    bm = bmesh.new()
    add_box(bm, (1.30, 0.08, 2.38), center=(0.65, 0, 1.19), mat_idx=0)
    add_box(bm, (1.30, 0.11, 0.09), center=(0.65, 0, 0.45), mat_idx=1)
    add_box(bm, (1.30, 0.11, 0.09), center=(0.65, 0, 1.92), mat_idx=1)
    add_box(bm, (0.08, 0.14, 0.16), center=(1.16, 0, 1.12), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Door_Timber", bm, [m_timber, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Door_Timber.fbx", ground_z=True, pivot_xy=(0.0, 0.0))

    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.85, 0.85, 0.85), center=(0, 0, 0.425), mat_idx=0)
    add_box(bm, (0.89, 0.89, 0.08), center=(0, 0, 0.08), mat_idx=1)
    add_box(bm, (0.89, 0.89, 0.08), center=(0, 0, 0.77), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Crate", bm, [m_timber, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Crate.fbx")

    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.32, 0.38, 0.48, segments=14, center=(0, 0, 0.24), mat_idx=0)
    add_cylinder(bm, 0.38, 0.32, 0.48, segments=14, center=(0, 0, 0.72), mat_idx=0)
    add_cylinder(bm, 0.39, 0.39, 0.06, segments=14, center=(0, 0, 0.48), mat_idx=1)
    add_cylinder(bm, 0.34, 0.34, 0.06, segments=14, center=(0, 0, 0.88), mat_idx=1)
    obj = make_obj_from_bm("SM_Cabin_Barrel", bm, [m_timber, m_iron])
    finalize_and_export([obj], FOREST_DIR / "SM_Cabin_Barrel.fbx", smooth=True)

    reset_scene()
    bm = bmesh.new()
    add_box(bm, (0.95, 0.95, 3.8), center=(-2.1, 0, 1.9), mat_idx=0)
    add_box(bm, (0.95, 0.95, 3.3), center=(2.1, 0, 1.65), mat_idx=0)
    add_box(bm, (5.4, 1.05, 0.78), center=(0, 0, 4.15), rot_deg=(0, 2.5, 0), mat_idx=0)
    add_box(bm, (1.15, 1.15, 0.42), center=(-2.1, 0, 0.21), mat_idx=1)
    add_box(bm, (1.15, 1.15, 0.42), center=(2.1, 0, 0.21), mat_idx=1)
    # Fallen column drum
    add_cylinder(bm, 0.42, 0.42, 1.8, segments=12, center=(2.8, 1.1, 0.42), rot_deg=(90, 0, 28), mat_idx=0)
    obj = make_obj_from_bm("SM_Ancient_Ruin_Arch", bm, [m_rock, m_fol_pine])
    finalize_and_export([obj], FOREST_DIR / "SM_Ancient_Ruin_Arch.fbx")


# ==============================================================================
# 4. SHARED COMBAT & COLLECTIBLE KIT (4 FBXs)
# ==============================================================================

def build_shared_kit() -> None:
    m_slate = ("M_DarkSlate", (0.16, 0.18, 0.24, 1.0))
    m_gold = ("M_GoldTrim", (0.92, 0.74, 0.26, 1.0))
    m_cyan = ("M_ManaCyan", (0.15, 0.85, 1.0, 1.0))
    m_crimson = ("M_CrimsonGlow", (0.95, 0.18, 0.12, 1.0))
    m_bark = ("M_ForestBark", (0.20, 0.14, 0.10, 1.0))
    m_moss = ("M_MossyRock", (0.20, 0.28, 0.18, 1.0))
    m_ember = ("M_EmberGlow", (1.0, 0.38, 0.08, 1.0))

    # 1. SM_Rift_Sentinel (sleek tapered Gothic armor, curved pauldrons, smooth crested helm, crystal heart, slender runic blades <= 125cm)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    # Lower floating crystal spire
    add_cylinder(bm, 0.03, 0.34, 0.90, segments=8, center=(0, 0, 0.65), mat_idx=2)
    # Tapered Gothic chestplate & waist
    add_cylinder(bm, 0.22, 0.36, 0.78, segments=8, center=(0, 0, 1.48), mat_idx=0)
    add_cylinder(bm, 0.24, 0.22, 0.16, segments=8, center=(0, 0, 1.08), mat_idx=1)
    # Sculpted curved pauldrons
    for sx in (-0.42, 0.42):
        s = 1 if sx > 0 else -1
        add_tapered_limb(
            bm,
            [Vector((sx * 0.65, 0, 1.82)), Vector((sx, 0, 1.76)), Vector((sx * 1.18, 0.04, 1.56))],
            [0.14, 0.16, 0.07],
            segments=8, mat_idx=1, uv_layer=uv_layer,
        )
    # Smooth crested helm
    add_cylinder(bm, 0.20, 0.04, 0.52, segments=10, center=(0, 0, 2.16), mat_idx=0)
    add_box(bm, (0.04, 0.26, 0.32), center=(0, 0.02, 2.34), rot_deg=(-12, 0, 0), mat_idx=1)
    # Faceted crystal heart
    add_cylinder(bm, 0.14, 0.14, 0.20, segments=8, center=(0, -0.22, 1.52), rot_deg=(90, 0, 0), mat_idx=2)
    # Compact gold astrolabe halo (radius 0.48m)
    for i in range(16):
        a0 = (i / 16) * math.tau
        add_box(bm, (0.14, 0.04, 0.04), center=(math.cos(a0) * 0.48, 0.24, 2.02 + math.sin(a0) * 0.48), rot_deg=(0, math.degrees(a0), 0), mat_idx=1)
    # Slender floating runic sword-blades kept <= 1.05m radius
    for sx, sz, ang in ((-0.78, 1.58, -14), (0.78, 1.58, 14), (-0.98, 1.38, -24), (0.98, 1.38, 24)):
        add_cylinder(bm, 0.015, 0.065, 0.85, segments=6, center=(sx, 0.12, sz), rot_deg=(0, ang, 0), mat_idx=2)
        add_box(bm, (0.16, 0.04, 0.03), center=(sx, 0.12, sz + 0.38), rot_deg=(0, ang, 0), mat_idx=1)
    obj = make_obj_from_bm("SM_Rift_Sentinel", bm, [m_slate, m_gold, m_cyan])
    finalize_and_export([obj], SHARED_DIR / "SM_Rift_Sentinel.fbx", smooth=True)

    # 2. SM_Forest_Stalker (subdivided organic gnarled-root limbs, hunched mossy-bark torso, curved stag antlers, ember eyes/core)
    reset_scene()
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(77)
    # Gnarled root legs
    for sx in (-0.28, 0.28):
        s = 1 if sx > 0 else -1
        add_tapered_limb(
            bm,
            [Vector((sx * 1.15, -0.05, 0.0)), Vector((sx, 0.04, 0.45)), Vector((sx * 0.9, -0.02, 0.95))],
            [0.24, 0.17, 0.19],
            segments=10, mat_idx=0, uv_layer=uv_layer,
        )
    # Subdivided organic hunched mossy-bark torso
    ret = bmesh.ops.create_icosphere(bm, subdivisions=3, radius=0.52)
    torso_verts = set(ret["verts"])
    for v in torso_verts:
        wob = math.sin(v.co.x * 6.0) * math.cos(v.co.z * 5.0) * 0.08
        v.co.x *= 1.15 + wob
        v.co.y = v.co.y * 0.85 - (0.08 if v.co.z > 0.1 else 0.0)
        v.co.z = v.co.z * 1.25 + 1.38
    for f in bm.faces:
        if all(v in torso_verts for v in f.verts):
            f.material_index = 1 if f.normal.z > 0.32 else 0
    # Gnarled root arms
    for sx in (-0.58, 0.58):
        s = 1 if sx > 0 else -1
        add_tapered_limb(
            bm,
            [Vector((sx * 0.8, 0.0, 1.62)), Vector((sx * 1.25, -0.08, 1.25)), Vector((sx * 1.15, -0.18, 0.72))],
            [0.18, 0.13, 0.07],
            segments=9, mat_idx=0, uv_layer=uv_layer,
        )
    # Organic head + curved stag antlers + ember core & eyes
    ret_h = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.25)
    h_verts = set(ret_h["verts"])
    for v in h_verts:
        v.co.x *= 0.95
        v.co.y = v.co.y * 1.05 - 0.16
        v.co.z = v.co.z * 1.05 + 1.98
    for f in bm.faces:
        if all(v in h_verts for v in f.verts):
            f.material_index = 1
    for hx in (-0.18, 0.18):
        s = 1 if hx > 0 else -1
        add_tapered_limb(
            bm,
            [Vector((hx, -0.12, 2.16)), Vector((hx + s * 0.25, -0.08, 2.52)), Vector((hx + s * 0.42, 0.08, 2.88))],
            [0.065, 0.04, 0.014],
            segments=7, mat_idx=0, uv_layer=uv_layer,
        )
        add_tapered_limb(
            bm,
            [Vector((hx + s * 0.25, -0.08, 2.52)), Vector((hx + s * 0.12, -0.24, 2.75))],
            [0.035, 0.012],
            segments=6, mat_idx=0, uv_layer=uv_layer,
        )
    add_cylinder(bm, 0.14, 0.14, 0.18, segments=8, center=(0, -0.36, 1.42), rot_deg=(90, 0, 0), mat_idx=2)
    for ex in (-0.09, 0.09):
        add_box(bm, (0.07, 0.05, 0.05), center=(ex, -0.41, 2.00), mat_idx=2)
    obj = make_obj_from_bm("SM_Forest_Stalker", bm, [m_bark, m_moss, m_ember])
    finalize_and_export([obj], SHARED_DIR / "SM_Forest_Stalker.fbx", smooth=True)

    # 3. SM_Resonance_Shard (multi-crystal cluster inside twin gold rings)
    reset_scene()
    bm = bmesh.new()
    add_cylinder(bm, 0.01, 0.26, 0.44, segments=6, center=(0, 0, 0.35), mat_idx=0)
    add_cylinder(bm, 0.26, 0.01, 0.48, segments=6, center=(0, 0, 0.81), mat_idx=0)
    add_cylinder(bm, 0.01, 0.12, 0.30, segments=6, center=(-0.18, 0.06, 0.48), rot_deg=(0, -18, 0), mat_idx=0)
    add_cylinder(bm, 0.01, 0.12, 0.30, segments=6, center=(0.18, -0.06, 0.52), rot_deg=(0, 18, 0), mat_idx=0)
    for tilt_deg, rad in (((28, 18, 0), 0.46), ((-32, -20, 45), 0.38)):
        tilt = Euler([math.radians(a) for a in tilt_deg]).to_matrix().to_4x4()
        for i in range(16):
            a0 = (i / 16) * math.tau
            p = Matrix.Translation((0, 0, 0.58)) @ tilt @ Vector((math.cos(a0) * rad, math.sin(a0) * rad, 0))
            add_box(bm, (0.045, 0.18, 0.045), center=(p.x, p.y, p.z), rot_deg=(tilt_deg[0], tilt_deg[1], math.degrees(a0)), mat_idx=1)
    obj = make_obj_from_bm("SM_Resonance_Shard", bm, [m_cyan, m_gold])
    finalize_and_export([obj], SHARED_DIR / "SM_Resonance_Shard.fbx", smooth=True)

    # 4. SM_Telegraph_Ring (segmented arcane rune ring, 140 cm radius)
    reset_scene()
    bm = bmesh.new()
    segs = 32
    r_out, r_in = 1.40, 1.18
    for i in range(segs):
        a0, a1 = (i / segs) * math.tau, ((i + 1) / segs) * math.tau
        v0 = bm.verts.new((math.cos(a0) * r_in, math.sin(a0) * r_in, 0.02))
        v1 = bm.verts.new((math.cos(a0) * r_out, math.sin(a0) * r_out, 0.02))
        v2 = bm.verts.new((math.cos(a1) * r_out, math.sin(a1) * r_out, 0.02))
        v3 = bm.verts.new((math.cos(a1) * r_in, math.sin(a1) * r_in, 0.02))
        bm.faces.new((v0, v1, v2, v3)).material_index = 0
    obj = make_obj_from_bm("SM_Telegraph_Ring", bm, [m_crimson])
    finalize_and_export([obj], SHARED_DIR / "SM_Telegraph_Ring.fbx", ground_z=False)

    # 5. SM_Distant_MountainRing (360-deg layered jagged mountain silhouette ring R=240m..340m, peaks 45m..95m)
    reset_scene()
    bm = bmesh.new()
    segs = 96
    r_inner = 240.0
    r_peak = 290.0
    r_outer = 345.0
    rng = random.Random(909)
    ring_in, ring_pk, ring_out = [], [], []
    for i in range(segs):
        ang = (i / segs) * math.tau
        ca, sa = math.cos(ang), math.sin(ang)
        peak_h = 52.0 + 24.0 * abs(math.sin(ang * 5.0 + 0.7)) + 18.0 * abs(math.cos(ang * 11.0)) + rng.uniform(-5.0, 8.0)
        ring_in.append(bm.verts.new((ca * r_inner, sa * r_inner, -6.0)))
        ring_pk.append(bm.verts.new((ca * (r_peak + rng.uniform(-12.0, 12.0)), sa * (r_peak + rng.uniform(-12.0, 12.0)), peak_h)))
        ring_out.append(bm.verts.new((ca * r_outer, sa * r_outer, -10.0)))
    for i in range(segs):
        inext = (i + 1) % segs
        f1 = bm.faces.new((ring_in[i], ring_in[inext], ring_pk[inext], ring_pk[i]))
        f1.material_index = 0
        f2 = bm.faces.new((ring_pk[i], ring_pk[inext], ring_out[inext], ring_out[i]))
        f2.material_index = 1
    obj = make_obj_from_bm("SM_Distant_MountainRing", bm, [m_moss, ("M_ForestGround", (0.16, 0.25, 0.12, 1.0))])
    finalize_and_export([obj], SHARED_DIR / "SM_Distant_MountainRing.fbx", ground_z=False, uv_scale=0.02, smooth=True)

    # 6. SM_Lore_Pedestal (carved stone/wood lectern with open glowing grimoire/journal)
    reset_scene()
    bm = bmesh.new()
    m_stone = ("M_Limestone", (0.72, 0.68, 0.60, 1.0))
    m_oak = ("M_OakWood", (0.28, 0.16, 0.09, 1.0))
    m_paper = ("M_Parchment", (0.85, 0.80, 0.68, 1.0))
    m_crimson = ("M_CrimsonFabric", (0.55, 0.06, 0.09, 1.0))
    add_cylinder(bm, 0.44, 0.38, 0.16, segments=8, center=(0, 0, 0.08), mat_idx=0)
    add_cylinder(bm, 0.32, 0.26, 0.14, segments=8, center=(0, 0, 0.23), mat_idx=1)
    add_cylinder(bm, 0.14, 0.12, 0.82, segments=8, center=(0, 0, 0.71), mat_idx=2)
    add_cylinder(bm, 0.18, 0.18, 0.08, segments=8, center=(0, 0, 1.08), mat_idx=3)
    # Slanted lectern desk (-22 deg pitch around X)
    add_box(bm, (0.72, 0.50, 0.06), center=(0, 0, 1.16), rot_deg=(-22, 0, 0), mat_idx=2)
    add_box(bm, (0.74, 0.04, 0.09), center=(0, -0.23, 1.08), rot_deg=(-22, 0, 0), mat_idx=3)
    # Open glowing grimoire on lectern
    add_box(bm, (0.54, 0.36, 0.03), center=(0, 0.01, 1.20), rot_deg=(-22, 0, 0), mat_idx=5)
    add_box(bm, (0.23, 0.32, 0.035), center=(-0.12, 0.01, 1.23), rot_deg=(-22, -10, 0), mat_idx=4)
    add_box(bm, (0.23, 0.32, 0.035), center=(0.12, 0.01, 1.23), rot_deg=(-22, 10, 0), mat_idx=4)
    add_box(bm, (0.36, 0.22, 0.015), center=(0, 0.01, 1.25), rot_deg=(-22, 0, 0), mat_idx=6)
    obj = make_obj_from_bm("SM_Lore_Pedestal", bm, [m_slate, m_stone, m_oak, m_gold, m_paper, m_crimson, m_cyan])
    finalize_and_export([obj], SHARED_DIR / "SM_Lore_Pedestal.fbx")

    # 7. SM_Waystone_Portal (carved stone archway rune portal with glowing crystal core)
    reset_scene()
    bm = bmesh.new()
    add_box(bm, (3.1, 1.2, 0.26), center=(0, 0, 0.13), mat_idx=0)
    add_box(bm, (2.7, 0.96, 0.20), center=(0, 0, 0.36), mat_idx=1)
    for sx in (-1.05, 1.05):
        add_box(bm, (0.48, 0.56, 2.35), center=(sx, 0, 1.62), mat_idx=1)
        add_box(bm, (0.54, 0.62, 0.14), center=(sx, 0, 1.15), mat_idx=2)
        add_box(bm, (0.54, 0.62, 0.14), center=(sx, 0, 2.75), mat_idx=2)
    # Pointed arch voussoirs & keystone
    for i in range(6):
        t = i / 5.0
        ang = math.radians(15 + t * 60)
        x = -1.05 + math.cos(ang) * 1.05
        z = 2.80 + math.sin(ang) * 0.98
        add_box(bm, (0.42, 0.54, 0.44), center=(x, 0, z), rot_deg=(0, -math.degrees(ang), 0), mat_idx=1)
        add_box(bm, (0.42, 0.54, 0.44), center=(-x, 0, z), rot_deg=(0, math.degrees(ang), 0), mat_idx=1)
    add_box(bm, (0.40, 0.64, 0.52), center=(0, 0, 3.82), mat_idx=0)
    # Glowing crystal core & portal energy ring
    add_cylinder(bm, 0.02, 0.32, 0.72, segments=6, center=(0, 0, 1.62), mat_idx=3)
    add_cylinder(bm, 0.32, 0.02, 0.76, segments=6, center=(0, 0, 2.36), mat_idx=3)
    for i in range(20):
        a0 = (i / 20) * math.tau
        add_box(bm, (0.24, 0.06, 0.06), center=(math.cos(a0) * 0.74, 0, 1.98 + math.sin(a0) * 0.74), rot_deg=(0, math.degrees(a0), 0), mat_idx=2)
    obj = make_obj_from_bm("SM_Waystone_Portal", bm, [m_slate, m_stone, m_gold, m_cyan])
    finalize_and_export([obj], SHARED_DIR / "SM_Waystone_Portal.fbx")


def main() -> None:
    print("[Wave1A] Exporting Hair Static Meshes...")
    export_hair_from_strandfluid(
        ROOT / "Content/Characters/Aria/Meshy_Aria_Rigged/Aria_UE5_StrandFluid.blend",
        "Hair_LongSilk",
        ROOT / "Content/Characters/Aria/SM_Aria_Hair_LongSilk.fbx",
        1400, 10, 0.0085, 0.0018, "M_AriaHair",
    )
    export_hair_from_strandfluid(
        ROOT / "Content/Characters/Zero/Meshy_Zero_Rigged/Zero_UE5_StrandFluid.blend",
        "Hair_ShortFlow",
        ROOT / "Content/Characters/Zero/SM_Zero_Hair_ShortFlow.fbx",
        1100, 8, 0.0075, 0.0016, "M_ZeroHair",
    )

    print("[Wave1A] Building Gothic Lumeris Academy & Room 9 Kit...")
    build_academy_kit()

    print("[Wave1A] Building Forest, Botanical Trees & Stacked-Log Cabin Kit...")
    build_forest_kit()

    print("[Wave1A] Building Shared Combat & Collectible Kit...")
    build_shared_kit()
    print("[Wave1A] High-fidelity Blender overhaul complete!")


if __name__ == "__main__":
    main()
