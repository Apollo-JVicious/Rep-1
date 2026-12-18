#!/usr/bin/env python3
"""
Procedural 1024x1024 Seamless PBR & Botanical Foliage Texture Generator
for Crimson Zero (UE5.8).

Generates 18 texture sets under Content/Textures/World/:
- 14 Architectural & World PBR sets (*_D.png, *_N.png, *_ORM.png; plus _E for Stained Glass, _N only for Water)
- 4 Botanical Foliage Card sets (*_D.png, *_N.png, *_A.png sharp 8-bit grayscale alpha cutout)
- Content/Textures/World/texture_manifest.json

Conventions:
- Normal maps: UE5 DirectX tangent space (-Y green channel), mean(B) > 180
- ORM packed maps: R = Ambient Occlusion, G = Roughness, B = Metallic
"""

import json
import math
import os
import time
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SIZE = 1024
OUT_DIR = Path(__file__).resolve().parent.parent / "Content" / "Textures" / "World"


# ---------------------------------------------------------------------------
# Core Vectorized Periodic Noise & Normal Utilities
# ---------------------------------------------------------------------------

def smoothstep_quintic(t: np.ndarray) -> np.ndarray:
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def periodic_value_noise(
    rng: np.random.Generator,
    freq_x: int,
    freq_y: int | None = None,
    size: int = SIZE,
) -> np.ndarray:
    """100% seamlessly tileable 2D value noise in [0, 1]."""
    if freq_y is None:
        freq_y = freq_x
    grid = rng.random((freq_y, freq_x), dtype=np.float32)

    xs = np.arange(size, dtype=np.float32) * (freq_x / float(size))
    ys = np.arange(size, dtype=np.float32) * (freq_y / float(size))

    x0 = np.floor(xs).astype(np.int32) % freq_x
    y0 = np.floor(ys).astype(np.int32) % freq_y
    x1 = (x0 + 1) % freq_x
    y1 = (y0 + 1) % freq_y

    tx = smoothstep_quintic(xs - np.floor(xs))[None, :]
    ty = smoothstep_quintic(ys - np.floor(ys))[:, None]

    c00 = grid[y0[:, None], x0[None, :]]
    c10 = grid[y0[:, None], x1[None, :]]
    c01 = grid[y1[:, None], x0[None, :]]
    c11 = grid[y1[:, None], x1[None, :]]

    nx0 = c00 * (1.0 - tx) + c10 * tx
    nx1 = c01 * (1.0 - tx) + c11 * tx
    return nx0 * (1.0 - ty) + nx1 * ty


def periodic_fbm(
    rng: np.random.Generator,
    base_freq_x: int,
    base_freq_y: int | None = None,
    octaves: int = 5,
    lacunarity: int = 2,
    gain: float = 0.5,
    size: int = SIZE,
) -> np.ndarray:
    """Multi-octave periodic fBm normalized to [0, 1]."""
    if base_freq_y is None:
        base_freq_y = base_freq_x
    acc = np.zeros((size, size), dtype=np.float32)
    amp = 1.0
    amp_sum = 0.0
    fx, fy = base_freq_x, base_freq_y
    for _ in range(octaves):
        if fx <= size and fy <= size:
            acc += amp * periodic_value_noise(rng, fx, fy, size)
            amp_sum += amp
        fx *= lacunarity
        fy *= lacunarity
        amp *= gain
    return acc / max(amp_sum, 1e-6)


def periodic_worley(
    rng: np.random.Generator,
    cells_x: int,
    cells_y: int | None = None,
    jitter: float = 0.85,
    size: int = SIZE,
):
    """
    Fast vectorized periodic Worley (cellular) noise.
    Returns (f1, f2, edge_dist, cell_id) where:
      f1, f2 are normalized distances,
      edge_dist = f2 - f1 (0 at cell borders),
      cell_id is integer hash in [0, cells_x * cells_y).
    """
    if cells_y is None:
        cells_y = cells_x

    # Feature points in [0, 1) within each cell
    px = 0.5 + (rng.random((cells_y, cells_x), dtype=np.float32) - 0.5) * jitter
    py = 0.5 + (rng.random((cells_y, cells_x), dtype=np.float32) - 0.5) * jitter

    gx = np.arange(size, dtype=np.float32) * (cells_x / float(size))
    gy = np.arange(size, dtype=np.float32) * (cells_y / float(size))

    ix = np.floor(gx).astype(np.int32)
    iy = np.floor(gy).astype(np.int32)

    fx = gx - ix
    fy = gy - iy

    f1 = np.full((size, size), 1e9, dtype=np.float32)
    f2 = np.full((size, size), 1e9, dtype=np.float32)
    best_id = np.zeros((size, size), dtype=np.int32)

    for dy in (-1, 0, 1):
        cy = (iy + dy) % cells_y
        for dx in (-1, 0, 1):
            cx = (ix + dx) % cells_x
            ptx = px[cy[:, None], cx[None, :]] + dx
            pty = py[cy[:, None], cx[None, :]] + dy
            dist = np.sqrt((ptx - fx[None, :]) ** 2 + (pty - fy[:, None]) ** 2)

            cid = cy[:, None] * cells_x + cx[None, :]
            mask1 = dist < f1
            f2 = np.where(mask1, f1, np.minimum(f2, dist))
            f1 = np.where(mask1, dist, f1)
            best_id = np.where(mask1, cid, best_id)

    edge = np.clip(f2 - f1, 0.0, 1.5)
    return f1, f2, edge, best_id


def height_to_normal(h: np.ndarray, strength: float = 2.5) -> np.ndarray:
    """
    Convert heightmap [0, 1] to UE5 DirectX tangent-space Normal Map (-Y green).
    Uses periodic 3x3 Sobel filter.
    """
    tl = np.roll(np.roll(h, 1, axis=0), 1, axis=1)
    tc = np.roll(h, 1, axis=0)
    tr = np.roll(np.roll(h, 1, axis=0), -1, axis=1)
    ml = np.roll(h, 1, axis=1)
    mr = np.roll(h, -1, axis=1)
    bl = np.roll(np.roll(h, -1, axis=0), 1, axis=1)
    bc = np.roll(h, -1, axis=0)
    br = np.roll(np.roll(h, -1, axis=0), -1, axis=1)

    dx = (tr + 2.0 * mr + br) - (tl + 2.0 * ml + bl)
    dy = (bl + 2.0 * bc + br) - (tl + 2.0 * tc + tr)

    nx = -dx * strength
    ny = -dy * strength  # UE5 DirectX -Y convention
    nz = np.ones_like(h, dtype=np.float32)

    inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    nx *= inv_len
    ny *= inv_len
    nz *= inv_len

    rgb = np.stack(
        [
            np.clip((nx * 0.5 + 0.5) * 255.0, 0, 255),
            np.clip((ny * 0.5 + 0.5) * 255.0, 0, 255),
            np.clip((nz * 0.5 + 0.5) * 255.0, 0, 255),
        ],
        axis=-1,
    ).astype(np.uint8)
    return rgb


