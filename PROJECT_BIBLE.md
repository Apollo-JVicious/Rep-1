# Crimson Zero — Project Bible (Unified Canon & Architecture)

> **Target Engine:** Unreal Engine 5.8 (`UE_5.8`) | **Target Hardware:** Windows DX12 (AMD Ryzen 7 9800X3D, Radeon RX 7800 XT 16GB VRAM) | **Release:** `v1.0`

---

## v1.0 Shipped Vertical Slice Summary
- **Playable Maps (`Content/Maps/`):** `L_TitleScreen`, `L_Zero_Academy` (Zero's Room 9 → 160m × 160m Lumeris Academy courtyard), and `L_Aria_Forest` (Aria's notched-log cabin → 600m × 600m Crimson Forest valley).
- **Combat & Encounters:** Light Rhythm Strike (`LMB`/`F`), Heavy Crimson Cleave (`RMB`/`Q`), Rhythm Dash (`Ctrl`/`C`), Zero's `0.5s` Telegraph Sight + Mana-Cancellation Counter (`RMB`/`Q`), Aria's Crimson Awakening (`R`), and 3-Wave Escalating Rhythm Arena Trials culminating in `Rift Warden` and `Crimson Grove Guardian`.
- **Persistence, Lore & UI:** `UCrimsonZeroSaveGame` (`CrimsonZeroSlot.sav` for Shards, Best Ranks, High Scores, `Lore 0/6..6/6`, Audio/Graphics settings), 6 `ACrimsonLoreActor` pedestals (`SM_Lore_Pedestal`), `SCrimsonLoreOverlayWidget`, and `SCrimsonPauseMenuWidget` (`Esc`/`P`).
- **Audio & VFX:** `1.2s` smooth dual-`AudioComponent` crossfades across `96` (`Title`/`Exploration`), `104` (`Forest`), `128` (`Combat`), and `140` (`Boss`) BPM tracks + 5 UE 5.8 Niagara systems (`Content/VFX/`).
- **Packaging:** Verified standalone Windows build (`Dist\Windows\CrimsonZero.exe` via `RunUAT.bat BuildCookRun`) + UE 5.8 Editor quick-launcher (`Launch_CrimsonZero_UE5.bat`).

---

## 1. World & Narrative Unification (*Crimson Zero*)

*Crimson Zero* bridges the mana-academy & Hollow Rift cosmology of **Zero: Rank None** with the awakened blade resonance of **Crimson Sword / Crimson Dragons**.

### Core Factions & Setting
- **Lumeris Academy & Salt Mill Hollow Rifts** *(from `zero-rank-none-webtoon/bible/CANON.md`)*: Warm limestone spires (`#EAE6DF`), deep obsidian shadows (`#0B101B`), Academy navy (`#222B42`), and cyan-violet mana sky-strings. Hollow Rifts fracture reality into combat chambers ruled by unstable mana harmonics.
- **Crimson Resonance** *(from `crimson-sword-game-assets`)*: Ancient crimson-forged relics (`Crimson_Sword_Standard`, `Crimson_Sword_Awakened`, `Crimson_Amulet`) that channel high-energy dragonfire harmonics—the polar opposite of Zero's nullification field. `[Awaiting External Crimson Dragons Docs for extended dragonflight lore & faction names]`

