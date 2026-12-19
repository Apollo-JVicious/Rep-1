# Crimson Zero (UE 5.8)

Unified Unreal Engine 5.8 (`UE_5.8`) repository for **Crimson Zero**, combining modular rhythm hack-and-slash combat, custom GPU PBD/electrostatic hair physics, Quartz + MetaSounds adaptive music, and camera dither occlusion.

## Play Now (v1.0 — Standalone Windows Build or UE 5.8 Editor)
1. **Option A — Standalone Packaged Windows Build (`Dist\Windows\CrimsonZero.exe`):**
   - If you have packaged the standalone build locally (via `RunUAT.bat BuildCookRun -project="$PWD\CrimsonZero.uproject" -platform=Win64 -configuration=Development -cook -allmaps -build -stage -pak -archive -archivedirectory="$PWD\Dist"`), launch directly:
     ```powershell
     .\Dist\Windows\CrimsonZero.exe -ResX=1920 -ResY=1080 -windowed
     ```
2. **Option B — UE 5.8 Editor Quick-Launcher (`Launch_CrimsonZero_UE5.bat`):**
   ```powershell
   .\Launch_CrimsonZero_UE5.bat
   ```
   This opens `/Game/Maps/L_TitleScreen` in standalone `-game` mode (`1920x1080` windowed).
3. **v1.0 Feature Highlights:**
   - **Persistent Save System (`CrimsonZeroSlot.sav`):** Saves collected Resonance Shards, Best Style Ranks & High Scores per world, discovered **Lore Codex (`Lore 0/6..6/6`)**, and Audio/Graphics settings.
   - **3-Wave Escalating Rhythm Arena Trials:** Progressive waves in both Lumeris Academy and Crimson Forest culminating in Mini-Bosses (`Rift Warden` & `Crimson Grove Guardian`), Trial Shrines, and the **Trial Victory Banner** (`SFX_UI_VictoryFanfare_01`).
   - **6 Interactive Lore Pedestals (`SM_Lore_Pedestal`) & Waystone Portals (`SM_Waystone_Portal`):** Press `E` to read world lore (`SCrimsonLoreOverlayWidget`) or travel between realms.
   - **Pause & Settings Menu (`Esc` / `P`):** Adjust Master/Music/SFX volume and Graphics presets, restart trials, or return to the Title Screen.
   - **`1.2s` Smooth Dual-AudioComponent Crossfades:** Seamless transitions across `96` (`Title` / `Exploration`), `104` (`Forest`), `128` (`Combat`), and `140` (`Boss`) BPM tracks.
   - *(See [`RELEASE_NOTES_v1.0.md`](RELEASE_NOTES_v1.0.md) for the full v1.0 changelog.)*
2. **Playable Worlds (v0.3 High-Fidelity World):**
   - **Title Screen (`/Game/Maps/L_TitleScreen`):** Twilight-gold diorama featuring Zero & Aria in natural walk poses (built-in sculpted hair), branching trees, stained-glass spire, granite boulder, campfire, Slate Title UI, and `MUS_Title_96BPM_Am_Main`. Press `1` (or click **Play Zero**) or `2` (or click **Play Aria**).
   - **Zero's Room 9 → Lumeris Academy (`/Game/Maps/L_Zero_Academy`):** Start inside Zero's vaulted Room 9 with oak planks, crimson-gold tapestry, ashlar walls, sconces, banners, and Bo Staff; walk to the oak door and press `E` to swing it open onto the grand terrace overlooking the 160m × 160m courtyard, central fountain, stone balustrades, flying-buttress stained-glass spires, double-helix mana sky-strings, **4 Rift Sentinels**, the **Rift Warden** Mini-Boss, **8 Resonance Shards**, and an **Academy Trial Shrine**.
   - **Aria's Woodland Cabin → Crimson Forest (`/Game/Maps/L_Aria_Forest`):** Start inside Aria's notched-log woodland cabin with stacked timber walls, chimney, crimson rug, Crimson Sword, weapon rack, map table, and lantern; press `E` at the cabin door to step onto the campfire porch and explore the 600m × 600m golden-hour Crimson Forest valley with HISM-instanced botanical foliage & wildflowers, branching oaks/pines/birches, wooden bridge, fallen logs, **4 Corrupted Forest Stalkers**, the **Crimson Grove Guardian** Mini-Boss, **8 Resonance Shards**, and a **Forest Waystone Shrine**.