def height_to_normal_non_periodic(h: np.ndarray, strength: float = 2.5) -> np.ndarray:
    """Clamped Sobel normal map for non-tiling foliage cards."""
    hp = np.pad(h, 1, mode="edge")
    dx = (
        (hp[:-2, 2:] + 2.0 * hp[1:-1, 2:] + hp[2:, 2:])
        - (hp[:-2, :-2] + 2.0 * hp[1:-1, :-2] + hp[2:, :-2])
    )
    dy = (
        (hp[2:, :-2] + 2.0 * hp[2:, 1:-1] + hp[2:, 2:])
        - (hp[:-2, :-2] + 2.0 * hp[:-2, 1:-1] + hp[:-2, 2:])
    )
    nx = -dx * strength
    ny = -dy * strength
    nz = np.ones_like(h, dtype=np.float32)
    inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    nx *= inv_len
    ny *= inv_len
    nz *= inv_len
    return np.stack(
        [
            np.clip((nx * 0.5 + 0.5) * 255.0, 0, 255),
            np.clip((ny * 0.5 + 0.5) * 255.0, 0, 255),
            np.clip((nz * 0.5 + 0.5) * 255.0, 0, 255),
        ],
        axis=-1,
    ).astype(np.uint8)


def pack_orm(ao: np.ndarray, rough: np.ndarray, metal: np.ndarray | float) -> np.ndarray:
    if isinstance(metal, (int, float)):
        metal_arr = np.full_like(ao, float(metal), dtype=np.float32)
    else:
        metal_arr = metal
    return np.stack(
        [
            np.clip(ao * 255.0, 0, 255),
            np.clip(rough * 255.0, 0, 255),
            np.clip(metal_arr * 255.0, 0, 255),
        ],
        axis=-1,
    ).astype(np.uint8)


def lerp_rgb(c0: tuple[float, float, float], c1: tuple[float, float, float], t: np.ndarray) -> np.ndarray:
    t3 = np.clip(t, 0.0, 1.0)[..., None]
    a = np.array(c0, dtype=np.float32)[None, None, :]
    b = np.array(c1, dtype=np.float32)[None, None, :]
    return a * (1.0 - t3) + b * t3


def to_u8_rgb(arr: np.ndarray) -> np.ndarray:
    return np.clip(arr * 255.0, 0, 255).astype(np.uint8)


def save_png(arr: np.ndarray, path: Path, mode: str = "RGB") -> None:
    Image.fromarray(arr, mode=mode).save(path, format="PNG", optimize=True)


def uv_grids(size: int = SIZE):
    u = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[None, :]
    v = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[:, None]
    return np.broadcast_to(u, (size, size)), np.broadcast_to(v, (size, size))


def dilate_rgb_by_alpha(rgb: np.ndarray, alpha: np.ndarray, iters: int = 8) -> np.ndarray:
    """Bleed foliage RGB outward into transparent regions to prevent dark mip halos."""
    out = rgb.copy()
    mask = alpha > 0.1
    for _ in range(iters):
        empty = ~mask
        if not np.any(empty):
            break
        acc = np.zeros_like(out)
        cnt = np.zeros(alpha.shape, dtype=np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            sm = np.roll(np.roll(mask, dy, axis=0), dx, axis=1)
            sc = np.roll(np.roll(out, dy, axis=0), dx, axis=1)
            acc += sc * sm[..., None]
            cnt += sm.astype(np.float32)
        fill = empty & (cnt > 0)
        out[fill] = acc[fill] / cnt[fill, None]
        mask = mask | fill
    return out


# ---------------------------------------------------------------------------
# 1. Architectural & World PBR Generators
# ---------------------------------------------------------------------------

def gen_limestone_ashlar(rng: np.random.Generator):
    u, v = uv_grids()
    rows = 8
    cols = 4
    # Warp slightly for hand-dressed stone feel
    warp = (periodic_fbm(rng, 16, 16, 3) - 0.5) * 0.008
    vr = (v + warp) * rows
    row_idx = np.floor(vr).astype(np.int32) % rows
    vy = vr - np.floor(vr)

    offset = (row_idx % 2) * 0.5
    uc = (u + warp) * cols + offset
    col_idx = np.floor(uc).astype(np.int32) % cols
    vx = uc - np.floor(uc)

    # Mortar joint mask
    joint_x = np.minimum(vx, 1.0 - vx) * (rows / cols)
    joint_y = np.minimum(vy, 1.0 - vy)
    joint = np.minimum(joint_x, joint_y)
    mortar = np.clip((0.045 - joint) / 0.025, 0.0, 1.0)

    # Per-block variation & fine mineral grain / delicate veining (zero circular pits)
    block_hash = ((row_idx * 37 + col_idx * 17) % 23) / 22.0
    stone_fbm = periodic_fbm(rng, 8, 8, 6)
    mineral_grain = periodic_fbm(rng, 32, 32, 4)
    vein_wave = np.sin((u * 6.0 + v * 4.0 + stone_fbm * 3.5) * math.pi)
    veins = np.clip((0.12 - np.abs(vein_wave)) / 0.12, 0.0, 1.0) * 0.35

    height = (1.0 - mortar) * (0.76 + 0.12 * stone_fbm + 0.06 * mineral_grain + 0.06 * block_hash - 0.04 * veins) + mortar * 0.16

    # Warm-ivory dressed limestone centered around #DDD4C5 (0.867, 0.831, 0.773)
    base_col = lerp_rgb((0.79, 0.75, 0.68), (0.91, 0.87, 0.81), 0.55 * stone_fbm + 0.25 * mineral_grain + 0.20 * block_hash)
    # Subtle warm mineral veining & gentle weathering
    weather = periodic_fbm(rng, 4, 4, 4)
    base_col = base_col * (1.0 - 0.08 * weather[..., None]) + np.array([0.66, 0.61, 0.53], dtype=np.float32) * (0.08 * weather[..., None])
    base_col = base_col * (1.0 - 0.18 * veins[..., None]) + np.array([0.70, 0.65, 0.58], dtype=np.float32) * (0.18 * veins[..., None])

    mortar_col = np.array([0.52, 0.49, 0.44], dtype=np.float32)[None, None, :]
    diffuse = base_col * (1.0 - mortar[..., None]) + mortar_col * mortar[..., None]

    ao = np.clip(1.0 - mortar * 0.55 - 0.08 * veins, 0.30, 1.0)
    rough = np.clip(0.62 + 0.20 * mineral_grain + 0.10 * stone_fbm + 0.14 * mortar, 0.48, 0.95)
    normal = height_to_normal(height, strength=2.8)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_slate_plaza(rng: np.random.Generator):
    f1, f2, edge, cid = periodic_worley(rng, 6, 6, jitter=0.75)
    fine = periodic_fbm(rng, 16, 16, 5)
    fleck = periodic_fbm(rng, 64, 64, 3)

    # Chamfered flagstone joints
    joint = np.clip((0.055 - edge) / 0.03, 0.0, 1.0)
    chamfer = np.clip((edge - 0.04) / 0.06, 0.0, 1.0)

    tile_rand = ((cid * 53 + 11) % 31) / 30.0
    height = (1.0 - joint) * (0.55 + 0.25 * chamfer + 0.12 * fine + 0.08 * tile_rand) + joint * 0.15

    slate_dark = (0.10, 0.11, 0.14)
    slate_mid = (0.20, 0.22, 0.27)
    diffuse = lerp_rgb(slate_dark, slate_mid, 0.55 * fine + 0.45 * tile_rand)
    # Mineral quartz flecks
    spark = np.clip((fleck - 0.72) / 0.2, 0.0, 1.0)
    diffuse = diffuse + np.array([0.18, 0.20, 0.24])[None, None, :] * spark[..., None]
    diffuse = diffuse * (1.0 - 0.6 * joint[..., None]) + np.array([0.05, 0.05, 0.06])[None, None, :] * joint[..., None]

    ao = np.clip(1.0 - 0.65 * joint, 0.2, 1.0)
    # Polished variation across flagstones
    rough = np.clip(0.28 + 0.30 * fine + 0.15 * (1.0 - tile_rand) + 0.45 * joint, 0.18, 0.92)
    normal = height_to_normal(height, strength=3.0)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.04)


