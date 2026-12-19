# Crimson Zero v1.0 — Release Notes

**Target Engine:** Unreal Engine `5.8` (`UE_5.8`, DX12, Lumen, Virtual Shadow Maps, TSR)  
**Target Platform:** Windows 11 (64-bit) — Verified on AMD Ryzen 7 9800X3D + Radeon RX 7800 XT

---

## Highlights in v1.0

### 1. Standalone Windows Build & Editor Quick-Launch
- **Packaged Standalone Build:** `Dist\Windows\CrimsonZero.exe` (built via `RunUAT.bat BuildCookRun` with `-cook -allmaps -build -stage -pak -archive`, IoStore + `.pak`, 762 cooked packages).
- **UE 5.8 Editor Launcher:** `Launch_CrimsonZero_UE5.bat` launches `/Game/Maps/L_TitleScreen` in standalone `-game` mode (`1920x1080` windowed).

### 2. Three Playable Worlds & Seamless Waystone Travel
- **Title Screen (`/Game/Maps/L_TitleScreen`):** Twilight-gold diorama with Zero & Aria in walk poses, distant mountain horizon, Niagara embers & mana motes, Slate Title UI (`1` / Play Zero or `2` / Play Aria), and `MUS_Title_96BPM_Am_Main`.
- **Zero's Room 9 → Lumeris Academy (`/Game/Maps/L_Zero_Academy`):** Vaulted Room 9 sanctuary (oak planks, ashlar walls, crimson-gold tapestry, ceiling beams, recessed Gothic stained-glass window, Bo Staff) opening onto the 160m × 160m Academy courtyard, Rank Crystal Monument, flying-buttress stained-glass spires, double-helix mana sky-strings, **3-Wave Escalating Rhythm Arena Trial**, **Academy Trial Shrine**, **3 Lore Pedestals**, and **8 Resonance Shards**.
- **Aria's Woodland Cabin → Crimson Forest (`/Game/Maps/L_Aria_Forest`):** Notched-log cabin (raised oak floor, woven crimson rug, hearth chimney with `NS_Campfire_Embers`, visible Weapon Rack with Crimson Swords & Amulet) opening onto the 600m × 600m golden-hour Crimson Forest valley with HISM botanical foliage & wildflowers, **3-Wave Escalating Rhythm Arena Trial**, **Forest Waystone Shrine**, **3 Lore Pedestals**, and **8 Resonance Shards**.

### 3. Rhythm Combat, Signature Abilities & 3-Wave Trials
- **Light Rhythm Strike (`LMB` / `F`):** `260 cm` forward cone strike graded on the beat (`PERFECT! +120` / `GOOD! +60`), forward lunge, `0.045s` hit-stop micro-freeze, camera punch, and `NS_Hit_Sparks`.
- **Heavy Crimson Cleave (`RMB` / `Q`):** Costs `25` Resonance (`2.0s` cooldown); `380 cm` radial shockwave (`60` damage), staggers telegraphing enemies, triggers `TriggerManaCancellationPulse()`, and spawns `NS_Cleave_Shockwave`.
- **Zero — `0.5s` Telegraph Sight & Mana-Cancellation Counter (`RMB` / `Q`):** `0.72x` focus dilation within `700 cm` when enemies telegraph; pressing `RMB` / `Q` within `460 cm` executes a `0`-cost **Mana-Cancellation Counter** (`95` dmg, `1.4s` stagger, `+250` Style, `SFX_Ability_CounterParry_01`).
- **Aria — Crimson Awakening (`R`):** At `≥ 60` Resonance (or auto at `100` in combat), swaps to `SM_Crimson_Sword_Awakened` with `1.5x` damage, `1.22x` speed, and continuous crimson `WeaponGlowLight`.
- **Rhythm Dash (`Left Ctrl` / `C`):** `0.22s` invulnerable lunge; dodging near a telegraphing enemy awards `PERFECT DODGE! (+150 Style)`.
- **3-Wave Escalating Rhythm Arena Trials:** Progressive waves culminating in Mini-Bosses (`Rift Warden` / `Crimson Grove Guardian`), culminating in the **Trial Victory Banner** (`TRIAL COMPLETE — STYLE RANK <X> · PERFECT HITS: <Y>%`) + `SFX_UI_VictoryFanfare_01`.

### 4. Persistent Save System, Lore Codex & Pause Menu
- **`CrimsonZeroSlot.sav` (`UCrimsonZeroSaveGame`):** Persists collected Resonance Shards, Best Style Ranks & High Scores per world, discovered **Lore Codex (`Lore 0/6..6/6`)**, and Audio/Graphics settings.
- **Lore Pedestals (`SM_Lore_Pedestal`):** 6 discoverable world lore entries (`E` to read in `SCrimsonLoreOverlayWidget` with `SFX_UI_LoreOpen_01`).
- **Pause & Settings Menu (`Esc` / `P`):** Slate `SCrimsonPauseMenuWidget` with Master/Music/SFX volume sliders, Graphics quality presets, Resume, Restart Trial, and Return to Title Screen.

### 5. Dual-AudioComponent Crossfades & Niagara VFX
- **`1.2s` Smooth Dual-AudioComponent Crossfades:** Seamless transitions across `96 BPM` (`MUS_Title_96BPM_Am_Main` / `MUS_Exploration_96BPM_Am_Base`), `104 BPM` (`MUS_Forest_104BPM_Em_Base`), `128 BPM` (`MUS_Combat_128BPM_Dm_Base`), and `140 BPM` (`MUS_Boss_140BPM_Fsm_Base`).
- **5 UE 5.8 Niagara Systems (`Content/VFX/`):** `NS_Campfire_Embers`, `NS_Academy_ManaMotes`, `NS_Forest_SunMotes`, `NS_Hit_Sparks`, and `NS_Cleave_Shockwave`.
