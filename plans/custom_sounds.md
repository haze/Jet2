# Importing voice and SFX clips from BRC CrewBoom mods

This plan covers extracting character voice clips from Bomb Rush Cyberfunk CrewBoom (`.cbb`) mods in `tools/cbb2jsrf.py` and fixing the engine-side custom sound bank bug so Jet2 loads and unloads custom `sounds.dat` files safely.

## 1. Fix the custom sound bank ID bounds bug in Jet2

Loading any custom `sounds.dat` currently overflows `CTrtSoundXbox::voices[400]` and fails to release on unload because `CUSTOM_CHAR_SOUND_BANK_MIN` is set to `1000` (`host/characters.h:14`, `src/JSRF/Core/CustomCharacters.hpp:17`):

- `CTrtSoundXbox::voices[400]` (`CTrtSoundXbox.hpp:39`) is indexed directly by `bankId` in `CTrtSoundXbox::DescribeBank` (`SoundBankPlay.cpp:187`), `CTrtSoundXbox::ReleaseWavInfo` (`TrtSoundXbox.cpp:551-555`), and `CTrtSoundXbox::~CTrtSoundXbox` (`SoundBankPlay.cpp:90`).
- `ReleaseWavInfo(UINT id)` (`SoundBankPlay.cpp:13`) rejects `id >= 400`.

Fix:

- Either grow `CTrtSoundXbox::voices` and update the `< 400` bounds in `SoundBankPlay.cpp` (preserving `CUSTOM_CHAR_SOUND_BANK_MIN >= 100` so `DescribeBank` stays on the `loopEnds[j] > 0` branch instead of auto-looping slot 15), or remap `CUSTOM_CHAR_SOUND_BANK_MIN` to a safe unused range below `400` if `CUSTOM_CHAR_MAX` fits. Growing `voices` / updating the cap avoids collisions with event sound banks (`100 + eventId` in `EventFiles.cpp:1152`) and supports all `CUSTOM_CHAR_MAX` (232) characters.
- `CSoundSystem::CreateManager` (`CSoundSystem.cpp:746`) dynamically resizes `this->managers` and needs no changes.

## 2. Extract and normalize BRC `AudioClip` assets in `tools/cbb2jsrf.py`

Inspection of 38 CrewBoom `.cbb` mod zips in `~/Downloads/` shows:

- Every CrewBoom `CharacterDefinition` `MonoBehaviour` exposes seven `PPtr<AudioClip>` arrays: `VoiceJump`, `VoiceCombo`, `VoiceBoostTrick`, `VoiceTalk`, `VoiceGetHit`, `VoiceDie`, and `VoiceDieFall`.
- All clips are Unity FSB5 Vorbis (`m_CompressionFormat == 1`, 1 or 2 channels, 22.05–48 kHz). `UnityPy`'s `AudioClip.samples` decodes them directly to RIFF WAV bytes with no extra Python dependencies.

Extraction pipeline in `tools/cbb2jsrf.py`:

1. Find the `CharacterDefinition` `MonoBehaviour` via `read_typetree()` and build a `path_id -> AudioClip` lookup table.
2. Resolve each of the seven `Voice*` arrays to decoded WAV bytes. If all seven are empty, skip writing `sounds.dat` so Jet2 falls back to the `base` character's voice bank.
3. Convert each selected WAV to **22050 Hz, 16-bit mono PCM**:
   - Downmix stereo to mono so DirectSound 3D spatialization works properly.
   - Resample to 22050 Hz.
   - Optionally trim leading/trailing silence and peak-normalize so levels match vanilla `pv_*.dat` banks.
4. Emit a minimal canonical RIFF WAVE header (`fmt ` chunk size = `16`, `wFormatTag = 1` PCM, `data` chunk immediately following with no `LIST` or `fact` chunks). This satisfies `WavInfo::WavInfo`'s fixed-offset parser (`src/JSRF/Sound/TrtSoundXbox.cpp:114-122`). Both `CSoundBuffer` and `host/sound.cpp` play 16-bit PCM natively (vanilla `pv_gum.dat` slot 15 is already 22050 Hz 16-bit mono PCM), so Xbox ADPCM encoding is not required.