def gen_oak_planks(rng: np.random.Generator):
    u, v = uv_grids()
    planks = 6
    vp = v * planks
    p_idx = np.floor(vp).astype(np.int32) % planks
    vy = vp - np.floor(vp)

    # Staggered vertical end seams
    end_u = (u + (p_idx % 2) * 0.5 + (p_idx * 0.19)) % 1.0
    seam_y = np.minimum(vy, 1.0 - vy)
    seam_x = np.minimum(end_u, 1.0 - end_u) * (planks * 0.4)
    seam = np.clip((0.028 - np.minimum(seam_y, seam_x)) / 0.015, 0.0, 1.0)

    # Anisotropic wood grain + knots
    grain_noise = periodic_fbm(rng, 4, 64, 5)
    ring_phase = (v * 38.0 + grain_noise * 9.0 + (p_idx * 1.7)) * math.pi
    rings = 0.5 + 0.5 * np.sin(ring_phase)
    fine_fiber = periodic_fbm(rng, 8, 128, 3)

    plank_var = ((p_idx * 41 + 7) % 19) / 18.0
    wood_t = np.clip(0.55 * rings + 0.25 * fine_fiber + 0.20 * plank_var, 0.0, 1.0)
    diffuse = lerp_rgb((0.30, 0.17, 0.08), (0.58, 0.37, 0.19), wood_t)
    diffuse *= (1.0 - 0.72 * seam[..., None])

    height = (1.0 - seam) * (0.65 + 0.22 * rings + 0.10 * fine_fiber) + seam * 0.12
    ao = np.clip(1.0 - 0.7 * seam - 0.12 * (1.0 - rings), 0.2, 1.0)
    rough = np.clip(0.38 + 0.28 * (1.0 - rings) + 0.15 * fine_fiber + 0.35 * seam, 0.25, 0.92)
    normal = height_to_normal(height, strength=2.6)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_cabin_logs(rng: np.random.Generator):
    u, v = uv_grids()
    logs = 5
    vl = v * logs
    l_idx = np.floor(vl).astype(np.int32) % logs
    vy = vl - np.floor(vl)

    # Cylindrical log profile + chinking gap
    cyl = np.sqrt(np.clip(1.0 - (vy * 2.0 - 1.0) ** 2, 0.0, 1.0))
    gap = np.clip((0.08 - np.minimum(vy, 1.0 - vy)) / 0.05, 0.0, 1.0)

    bark_streak = periodic_fbm(rng, 4, 48, 5)
    hewn = periodic_fbm(rng, 12, 24, 4)
    l_var = ((l_idx * 29 + 3) % 17) / 16.0

    height = (1.0 - gap) * (0.35 + 0.45 * cyl + 0.15 * bark_streak + 0.05 * hewn) + gap * 0.08
    diffuse = lerp_rgb((0.20, 0.13, 0.08), (0.44, 0.30, 0.18), 0.55 * bark_streak + 0.25 * cyl + 0.20 * l_var)
    # Moss/chinking in deep log joints
    chink_col = np.array([0.18, 0.17, 0.14], dtype=np.float32)[None, None, :]
    diffuse = diffuse * (1.0 - gap[..., None]) + chink_col * gap[..., None]

    ao = np.clip(0.35 + 0.65 * cyl - 0.5 * gap, 0.18, 1.0)
    rough = np.clip(0.62 + 0.26 * (1.0 - bark_streak) + 0.2 * gap, 0.45, 0.96)
    normal = height_to_normal(height, strength=3.4)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_crimson_tapestry(rng: np.random.Generator):
    u, v = uv_grids()
    # Woven warp & weft threads
    warp = 0.5 + 0.5 * np.sin(u * 256.0 * math.pi)
    weft = 0.5 + 0.5 * np.sin(v * 256.0 * math.pi)
    weave = 0.5 * warp + 0.5 * weft
    fbm = periodic_fbm(rng, 8, 8, 4)

    # Royal crimson & navy border + gold geometric trim
    border_u = np.minimum(u, 1.0 - u)
    is_navy = (border_u < 0.14).astype(np.float32)
    is_gold_outer = ((border_u >= 0.14) & (border_u < 0.175)).astype(np.float32)
    is_gold_inner = ((border_u >= 0.19) & (border_u < 0.205)).astype(np.float32)
    # Diamond motif down center
    cx = np.abs(u - 0.5)
    cy = np.abs((v * 4.0) % 1.0 - 0.5)
    diamond = ((cx * 2.2 + cy) < 0.22) & ((cx * 2.2 + cy) > 0.17)
    is_gold = np.clip(is_gold_outer + is_gold_inner + diamond.astype(np.float32), 0.0, 1.0)

    crimson = lerp_rgb((0.38, 0.03, 0.05), (0.62, 0.07, 0.09), 0.5 * fbm + 0.5 * weave)
    navy = lerp_rgb((0.05, 0.08, 0.18), (0.10, 0.15, 0.30), 0.5 * fbm + 0.5 * weave)
    gold = lerp_rgb((0.68, 0.52, 0.16), (0.92, 0.76, 0.30), 0.4 * fbm + 0.6 * weave)

    diffuse = crimson * (1.0 - is_navy[..., None]) + navy * is_navy[..., None]
    diffuse = diffuse * (1.0 - is_gold[..., None]) + gold * is_gold[..., None]

    height = 0.5 + 0.30 * weave + 0.15 * is_gold + 0.05 * fbm
    ao = np.clip(0.78 + 0.22 * weave, 0.5, 1.0)
    rough = np.clip(0.78 - 0.42 * is_gold - 0.10 * weave, 0.25, 0.92)
    metal = is_gold * 0.75
    normal = height_to_normal(height, strength=2.2)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, metal)


