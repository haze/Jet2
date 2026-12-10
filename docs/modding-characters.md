# Adding custom characters

Jet2 supports additive custom characters without replacing any of the 24 vanilla characters. Each custom character gets its own ID (`24` through `255`), is automatically unlocked, and appears in the Garage character select carousel alongside the vanilla roster with its own 3D preview, name, portrait, icon, stats, animations, and voice bank.

## Folder layout

Create a folder under `custom/characters/` beside `jsrf.exe` containing a `character.ini` and any custom asset files:

```
custom/
  characters/
    shadow-beat/
      character.ini
      model.dat
      model.bin
      sounds.dat
      icon.dat
      portrait.png
```

Folders are loaded in alphabetical order. Any asset or stat you omit falls back to the character's `base` vanilla character (`Beat` by default).

If you use the conventional filenames below inside the character folder, you do not need to list them in `character.ini`:

| File | Purpose |
|---|---|
| `model.dat` | 3D model and textures (same format as `Media/Player/<name>.dat`) |
| `model.bin` | Character-specific animations and `PlayerStats` (same format as `Media/Player/<name>.bin`) |
| `shared_anims.bin` | Optional custom shared animation pack (replaces `<size>.bin` for this character) |
| `sounds.dat` | Optional custom voice/SFX bank (same format as `Media/Sounds/se_p_*.dat`) |
| `icon.dat` | Optional HUD icon (`Media/Disp/charicon/charNN.dat` format) |
| `icon.png` | Optional PNG HUD icon (used when `icon.dat` is not provided) |
| `portrait.png` | Optional PNG portrait for the character select carousel (falls back to `icon.png`, then the base character's portrait) |

## Converting a GameBanana replacement mod

Existing JSRF character mods usually replace a vanilla character's `<Name>.dat` and `<Name>.bin` (for example `Beat.dat` and `Beat.bin`). To load one as an additional character instead:

1. Create `custom/characters/<mod-name>/`.
2. Copy the mod's `.dat` as `model.dat` and `.bin` as `model.bin` (and any custom voice `.dat` as `sounds.dat` or icon `.dat` as `icon.dat`).
3. Create `character.ini`:
   ```ini
   name = Shadow Beat
   base = Beat
   ```

## `character.ini` reference

Lines starting with `#` or `;` are comments. Keys are case-insensitive.

### Identity and assets

- `name`: Display name shown in the carousel, HUD, and results screens (defaults to the folder name).
- `bucket` (or `stat_bucket`, `class`): Optional archetype/stat-bucket label displayed above the stat bars in character select (e.g. `Velocity Demon`, `Boost Junkie`).
- `base`: Vanilla character name or ID (`0`–`23`, e.g. `Beat`, `Gum`, `Corn`, `Yo-Yo`, `ZeroBeat`). Used as the fallback for omitted assets/stats and as the fallback character shown to other players online who do not have the mod.
- `size`: Shared animation size class: `SSizeCom` (`0`), `NSizeCom` (`1`), `LSizeCom` (`2`), `FSizeCom` (`3`), `GSizeCom` (`4`), or `PSizeCom` (`5`). Defaults to `base`'s size class.
- `model` (or `dat`): Path to the model `.dat` relative to the character folder.
- `bin` (or `anims`): Path to the character `.bin` relative to the character folder.
- `shared_anims`: Path to a custom shared animations `.bin` relative to the character folder.
- `sounds` (or `voice`): Either a relative path to a custom `.dat` sound bank, or a vanilla character name/ID to reuse their voice bank.
- `icon`: Relative path to a `.dat` charicon file or a `.png` HUD icon.
- `portrait`: Relative path to a `.png` carousel portrait.
- `scale`: Uniform visual render scale from the floor up (`0.25` to `3.0`, default `1.0`).
- `y_offset`: Vertical model grounding offset (`-10.0` to `10.0`, default `0.0`).
- `trail_color`: Skate ribbon trail tint as `#RRGGBB` (also supported per outfit in `outfit.ini`).
- `outfit_name`: Display label for outfit 0 when `outfits/*/` subfolders are present.

### Character select stat bars

Values are `0.0` to `1.0` (or `0` to `100` percentages). Omitted bars inherit from `base`.

- `bar_stamina`
- `bar_gstamina`
- `bar_spray`
- `bar_graffiti`
- `bar_acceleration`
- `bar_cornering`
- `bar_grind`

### Gameplay stat overrides

Applied on top of the `PlayerStats` block loaded from the character's `.bin`. All keys are optional:

- `max_stamina` (int)
- `max_cans` (int)
- `cans_to_boost` (int)
- `spray_delay` (float)
- `graffiti_stamina` (float)
- `jump_distance` (float)
- `jump_frames` (int)
- `air_accel` (float)
- `air_brake` (float)
- `air_trick_speed` (float)
- `max_speed` (float)
- `flat_speed` (float)
- `boost_speed` (float)
- `accel` (float)
- `cornering` (int)
- `turn_base` (float)
- `turn_spread` (float)
- `uphill_loss` (float)
- `rail_search_radius` (float)
- `grind_multiplier` (float)

## Building with custom character support

Custom character modding is behind the `JET2_MOD_CHARACTERS` compile-time flag (off by default). Enable it when building:

```sh
python3 build.py --mod-characters
```

## Quick-testing a character

Launch straight into offline free-roam character select (chapter 9, mission 97) with all vanilla and custom characters, stages, and graffiti unlocked:

```sh
jsrf.exe --freeroam          # Garage (mission 0)
jsrf.exe --freeroam 20       # Shibuya Terminal (mission 20)
JSRF_START=freeroam jsrf.exe # equivalent via environment variable
```

Or boot straight into a specific stage as a custom character using `JSRF_START` with either its numeric ID (`24+`) or its name/folder name:

```sh
JSRF_START="1,0,Shadow Beat" jsrf.exe
```