### Unified Character Roster (Vertical Slice & Forward Canon)
| Character | Origin | Role in *Crimson Zero* | Key Mechanics & Visual Anchors |
| :--- | :--- | :--- | :--- |
| **Zero** (`CHAR_01`) | *Zero: Rank None* | Protagonist (26yo, 6'0") | Slate-grey hoodie (`#7E8287`), wooden bo staff (`ZeroBoStaff`). **Local Mana-Cancellation Shell** (`3.0m → 0.3m` radius) + **0.5s Pre-Movement Telegraph Sight** (`#FF4D6D` / `#F3C969` enemy attack trajectories). |
| **Aria** | *Crimson Sword* | Co-Protagonist / Resonance Vanguard | Rigged Vanguard (`Aria_v2_CleanMesh.fbx`). Wields `Crimson_Sword_Standard` → `Crimson_Sword_Awakened` & `Crimson_Amulet`. High-electrostatic hair/aura flare on S-SS-SSS Style Ranks. |
| **Seo Hwarin** (`CHAR_02`) | *Zero: Rank None* | Academy Summoner / Ally (17yo, 5'3") | Copper-orange high ponytail, navy gold-trimmed blazer, emerald eyes. |
| **Fang → Axel** (`CHAR_03`) | *Zero: Rank None* | Soul-Bond Dire Wolf (`B` → `S` Rank) | Evolves from `Ironmane` to `Argent Ironmane` (`#E6ECF5`) when mana ceiling unlocks. |
| **Headmistress Seraphine Lorne** | *Zero: Rank None* | Academy Authority | Sleek jet-black low bun, asymmetrical black/gold coat. |
| **Cassian Rook** | *Zero: Rank None* | Noble Antagonist (House Rook) | Platinum-blonde, royal-blue/silver noble coat. |
| **Kael Merrin / Lumi / Corin Hale** | *Zero: Rank None* | Forward-Locked Allies & Bosses (Ch. 3–9) | `Kael` (`fold-step` spatial dash), `Lumi` (waist-length hair + Slime Form), `Hale` (runed rapier), `King of Avelune` (Salt Mill boss). |

---

## 2. Core Gameplay Systems Map

| Source Prototype | Extracted System | UE 5.8 Plugin / Module | Vertical-Slice Behavior |
| :--- | :--- | :--- | :--- |
| **Post City Aura** | Quantized Rhythm Hack-and-Slash | `CrimsonZeroCore` + `AdaptiveMusic` | 4-band frequency combat (`CrimsonBass`, `CyanSynth`, `MagentaLead`, `YellowHighs`), bar-line tempo subdivisions (`0.25x–1.25x`), weapon cycling, `D→SSS` Style Rank, beat-window hit grading. |
| **Zero: Rank None** | Telegraph Sight & Cancellation Shell | `CrimsonZeroCore` + `HairPhysics` | `0.5s` pre-movement enemy strike telegraph synced to upcoming downbeats; cancellation pulse dampens ambient mana & hair electrostatic lift. |
| **Zero Dungeon Crawler** | Modular Rift Room Progression | `CrimsonZeroCore` | Arena/corridor state transitions (`Exploration → Tension → Combat → Boss`) driving `AdaptiveMusic` stems and encounter gates. |
| **Kimuki Live Lounge (UE5)** | Camera Occlusion Cutaway & Vibe Lighting | `DitherOcclusion` | Upgrades `MPC_Cutaway` / `MF_CameraCutaway` + `KL_Dither` to a universal `DitherTemporalAA` camera-to-player capsule sweep (`UDitherOcclusionComponent`). |
| **Hair Sim (`hair_physics_sim.html` + `hair-fluid-engine`)** | GPU PBD + Electrostatic + Fluid Hair | `HairPhysics` | Dual-mode RDG HLSL compute solver (`HairPBDSolver.usf` `[numthreads(64,1,1)]`) supporting hybrid guide-cards (`HybridGuideCards`) and `.hairbin` v1 individual strands (`StrandFluidIndividual`). |

### StrandFluid 3D Integration (`HairPhysics` + `hair-fluid-engine`)
- **Binary Format (`.hairbin` v1)**: Magic `0x52494148` (`'HAIR'`), Version `1`, byte length `32 + G*K*16 + G*8 + S*8 + S*16 + S*K*16` (`FHairBinLoader` + `Tools/import_strandfluid_groom.py`).
- **Coordinate Conversion**: Three.js Y-up meters → UE5 Z-up centimeters (`UE.X = +Z * 100`, `UE.Y = +X * 100`, `UE.Z = +Y * 100`, lengths/radii `* 100`).
- **7-Primitive Body Colliders (`female` / `male`)**: 4 ellipsoids (`cranium`, `upper_face`, `jaw_chin`, `upper_torso`) + 3 capsules (`neck`, `shoulder_left`, `shoulder_right`) + 4 LOD tiers (`ultra`, `high`, `medium`, `low`).
- **Compiled Grooms → Character Mapping** *(interactive preview via `open_strandfluid`)*:
  - `long_silk` (416 guides, 24,576 strands, 24 segs, 9.72 MB) → **Aria / Seo Hwarin / Lumi** (`Content/Grooms/long_silk/Aria_LongSilk_Groom.abc` + `aria_head_socket.json`)
  - `short_flow` (300 guides, 14,336 strands, 24 segs, 5.69 MB) → **Zero** (`Content/Grooms/short_flow/Zero_ShortFlow_Groom.abc` + `zero_head_socket.json`)
  - `wavy_flow` (360 guides, 18,432 strands, 24 segs, 7.31 MB) & `bob_cut` (352 guides, 20,480 strands, 24 segs, 8.10 MB) → **Character variants**
- **Meshy 7.5 UE5 Mannequin Rigs & Turnaround Sheets**:
  - **Aria**: `Content/Characters/Aria/Meshy_Aria_Rigged/Aria_UE5_Rigged.fbx` (+ `Walking`/`Running` FBX anims, `Aria_UE5_StrandFluid.blend`, turnaround sheets in `ReferenceSheets/Meshy_Aria/`).
  - **Zero**: `Content/Characters/Zero/Meshy_Zero_Rigged/Zero_UE5_Rigged.fbx` (+ `Walking`/`Running` FBX anims, `Zero_UE5_StrandFluid.blend`, turnaround sheets in `ReferenceSheets/Meshy_Zero/`).

---

## 3. Local Context & Asset Migration Map

> Assets remain in their original scratch folders until Stage 3 migration is approved.

| Source Folder (`C:\Users\javic\.gemini\antigravity\scratch\...`) | Reusable Assets / Code | Target Destination in `crimson-zero-ue5` |
| :--- | :--- | :--- |
| `kimuki-live-lounge-ue5` | `MF_CameraCutaway` math, `SMX_*` submix & `MetaSoundBuilderSubsystem` patterns, RX 7800 XT `DefaultEngine.ini` flags | `Plugins/DitherOcclusion/`, `Tools/ue5_bootstrap_vertical_slice.py`, `Config/DefaultEngine.ini` |
| `post-city-aura` | `PostCityAuraCore.h/.cpp` rhythm combat & style rank logic; `Aria_Crimson_Horned_Vanguard.fbx` | `Plugins/CrimsonZeroCore/`, `Content/Characters/Aria/` *(Stage 3)* |
| `crimson-sword-game-assets` | `v2/exports/Aria_v2_Rigged.fbx`, `Crimson_Sword_Standard_v2.fbx`, `Crimson_Sword_Awakened_v2.fbx`, `Crimson_Amulet.fbx`, `v2/textures/*` | `Content/Characters/Aria/`, `Content/Weapons/` *(Stage 3)* |
| `zero-rank-none-webtoon` | `bible/CANON.md`, character reference sheets (`bible/refs/`) | Referenced by `PROJECT_BIBLE.md` |
| `zero-rank-none-3d` | `unreal_amd_upscaler` FSR scripts | `Tools/` *(optional Stage 3 integration)* |
| `hair-fluid-engine` | `HairFluidSolver.js` equations, `.hairbin` v1 spec, `blender/export_groom.py`, 4 compiled grooms (`long_silk`, `short_flow`, `wavy_flow`, `bob_cut`), `open_strandfluid` interactive preview | `Plugins/HairPhysics/`, `Tools/import_strandfluid_groom.py`, `Content/Grooms/{long_silk,short_flow}/` (`.hairbin`, `.abc`, `*_head_socket.json`) |
| `[Pending User Path]` | `hair_physics_sim.html`, Crimson Dragons docs, Zero Dungeon Crawler / Unity Spark exports | Integrated in Stage 2 |