def gen_forest_grass(rng: np.random.Generator):
    moss = periodic_fbm(rng, 8, 8, 6)
    clover = periodic_fbm(rng, 24, 24, 5)
    blades = periodic_fbm(rng, 48, 48, 4)
    soil = periodic_fbm(rng, 16, 16, 5)
    litter_noise = periodic_fbm(rng, 12, 12, 5)

    # Lush multi-tone woodland emerald/olive moss & clover micro-texture (zero confetti dots)
    emerald = lerp_rgb((0.08, 0.18, 0.06), (0.20, 0.34, 0.10), 0.55 * moss + 0.45 * blades)
    olive = lerp_rgb((0.14, 0.23, 0.07), (0.25, 0.35, 0.12), 0.5 * clover + 0.5 * blades)
    grass_col = emerald * (1.0 - 0.45 * clover[..., None]) + olive * (0.45 * clover[..., None])

    # Fine dark soil patches
    soil_mix = np.clip((0.32 - soil) / 0.14, 0.0, 1.0) * 0.45
    dirt_col = np.array([0.14, 0.10, 0.06], dtype=np.float32)[None, None, :]
    diffuse = grass_col * (1.0 - soil_mix[..., None]) + dirt_col * soil_mix[..., None]

    # Very subtle muted earth-toned organic litter
    litter_mask = np.clip((litter_noise - 0.68) / 0.18, 0.0, 1.0) * 0.28
    litter_col = np.array([0.24, 0.18, 0.10], dtype=np.float32)[None, None, :]
    diffuse = diffuse * (1.0 - litter_mask[..., None]) + litter_col * litter_mask[..., None]

    height = 0.45 * moss + 0.35 * blades + 0.20 * clover - 0.22 * soil_mix
    ao = np.clip(0.55 + 0.45 * blades - 0.25 * soil_mix, 0.30, 1.0)
    rough = np.clip(0.68 + 0.22 * moss + 0.08 * soil_mix, 0.48, 0.96)
    normal = height_to_normal(height, strength=2.6)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_forest_dirtpath(rng: np.random.Generator):
    earth = periodic_fbm(rng, 8, 8, 6)
    grit = periodic_fbm(rng, 32, 32, 4)
    f1, f2, edge, cid = periodic_worley(rng, 16, 16, jitter=0.9)

    pebble = np.clip((0.26 - f1) / 0.06, 0.0, 1.0) * (((cid * 23 + 7) % 7) < 2).astype(np.float32)
    pebble_col = lerp_rgb((0.30, 0.28, 0.25), (0.48, 0.45, 0.40), ((cid * 13) % 9) / 8.0)

    dirt_col = lerp_rgb((0.18, 0.12, 0.07), (0.34, 0.24, 0.15), 0.65 * earth + 0.35 * grit)
    diffuse = dirt_col * (1.0 - pebble[..., None]) + pebble_col * pebble[..., None]

    height = 0.50 * earth + 0.25 * grit + 0.32 * pebble * np.clip(1.0 - f1 * 2.5, 0.0, 1.0)
    ao = np.clip(0.55 + 0.40 * earth - 0.2 * (1.0 - edge) * pebble, 0.3, 1.0)
    rough = np.clip(0.75 + 0.18 * grit - 0.22 * pebble, 0.45, 0.96)
    normal = height_to_normal(height, strength=3.0)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_cliff_rock(rng: np.random.Generator):
    u, v = uv_grids()
    f1, f2, edge, cid = periodic_worley(rng, 6, 6, jitter=0.85)
    strata = 0.5 + 0.5 * np.sin((v * 10.0 + periodic_fbm(rng, 4, 4, 4) * 2.5) * math.pi)
    detail = periodic_fbm(rng, 16, 16, 6)

    fracture = np.clip((0.10 - edge) / 0.08, 0.0, 1.0)
    height = (1.0 - fracture * 0.75) * (0.45 * detail + 0.30 * strata + 0.25 * (1.0 - f1))

    granite = lerp_rgb((0.20, 0.21, 0.23), (0.46, 0.45, 0.43), 0.55 * detail + 0.45 * strata)
    moss_mask = np.clip((detail - 0.62) / 0.18, 0.0, 1.0) * (1.0 - fracture) * 0.65
    moss_col = np.array([0.14, 0.24, 0.09], dtype=np.float32)[None, None, :]
    diffuse = granite * (1.0 - moss_mask[..., None]) + moss_col * moss_mask[..., None]
    diffuse *= (1.0 - 0.65 * fracture[..., None])

    ao = np.clip(1.0 - 0.78 * fracture - 0.15 * (1.0 - detail), 0.15, 1.0)
    rough = np.clip(0.68 + 0.24 * detail + 0.15 * fracture, 0.50, 0.96)
    normal = height_to_normal(height, strength=3.8)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_bark_pine(rng: np.random.Generator):
    fissure = periodic_fbm(rng, 16, 4, 5)
    plate = periodic_worley(rng, 10, 4, jitter=0.75)[2]
    fine = periodic_fbm(rng, 32, 16, 4)

    crack = np.clip((0.16 - plate) / 0.14, 0.0, 1.0)
    height = (1.0 - crack * 0.8) * (0.55 * fissure + 0.30 * fine + 0.15)

    bark_col = lerp_rgb((0.12, 0.08, 0.06), (0.30, 0.20, 0.14), 0.6 * fissure + 0.4 * fine)
    lichen = np.clip((fine - 0.68) / 0.16, 0.0, 1.0) * (1.0 - crack) * 0.45
    lichen_col = np.array([0.22, 0.30, 0.17], dtype=np.float32)[None, None, :]
    diffuse = bark_col * (1.0 - lichen[..., None]) + lichen_col * lichen[..., None]
    diffuse *= (1.0 - 0.65 * crack[..., None])

    ao = np.clip(1.0 - 0.75 * crack, 0.18, 1.0)
    rough = np.clip(0.76 + 0.18 * (1.0 - fine) + 0.12 * crack, 0.58, 0.97)
    normal = height_to_normal(height, strength=3.6)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_bark_birch(rng: np.random.Generator):
    paper = periodic_fbm(rng, 6, 24, 5)
    lenticel = periodic_fbm(rng, 4, 48, 4)
    dark_band = np.clip((lenticel - 0.64) / 0.10, 0.0, 1.0)
    # Dark horizontal knots/scars
    scar_noise = periodic_fbm(rng, 8, 8, 3)
    scar = np.clip((scar_noise - 0.72) / 0.12, 0.0, 1.0) * 0.85

    bark_white = lerp_rgb((0.76, 0.73, 0.68), (0.92, 0.90, 0.85), paper)
    dark_col = np.array([0.14, 0.13, 0.12], dtype=np.float32)[None, None, :]
    mark = np.clip(dark_band * 0.7 + scar, 0.0, 1.0)
    diffuse = bark_white * (1.0 - mark[..., None]) + dark_col * mark[..., None]

    height = 0.70 + 0.20 * paper - 0.35 * mark
    ao = np.clip(1.0 - 0.45 * mark, 0.35, 1.0)
    rough = np.clip(0.55 + 0.25 * paper + 0.22 * mark, 0.40, 0.94)
    normal = height_to_normal(height, strength=2.6)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, 0.0)


