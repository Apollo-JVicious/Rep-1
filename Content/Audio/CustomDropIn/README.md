# Custom Audio Drop-In Guide

Drop your own `.wav` or `.mp3` music/SFX files here, then convert and route them into the UE 5.8 pipeline without breaking Git LFS limits (`max_repo_wav_mb: 35` MB).

## 1. Convert to UE 5.8 Standard Format (48 kHz, 16-bit Stereo PCM)
```powershell
ffmpeg -y -i "Content/Audio/CustomDropIn/MyTrack.mp3" -ar 48000 -ac 2 -sample_fmt s16 "Content/Audio/Music/Combat/MUS_Combat_128BPM_Dm_Base.wav"
```
- **Music naming:** `MUS_<State>_<BPM>BPM_<Key>_<StemRole>.wav` (`Title`, `Exploration`, `Tension`, `Forest`, `Combat`, `Boss`, `Stingers`)
- **SFX naming:** `SFX_<Category>_<Action>_<Var>.wav` (`Combat`, `Abilities`, `UI`, `Environment`, `Foley`)
- Keep uncompressed 24-bit/96kHz masters in `AudioMasters_Local/` (gitignored).

## 2. Validate & Import into UE 5.8
```powershell
py Tools/flow_music_sync.py --validate-only
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\CrimsonZero.uproject" -ExecutePythonScript="$PWD\Tools\import_local_music.py" -unattended -nop4
```