3. **v0.5 Niagara VFX, Interior Polish & Distant Horizons:**
   - **5 UE 5.8 Niagara VFX Systems (`Content/VFX/`):** `NS_Campfire_Embers`, `NS_Academy_ManaMotes`, `NS_Forest_SunMotes`, `NS_Hit_Sparks` (enemy impact), and `NS_Cleave_Shockwave` (Cleave / Mana-Cancellation Counter), driven by `ACrimsonAmbientVFXActor` and `UNiagaraFunctionLibrary::SpawnSystemAtLocation`.
   - **Distant Horizons:** `SM_Distant_MountainRing` (`360°` jagged mountain silhouette, `R=240m..340m`) across Title Screen, Academy, and Forest, plus 6 outer Academy Spire silhouettes (`R=135m..190m`).
   - **Interior Architectural Depth:** Zero's Room 9 upgraded with oak/stone ceiling beams (`SM_Room_CeilingBeam`), carved stone baseboards, and a recessed Gothic stained-glass window (`SM_Gothic_WindowFrame`); Aria's Cabin upgraded with timber porch columns, overhanging eaves, glowing hearth chimney (`NS_Campfire_Embers`), and an interior-visible Weapon Rack (`SM_Crimson_Sword_Standard` & `SM_Crimson_Sword_Awakened`).
4. **v0.3 High-Fidelity Rendering & World Kit:**
   - **53 `1024x1024` PBR Textures (`Content/Textures/World/`):** Seamless tileable diffuse (`*_D`), DirectX tangent-space normal (`*_N`), packed `ORM` (`R=AO, G=Roughness, B=Metallic`), emissive stained glass (`*_E`), and alpha-cutout botanical foliage cards (`*_A`).
   - **7 Master Materials + 36 Material Instances (`Content/Materials/World/`):** `M_CZ_PBR_Textured`, `M_CZ_DitherInterior_Textured`, `M_CZ_Foliage_Botanical`, `M_CZ_Terrain_Master`, `M_CZ_Water_Animated`, `M_CZ_StainedGlass_Emissive`, and `M_CZ_EmissiveGlow`.
   - **HISM Botanical Foliage & Sculpted Kits:** `HierarchicalInstancedStaticMeshComponent` scatter for branching trees, grass tufts, ferns, boulders, and fallen logs; sculpted Rift Sentinels, Corrupted Forest Stalkers, and faceted Resonance Shards.
4. **v0.4 Combat Feel & Signature Abilities:**
   - **Hit-Stop, Attack Lunge & Camera Punch:** Forward lunge (`280 cm/s` Light / `380 cm/s` Heavy & Counter), `0.045s` hit-stop micro-freeze on struck targets, dynamic camera punch (`FOV 90→96`, `TargetArmLength 240→222`), and `WeaponGlowLight` swing/counter flares.
   - **Zero — `0.5s` Telegraph Sight & Mana-Cancellation Counter (`RMB` / `Q`):** When an enemy within `700 cm` telegraphs, Zero's Telegraph Sight triggers a `0.72x` focus dilation + cyan HUD banner; pressing `RMB` / `Q` within `460 cm` executes an instant **Mana-Cancellation Counter** (`0` Resonance cost, `0.8s` cooldown, `95` damage, `1.4s` stagger, `+250` Style, `PERFECT COUNTER!`).
   - **Aria — Crimson Awakening (`R`):** At `≥ 60` Resonance (or auto-trigger at `100` in combat), Aria swaps to `SM_Crimson_Sword_Awakened` with `1.5x` damage, `1.22x` movement speed, and a continuous crimson `WeaponGlowLight` (`9/s` Resonance drain).
   - **Defeat / Sanctuary Respawn & Trial Victory Banner:** Falling to `0 HP` triggers a `1.8s` Sanctuary Respawn (`FALLEN — RETURNING TO SANCTUARY...`) that restores HP/Resonance and resets the wave; defeating all enemies in a zone displays the **Trial Victory Banner** (`TRIAL COMPLETE — STYLE RANK <X> · PERFECT HITS: <Y>%`).