## 3. Map BRC voice categories to JSRF's 26 voice slots

Every vanilla `pv_*.dat` is a 26-entry `NORM` `FileSection` (already produced by `pack_file_section` in `tools/cbb2jsrf.py`). Map the seven BRC categories to JSRF's slots based on `src/JSRF/Sound/PlayerSounds.cpp`, `PlayerDamage.cpp`, and `CharacterSoundTables.cpp`:

| JSRF slots | JSRF usage | BRC source (with fallbacks) |
|---|---|---|
| `1, 2, 3` | `playShortVoice` (jump, grind/air trick, spray) | `VoiceJump` -> `VoiceCombo` -> `VoiceBoostTrick` |
| `4, 5, 6` | `playLongVoice` / `playLongVoice3` (big trick, halfpipe, tag finish) | `VoiceCombo`, `VoiceBoostTrick` -> `VoiceJump` |
| `7` | `PlayShoutVoice_MAYBE` (bump, tag complete, knockback) | `VoiceBoostTrick` -> `VoiceCombo` -> `VoiceGetHit` |
| `8` | `PlayAnimationVoice` | `VoiceCombo` -> `VoiceTalk` |
| `9` | `PlaySelectVoice` (character select / start) | `VoiceTalk` -> `VoiceBoostTrick` -> `VoiceCombo` |
| `11` | `PlayDefeatVoice` (KO / lose) | `VoiceDie` -> `VoiceDieFall` -> `VoiceGetHit` |
| `12` | `PlayThrowVoice` (ball throw / bump) | `VoiceJump` -> `VoiceBoostTrick` |
| `14, 18, 19, 20, 21` | `PlayReactionVoice0..3` (hit reactions) | `VoiceGetHit` -> `VoiceDie` |
| `22` | `PlayReactionVoice4` (heavy hit / fall) | `VoiceDieFall` -> `VoiceGetHit` -> `VoiceDie` |
| `24, 25` | `CharacterSoundIndex` / `Second` (radio transmissions) | `VoiceTalk` -> `VoiceCombo` |
| `0, 10, 13, 15, 16, 17, 23` | Cutscene / unused `PlayPlayerCue` slots | `VoiceTalk` / `VoiceCombo` (or copy from `--base-sounds`, else short silent WAV) |

When a BRC category contains many clips (some packs contain 400+ clips per character), select deterministically: prefer clips in JSRF's typical duration range (0.2s–1.8s) and spread selections across the pool to avoid duplicates across adjacent slots.

## 4. Wire into `tools/cbb2jsrf.py` and verify

1. Add `--no-sounds` (sounds extracted by default when clips exist) and optional `--base-sounds <pv_base.dat>` flags to `tools/cbb2jsrf.py`.
2. Write `sounds.dat` into the output character folder. `host/characters.cpp:306` already auto-discovers `sounds.dat` without any `character.ini` changes.
3. Verification:
   - Rebuild with `python3 build.py --mod-characters` after fixing the `voices[400]` / `CUSTOM_CHAR_SOUND_BANK_MIN` bug.
   - Convert a mod with audio (e.g., `bloom_c314b.zip`, `angie_yonaga.zip`, or `celeste_funkified-snow-miku.zip`) and one without audio (e.g., `boomhauer.zip`) to verify both custom playback and base-character fallback.
   - Launch `jsrf.exe --freeroam` unmuted, select the custom character (slot 9), jump/trick/grind (slots 1–6), bump and take damage (slots 7, 14, 18–22), and switch characters repeatedly to confirm `ReleaseWavInfo` unloads the custom sound bank cleanly without crashes or leaks.