def gen_gold_filigree(rng: np.random.Generator):
    u, v = uv_grids()
    hammer = periodic_worley(rng, 20, 20, jitter=0.7)[0]
    fine = periodic_fbm(rng, 16, 16, 4)
    # Engraved scrollwork pattern
    scroll_a = np.sin(u * 16.0 * math.pi + np.sin(v * 8.0 * math.pi) * 2.0)
    scroll_b = np.sin(v * 16.0 * math.pi + np.sin(u * 8.0 * math.pi) * 2.0)
    scroll = np.clip(np.abs(scroll_a * scroll_b), 0.0, 1.0)
    engrave = np.clip((0.18 - scroll) / 0.12, 0.0, 1.0)

    height = 0.70 + 0.18 * (1.0 - hammer) + 0.06 * fine - 0.35 * engrave
    diffuse = lerp_rgb((0.72, 0.54, 0.18), (0.96, 0.80, 0.36), 0.55 * (1.0 - hammer) + 0.45 * fine)
    diffuse *= (1.0 - 0.42 * engrave[..., None])

    ao = np.clip(1.0 - 0.55 * engrave - 0.12 * hammer, 0.3, 1.0)
    rough = np.clip(0.20 + 0.18 * hammer + 0.28 * engrave, 0.15, 0.65)
    metal = np.full_like(ao, 0.92)
    normal = height_to_normal(height, strength=2.8)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, metal)


def gen_wrought_iron(rng: np.random.Generator):
    hammer = periodic_worley(rng, 18, 18, jitter=0.85)[0]
    forged = periodic_fbm(rng, 12, 12, 5)
    pit = np.clip((hammer - 0.38) / 0.25, 0.0, 1.0)

    height = 0.65 + 0.20 * forged - 0.25 * pit
    diffuse = lerp_rgb((0.10, 0.10, 0.11), (0.24, 0.24, 0.26), 0.6 * forged + 0.4 * (1.0 - pit))

    ao = np.clip(1.0 - 0.42 * pit, 0.4, 1.0)
    rough = np.clip(0.36 + 0.28 * pit + 0.16 * (1.0 - forged), 0.25, 0.82)
    metal = np.full_like(ao, 0.86)
    normal = height_to_normal(height, strength=2.8)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, metal)


def gen_stained_glass(rng: np.random.Generator):
    u, v = uv_grids()
    dx = u - 0.5
    dy = v - 0.5
    r = np.sqrt(dx * dx + dy * dy)
    theta = np.arctan2(dy, dx)

    # Gothic rose-window leaded tracery
    petals = 12
    radial = np.abs(np.sin(theta * petals * 0.5))
    rings = np.abs(np.sin(r * 16.0 * math.pi))
    lead = ((radial < 0.08) | (rings < 0.10) | (r > 0.47)).astype(np.float32)

    # Color sectors: cyan, gold, violet
    sector = ((np.floor((theta + math.pi) / (2 * math.pi) * petals)).astype(np.int32) + (np.floor(r * 8.0)).astype(np.int32)) % 3
    glass_noise = periodic_fbm(rng, 16, 16, 4)

    cyan = np.array([0.12, 0.78, 0.96], dtype=np.float32)
    gold = np.array([0.96, 0.74, 0.18], dtype=np.float32)
    violet = np.array([0.62, 0.22, 0.92], dtype=np.float32)

    glass = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    glass[sector == 0] = cyan
    glass[sector == 1] = gold
    glass[sector == 2] = violet
    glass *= (0.72 + 0.28 * glass_noise[..., None])

    lead_col = np.array([0.07, 0.07, 0.08], dtype=np.float32)[None, None, :]
    diffuse = glass * (1.0 - lead[..., None]) + lead_col * lead[..., None]
    emissive = glass * (1.0 - lead[..., None]) * 0.95

    height = 0.35 + 0.55 * lead + 0.10 * glass_noise * (1.0 - lead)
    ao = np.clip(1.0 - 0.35 * lead, 0.5, 1.0)
    rough = np.clip(0.08 + 0.55 * lead + 0.08 * glass_noise, 0.06, 0.75)
    metal = lead * 0.75
    normal = height_to_normal(height, strength=3.0)
    return to_u8_rgb(diffuse), normal, pack_orm(ao, rough, metal), to_u8_rgb(emissive)