5. **v0.2 Combat, Encounters & Dynamic Music:**
   - **Light Rhythm Strike (`LMB` / `F`):** `260 cm` forward cone strike graded on the beat (`PERFECT! +120` / `GOOD! +60`), with weapon swing arc and knockback.
   - **Heavy Crimson Cleave (`RMB` / `Q`):** Costs `25` Resonance (`2.0s` cooldown); unleashes a `380 cm` radial shockwave (`60` damage), staggers telegraphing enemies, and triggers `TriggerManaCancellationPulse()`.
   - **Rhythm Dash (`Left Ctrl` / `C`):** `0.22s` invulnerable lunge (`0.65s` cooldown); dashing near a telegraphing enemy awards `PERFECT DODGE! (+150 Style)`.
   - **Telegraph Sight & Mini-Bosses:** Enemies and Mini-Bosses (`Rift Warden`, `Crimson Grove Guardian`) project an expanding `0.65s` rune ring (`SM_Telegraph_Ring`) before striking.
   - **Resonance Shards & Trial Shrines:** Collect Resonance Shards (`+15 HP`, `+25 Resonance`, `+100 Style`) or press `E` at a Trial Shrine to restore full HP/Resonance and reset the wave.
   - **Automatic Music Escalation:** Transitions automatically between `MUS_Exploration_96BPM_Am_Base` / `MUS_Forest_104BPM_Em_Base` (out of combat), `MUS_Combat_128BPM_Dm_Base` (engaged enemies), and `MUS_Boss_140BPM_Fsm_Base` (engaged Mini-Boss).
7. **Controls:**
   - **Move:** `W A S D` / Arrow Keys
   - **Camera:** Mouse
   - **Sprint:** `Left Shift`
   - **Jump:** `Space`
   - **Light Rhythm Strike:** `Left Mouse Button` or `F`
   - **Heavy Crimson Cleave / Mana-Cancellation Counter:** `Right Mouse Button` or `Q`
   - **Rhythm Dash:** `Left Ctrl` or `C`
   - **Crimson Awakening (Aria):** `R`
   - **Interact (Door / Lore Pedestal / Trial Shrine / Waystone Portal):** `E`
   - **Switch World (Academy ↔ Forest):** `Tab`
   - **Pause / Settings Menu:** `Esc` or `P`
   - **Return to Title Screen:** `F9` or `BackSpace`
   - **Quick-Start (on Title Screen):** `1` (Zero / Academy) or `2` (Aria / Forest)
7. **Custom Music Tracks (`Content/Audio/CustomDropIn/`):**
   - Drop `.wav` or `.mp3` files into [`Content/Audio/CustomDropIn/`](Content/Audio/CustomDropIn/README.md), convert to 48 kHz / 16-bit stereo PCM `.wav` using the `MUS_<State>_<BPM>BPM_<Key>_<StemRole>.wav` naming convention, validate with `py Tools/flow_music_sync.py --validate-only`, and import via `Tools/import_local_music.py` (keep uncompressed 24-bit/96 kHz masters in `AudioMasters_Local/`, which is gitignored).

## Target Workstation & Engine
- **Engine:** Unreal Engine `5.8` (`UE_5.8`, DX12, Lumen, Virtual Shadow Maps, TSR)
- **Target Hardware:** Windows 11, AMD Ryzen 7 9800X3D, AMD Radeon RX 7800 XT (16GB VRAM)

## Prerequisites
1. **Unreal Engine 5.8** installed at `C:\Program Files\Epic Games\UE_5.8`.
2. **Git & Git LFS** (`git lfs install` before cloning or committing binaries).
3. **Visual Studio 2022 (17.8+) or Build Tools 2022** with:
   - *Desktop development with C++*
   - *Game development with C++*
   - Windows 10/11 SDK
   - **.NET Framework 4.8.1 Developer Pack** (required by UE 5.8 `Build.bat` / UBT)
   > **Note:** C++ compilation of the 4 modular plugins (`CrimsonZeroCore`, `HairPhysics`, `AdaptiveMusic`, `DitherOcclusion`) requires MSVC/Visual Studio 2022 + .NET Framework 4.8.1 Developer Pack installed on Windows.

## Modular Plugin Architecture
- `Plugins/CrimsonZeroCore` — Quantized rhythm combat (`D→SSS` Style Rank), 4-band frequency counterplay, weapon cycling, `0.5s` Telegraph Sight cues, and Rift room state loop.
- `Plugins/HairPhysics` — Custom C++ + HLSL RDG compute PBD/XPBD solver (`Shaders/Private/HairPBDSolver.usf`) supporting hybrid guide-cards, asymmetric guide→passive coupling, silhouette-adaptive cards, Debye-Hückel electrostatics, and `.hairbin` v1 grooms.
- `Plugins/AdaptiveMusic` — `UAdaptiveMusicSubsystem` owning a Quartz Clock (`CrimsonZeroMasterClock`), MetaSound parameter bridge, `audio_manifest.json` loader, and beat/bar timing evaluator.
- `Plugins/DitherOcclusion` — Camera-to-target sweep component (`UDitherOcclusionComponent`) + `MPC_DitherOcclusion` / `MF_CrimsonDitherOcclusion` (`DitherTemporalAA`).

## Setup & Build (Windows PowerShell)
1. **Compile Editor target via UE 5.8 `Build.bat`:**
   ```powershell
   & "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" `
     CrimsonZeroEditor Win64 Development `
     -Project="$PWD\CrimsonZero.uproject" -WaitMutex -FromMsBuild
   ```
2. **Bootstrap UE 5.8 starter assets** (`MPC_DitherOcclusion`, `MF_CrimsonDitherOcclusion`, `SMX_*` submixes, `MS_CrimsonZeroMusic`):
   ```powershell
   & "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
     "$PWD\CrimsonZero.uproject" -ExecutePythonScript="$PWD\Tools\ue5_bootstrap_vertical_slice.py" -unattended -nop4
   ```

## Flow Music Asset Pipeline
1. Keep uncompressed 24-bit/96kHz Flow Music master exports in `AudioMasters_Local/` (gitignored, never pushed to GitHub LFS).
2. Export loop-trimmed **48kHz / 16-bit PCM `.wav`** stems into `Content/Audio/Music/<State>/` (`Exploration`, `Tension`, `Combat`, `Boss`, `Stingers`) and SFX into `Content/Audio/SFX/<Category>/`.
3. Follow the strict naming convention:
   - **Music stems:** `MUS_<State>_<BPM>BPM_<Key>_<StemRole>.wav` (e.g., `MUS_Combat_128BPM_Dm_Drums.wav`)
   - **SFX:** `SFX_<Category>_<Action>_<Variant>.wav` (e.g., `SFX_Combat_CrimsonSlash_01.wav`)
4. Register track metadata, loop bar ranges, and intensity layers in [`Content/Audio/audio_manifest.json`](Content/Audio/audio_manifest.json).
5. Validate naming & LFS file sizes locally before importing:
   ```powershell
   python Tools/flow_music_sync.py --validate-only
   ```
   Or batch-import inside UE 5.8 Editor:
   ```powershell
   & "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
     "$PWD\CrimsonZero.uproject" -ExecutePythonScript="$PWD\Tools\flow_music_sync.py" -unattended -nop4
   ```

## Characters, Turnaround Sheets & StrandFluid Grooms
- **Meshy 7.5 UE5 Mannequin Rigs:**
  - `Content/Characters/Aria/Meshy_Aria_Rigged/Aria_UE5_Rigged.fbx` (+ `Walking`/`Running` FBX anims, `Aria_UE5_StrandFluid.blend`)
  - `Content/Characters/Zero/Meshy_Zero_Rigged/Zero_UE5_Rigged.fbx` (+ `Walking`/`Running` FBX anims, `Zero_UE5_StrandFluid.blend`)
- **Turnaround Reference Sheets:** `ReferenceSheets/Meshy_Aria/` and `ReferenceSheets/Meshy_Zero/` (`front`/`back`/`side` PNGs)
- **UE 5.8 Alembic Grooms & Head-Socket Calibration:**
  - `Content/Grooms/long_silk/Aria_LongSilk_Groom.abc` + `aria_head_socket.json` (paired with `groom.hairbin` / `groom.manifest.json`)
  - `Content/Grooms/short_flow/Zero_ShortFlow_Groom.abc` + `zero_head_socket.json` (paired with `groom.hairbin` / `groom.manifest.json`)

## Milestone Roadmap
- **M0 — Repo Bootstrap (Current):** Modular `.uproject` + 4 plugins, `.gitignore`/`.gitattributes` (LFS), `PROJECT_BIBLE.md`, Flow Music pipeline, UE 5.8 bootstrap scripts.
- **M1 — Minimal Playable Vertical Slice:** Single Rift Arena (`L_VerticalSlice_RiftArena`), Aria/Zero movement + beat-graded slash/parry, Quartz+MetaSounds 4-state stem crossfade, `DitherOcclusion` active on arena pillars.
- **M2 — GPU HairPhysics & `.hairbin` / Card Coupling:** Full RDG compute dispatch wired to `UHairPhysicsComponent` + Niagara/VertexFactory rendering, electrostatic/mana-cancellation gameplay coupling.
- **M3 — Rift Dungeon Loop & Boss Encounter:** Multi-room Rift progression (`Exploration → Tension → Combat → Boss`), Telegraph Sight boss encounter, and AMD FSR / 4K capture polish.