def gen_water_normal(rng: np.random.Generator):
    # Dual-octave seamless wave heightmap
    w1 = periodic_fbm(rng, 6, 10, 4)
    w2 = periodic_fbm(rng, 14, 18, 4)
    u, v = uv_grids()
    swell = 0.5 + 0.5 * np.sin((u * 4.0 + v * 6.0 + w1 * 1.2) * math.pi)
    height = 0.45 * w1 + 0.35 * w2 + 0.20 * swell
    return height_to_normal(height, strength=2.6)


# ---------------------------------------------------------------------------
# 2. Botanical Foliage Card Generators (Diffuse + Normal + Alpha Cutout)
# ---------------------------------------------------------------------------

def _draw_serrated_leaf(
    draw_a: ImageDraw.ImageDraw,
    draw_c: ImageDraw.ImageDraw,
    draw_h: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    angle: float,
    length: float,
    width: float,
    c_base: tuple[int, int, int],
    c_tip: tuple[int, int, int],
):
    """Draw a serrated leaf polygon with central vein onto alpha, color, and height buffers."""
    steps = 14
    pts = []
    ca, sa = math.cos(angle), math.sin(angle)
    px, py = -sa, ca  # perpendicular

    for i in range(steps + 1):
        t = i / float(steps)
        profile = math.sin(t * math.pi) ** 0.75
        serrate = 1.0 + (0.18 if (i % 2 == 1 and 0 < i < steps) else 0.0)
        w = width * profile * serrate
        lx = cx + ca * (t * length) + px * w
        ly = cy + sa * (t * length) + py * w
        pts.append((lx, ly))
    for i in range(steps, -1, -1):
        t = i / float(steps)
        profile = math.sin(t * math.pi) ** 0.75
        serrate = 1.0 + (0.18 if (i % 2 == 1 and 0 < i < steps) else 0.0)
        w = -width * profile * serrate
        lx = cx + ca * (t * length) + px * w
        ly = cy + sa * (t * length) + py * w
        pts.append((lx, ly))

    draw_a.polygon(pts, fill=255)
    mid_col = tuple(int(0.5 * (c_base[k] + c_tip[k])) for k in range(3))
    draw_c.polygon(pts, fill=mid_col)
    draw_h.polygon(pts, fill=165)

    # Tip highlight polygon
    tip_pts = pts[steps // 2 : steps + 1] + pts[steps + 1 : steps + 1 + steps // 2]
    if len(tip_pts) >= 3:
        draw_c.polygon(tip_pts, fill=c_tip)

    # Central midrib vein + lateral veins
    x_end = cx + ca * (length * 0.92)
    y_end = cy + sa * (length * 0.92)
    vein_col = tuple(max(0, min(255, int(c_base[k] * 0.75 + 40))) for k in range(3))
    draw_c.line([(cx, cy), (x_end, y_end)], fill=vein_col, width=3)
    draw_h.line([(cx, cy), (x_end, y_end)], fill=225, width=3)
    for k in range(2, 7):
        tk = k / 7.5
        vx = cx + ca * (length * tk)
        vy = cy + sa * (length * tk)
        vw = width * (math.sin(tk * math.pi) ** 0.75) * 0.75
        for side in (-1.0, 1.0):
            ex = vx + ca * (length * 0.10) + px * (vw * side)
            ey = vy + sa * (length * 0.10) + py * (vw * side)
            draw_h.line([(vx, vy), (ex, ey)], fill=200, width=2)


def _finalize_foliage_buffers(img_c: Image.Image, img_h: Image.Image, img_a: Image.Image, rng: np.random.Generator):
    alpha = np.array(img_a, dtype=np.float32) / 255.0
    # Crisp alpha cutout
    alpha_u8 = np.where(alpha > 0.5, 255, 0).astype(np.uint8)
    alpha_mask = alpha_u8.astype(np.float32) / 255.0

    rgb = np.array(img_c, dtype=np.float32) / 255.0
    # Add organic color variation
    grain = periodic_fbm(rng, 24, 24, 3)
    rgb = np.clip(rgb * (0.86 + 0.28 * grain[..., None]), 0.0, 1.0)
    rgb = dilate_rgb_by_alpha(rgb, alpha_mask, iters=10)

    h_arr = (np.array(img_h, dtype=np.float32) / 255.0) * alpha_mask + 0.15 * grain * alpha_mask
    normal = height_to_normal_non_periodic(h_arr, strength=2.6)
    return to_u8_rgb(rgb), normal, alpha_u8


def gen_foliage_crimson(rng: np.random.Generator):
    img_a = Image.new("L", (SIZE, SIZE), 0)
    img_c = Image.new("RGB", (SIZE, SIZE), (0, 0, 0))
    img_h = Image.new("L", (SIZE, SIZE), 80)
    da, dc, dh = ImageDraw.Draw(img_a), ImageDraw.Draw(img_c), ImageDraw.Draw(img_h)

    # Central woody branchlet & side twigs
    twigs = [
        [(512, 1005), (508, 740), (520, 480), (502, 220)],
        [(510, 760), (350, 620), (220, 510)],
        [(515, 650), (690, 520), (820, 420)],
        [(518, 490), (340, 350), (240, 240)],
        [(512, 380), (680, 260), (790, 170)],
    ]
    for tw in twigs:
        da.line(tw, fill=255, width=14)
        dc.line(tw, fill=(76, 46, 28), width=14)
        dh.line(tw, fill=210, width=14)

    # 22 overlapping serrated autumn leaves in crimson-scarlet-gold gradients
    palettes = [
        ((155, 22, 22), (225, 62, 24)),
        ((178, 34, 18), (242, 138, 28)),
        ((130, 18, 26), (204, 48, 34)),
        ((192, 68, 16), (245, 182, 42)),
    ]
    leaf_specs = [
        (502, 230, -1.55, 210, 78),
        (490, 270, -2.15, 195, 72),
        (525, 260, -0.95, 195, 74),
        (245, 250, -2.35, 190, 70),
        (330, 340, -2.55, 185, 68),
        (380, 380, -1.85, 175, 65),
        (780, 180, -0.75, 185, 70),
        (690, 255, -0.55, 180, 66),
        (640, 300, -1.25, 175, 65),
        (230, 515, -2.65, 200, 75),
        (340, 605, -2.25, 190, 72),
        (410, 660, -2.85, 175, 64),
        (810, 425, -0.50, 195, 72),
        (700, 515, -0.85, 185, 68),
        (620, 575, -0.30, 175, 66),
        (515, 470, -1.95, 185, 70),
        (515, 490, -1.15, 185, 70),
        (508, 630, -2.35, 180, 68),
        (512, 640, -0.75, 180, 68),
        (465, 790, -2.60, 165, 62),
        (550, 795, -0.55, 165, 62),
        (510, 360, -1.55, 170, 66),
    ]
    for i, (lx, ly, ang, ln, wd) in enumerate(leaf_specs):
        c0, c1 = palettes[i % len(palettes)]
        _draw_serrated_leaf(da, dc, dh, lx, ly, ang, ln, wd, c0, c1)

    return _finalize_foliage_buffers(img_c, img_h, img_a, rng)


def gen_foliage_pine(rng: np.random.Generator):
    img_a = Image.new("L", (SIZE, SIZE), 0)
    img_c = Image.new("RGB", (SIZE, SIZE), (0, 0, 0))
    img_h = Image.new("L", (SIZE, SIZE), 80)
    da, dc, dh = ImageDraw.Draw(img_a), ImageDraw.Draw(img_c), ImageDraw.Draw(img_h)

    boughs = [
        (512, 990, 512, 160),
        (512, 820, 220, 520),
        (512, 800, 810, 500),
        (512, 600, 240, 330),
        (512, 580, 790, 320),
        (512, 390, 310, 180),
        (512, 380, 710, 180),
    ]
    for x0, y0, x1, y1 in boughs:
        da.line([(x0, y0), (x1, y1)], fill=255, width=12)
        dc.line([(x0, y0), (x1, y1)], fill=(68, 44, 28), width=12)
        dh.line([(x0, y0), (x1, y1)], fill=200, width=12)

        # Layered pine needle clusters along each bough
        steps = 22
        dx, dy = x1 - x0, y1 - y0
        ang = math.atan2(dy, dx)
        for s in range(2, steps + 1):
            t = s / float(steps)
            bx = x0 + dx * t
            by = y0 + dy * t
            for k in range(7):
                spread = (k - 3) * 0.24 + (rng.random() - 0.5) * 0.12
                n_ang = ang + spread
                n_len = 85 + rng.random() * 55
                nx = bx + math.cos(n_ang) * n_len
                ny = by + math.sin(n_ang) * n_len
                shade = int(rng.integers(0, 35))
                col = (24 + shade // 2, 72 + shade, 32 + shade // 3)
                da.line([(bx, by), (nx, ny)], fill=255, width=6)
                dc.line([(bx, by), (nx, ny)], fill=col, width=6)
                dh.line([(bx, by), (nx, ny)], fill=165 + int(rng.integers(0, 50)), width=6)

    return _finalize_foliage_buffers(img_c, img_h, img_a, rng)


def gen_foliage_birch(rng: np.random.Generator):
    img_a = Image.new("L", (SIZE, SIZE), 0)
    img_c = Image.new("RGB", (SIZE, SIZE), (0, 0, 0))
    img_h = Image.new("L", (SIZE, SIZE), 80)
    da, dc, dh = ImageDraw.Draw(img_a), ImageDraw.Draw(img_c), ImageDraw.Draw(img_h)

    twigs = [
        [(512, 1005), (495, 720), (520, 440), (490, 180)],
        [(500, 740), (310, 590), (190, 460)],
        [(510, 620), (710, 480), (840, 360)],
        [(515, 450), (330, 300), (220, 200)],
        [(505, 340), (700, 220), (810, 130)],
    ]
    for tw in twigs:
        da.line(tw, fill=255, width=9)
        dc.line(tw, fill=(88, 66, 46), width=9)
        dh.line(tw, fill=205, width=9)

    palettes = [
        ((64, 138, 42), (178, 198, 48)),
        ((148, 152, 32), (235, 192, 46)),
        ((48, 118, 48), (124, 178, 54)),
    ]
    # 26 delicate birch leaves
    for i in range(26):
        tw = twigs[i % len(twigs)]
        p0, p1 = tw[0], tw[-1]
        t = 0.25 + 0.72 * ((i * 0.37) % 1.0)
        lx = p0[0] + (p1[0] - p0[0]) * t + (rng.random() - 0.5) * 40
        ly = p0[1] + (p1[1] - p0[1]) * t + (rng.random() - 0.5) * 40
        ang = -math.pi * 0.5 + (rng.random() - 0.5) * 2.2
        ln = 105 + rng.random() * 45
        wd = ln * 0.36
        c0, c1 = palettes[i % len(palettes)]
        _draw_serrated_leaf(da, dc, dh, lx, ly, ang, ln, wd, c0, c1)

    return _finalize_foliage_buffers(img_c, img_h, img_a, rng)


def gen_foliage_grass(rng: np.random.Generator):
    img_a = Image.new("L", (SIZE, SIZE), 0)
    img_c = Image.new("RGB", (SIZE, SIZE), (0, 0, 0))
    img_h = Image.new("L", (SIZE, SIZE), 80)
    da, dc, dh = ImageDraw.Draw(img_a), ImageDraw.Draw(img_c), ImageDraw.Draw(img_h)

    # 30 lush curved woodland grass blades grounded at bottom
    for i in range(30):
        bx = 90 + (i / 29.0) * 844 + (rng.random() - 0.5) * 22
        by = 1020
        height = 480 + rng.random() * 420
        lean = (rng.random() - 0.5) * 240
        bw = 14 + rng.random() * 10
        segs = 10
        pts_l, pts_r = [], []
        for s in range(segs + 1):
            t = s / float(segs)
            cx = bx + lean * (t ** 1.7)
            cy = by - height * t
            w = bw * (1.0 - t ** 1.2)
            pts_l.append((cx - w, cy))
            pts_r.append((cx + w, cy))
        poly = pts_l + pts_r[::-1]
        g_shade = int(rng.integers(0, 45))
        col = (44 + g_shade // 2, 118 + g_shade, 34 + g_shade // 3)
        da.polygon(poly, fill=255)
        dc.polygon(poly, fill=col)
        dh.polygon(poly, fill=150 + int(rng.integers(0, 45)))
        # Center blade ridge
        mid_line = [((pts_l[s][0] + pts_r[s][0]) * 0.5, pts_l[s][1]) for s in range(segs + 1)]
        dh.line(mid_line, fill=215, width=2)

    # 7 tiny golden & crimson wildflowers
    flower_cols = [(242, 198, 42), (218, 52, 42), (248, 218, 72)]
    for f in range(7):
        fx = 160 + f * 115 + (rng.random() - 0.5) * 40
        fy = 460 + rng.random() * 240
        da.line([(fx, 1020), (fx + (rng.random() - 0.5) * 30, fy)], fill=255, width=5)
        dc.line([(fx, 1020), (fx, fy)], fill=(54, 128, 38), width=5)
        fcol = flower_cols[f % len(flower_cols)]
        for p in range(5):
            pa = p * (2 * math.pi / 5.0)
            px = fx + math.cos(pa) * 16
            py = fy + math.sin(pa) * 16
            da.ellipse([px - 10, py - 10, px + 10, py + 10], fill=255)
            dc.ellipse([px - 10, py - 10, px + 10, py + 10], fill=fcol)
            dh.ellipse([px - 10, py - 10, px + 10, py + 10], fill=220)
        dc.ellipse([fx - 7, fy - 7, fx + 7, fy + 7], fill=(120, 60, 18))

    return _finalize_foliage_buffers(img_c, img_h, img_a, rng)


# ---------------------------------------------------------------------------
# Runner & Validation
# ---------------------------------------------------------------------------

def main():
    t0 = time.time()
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    pbr_sets = [
        ("T_Limestone_Ashlar", gen_limestone_ashlar),
        ("T_Slate_Plaza", gen_slate_plaza),
        ("T_Oak_Planks", gen_oak_planks),
        ("T_Cabin_Logs", gen_cabin_logs),
        ("T_Crimson_Tapestry", gen_crimson_tapestry),
        ("T_Forest_Grass", gen_forest_grass),
        ("T_Forest_DirtPath", gen_forest_dirtpath),
        ("T_Cliff_Rock", gen_cliff_rock),
        ("T_Bark_Pine", gen_bark_pine),
        ("T_Bark_Birch", gen_bark_birch),
        ("T_Gold_Filigree", gen_gold_filigree),
        ("T_Wrought_Iron", gen_wrought_iron),
    ]

    foliage_sets = [
        ("T_Foliage_Crimson", gen_foliage_crimson),
        ("T_Foliage_Pine", gen_foliage_pine),
        ("T_Foliage_Birch", gen_foliage_birch),
        ("T_Foliage_Grass", gen_foliage_grass),
    ]

    manifest = {
        "resolution": f"{SIZE}x{SIZE}",
        "normal_convention": "UE5_DirectX_MinusY",
        "orm_packing": "R=AO, G=Roughness, B=Metallic",
        "sets": {},
        "validation": {"passed": True, "errors": [], "normal_blue_means": {}},
    }

    all_files: list[Path] = []

    for idx, (name, fn) in enumerate(pbr_sets):
        rng = np.random.default_rng(1000 + idx)
        d, n, orm = fn(rng)
        fd, fn_p, form = OUT_DIR / f"{name}_D.png", OUT_DIR / f"{name}_N.png", OUT_DIR / f"{name}_ORM.png"
        save_png(d, fd, "RGB")
        save_png(n, fn_p, "RGB")
        save_png(orm, form, "RGB")
        all_files.extend([fd, fn_p, form])
        manifest["sets"][name] = {"type": "pbr", "maps": [fd.name, fn_p.name, form.name]}

    # T_Stained_Glass (_D, _N, _ORM, _E)
    d, n, orm, e = gen_stained_glass(np.random.default_rng(2001))
    sg_files = [
        (d, OUT_DIR / "T_Stained_Glass_D.png"),
        (n, OUT_DIR / "T_Stained_Glass_N.png"),
        (orm, OUT_DIR / "T_Stained_Glass_ORM.png"),
        (e, OUT_DIR / "T_Stained_Glass_E.png"),
    ]
    for arr, path in sg_files:
        save_png(arr, path, "RGB")
        all_files.append(path)
    manifest["sets"]["T_Stained_Glass"] = {"type": "pbr_emissive", "maps": [p.name for _, p in sg_files]}

    # T_Water_Normal (_N only)
    wn = gen_water_normal(np.random.default_rng(2002))
    wn_p = OUT_DIR / "T_Water_Normal_N.png"
    save_png(wn, wn_p, "RGB")
    all_files.append(wn_p)
    manifest["sets"]["T_Water_Normal"] = {"type": "normal_only", "maps": [wn_p.name]}

    # Foliage Card Sets (_D, _N, _A)
    for idx, (name, fn) in enumerate(foliage_sets):
        rng = np.random.default_rng(3000 + idx)
        d, n, a = fn(rng)
        fd, fn_p, fa = OUT_DIR / f"{name}_D.png", OUT_DIR / f"{name}_N.png", OUT_DIR / f"{name}_A.png"
        save_png(d, fd, "RGB")
        save_png(n, fn_p, "RGB")
        save_png(a, fa, "L")
        all_files.extend([fd, fn_p, fa])
        manifest["sets"][name] = {"type": "foliage_card", "maps": [fd.name, fn_p.name, fa.name]}

    # Validate every generated PNG
    total_bytes = 0
    for path in all_files:
        total_bytes += path.stat().st_size
        with Image.open(path) as im:
            if im.size != (SIZE, SIZE):
                manifest["validation"]["passed"] = False
                manifest["validation"]["errors"].append(f"{path.name}: bad size {im.size}")
            arr = np.array(im)
            if float(arr.std()) < 1.0:
                manifest["validation"]["passed"] = False
                manifest["validation"]["errors"].append(f"{path.name}: appears blank (std={arr.std():.2f})")
            if path.name.endswith("_N.png"):
                mean_b = float(arr[:, :, 2].mean())
                manifest["validation"]["normal_blue_means"][path.name] = round(mean_b, 2)
                if mean_b <= 180.0:
                    manifest["validation"]["passed"] = False
                    manifest["validation"]["errors"].append(f"{path.name}: mean(B)={mean_b:.2f} <= 180")
            if path.name.endswith("_A.png"):
                if im.mode != "L":
                    manifest["validation"]["passed"] = False
                    manifest["validation"]["errors"].append(f"{path.name}: mode {im.mode} != L")

    manifest["summary"] = {
        "texture_sets": len(manifest["sets"]),
        "total_png_files": len(all_files),
        "total_mb": round(total_bytes / (1024.0 * 1024.0), 2),
        "elapsed_sec": round(time.time() - t0, 2),
    }

    manifest_path = OUT_DIR / "texture_manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")

    print(f"Generated {manifest['summary']['texture_sets']} sets ({manifest['summary']['total_png_files']} PNGs), "
          f"{manifest['summary']['total_mb']} MB in {manifest['summary']['elapsed_sec']}s")
    print(f"Validation passed: {manifest['validation']['passed']}, errors: {manifest['validation']['errors']}")
    if not manifest["validation"]["passed"]:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
