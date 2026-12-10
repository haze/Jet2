# Character stat buckets

This document summarizes how vanilla JSRF groups its 24 playable characters into stat buckets, lists the unused physics levers already exposed in `character.ini`, proposes 9 new stat buckets for the 142 custom characters installed under `custom/characters/`, and outlines an optional engine follow-up to remove the remaining `base`-character dependencies.

## Vanilla JSRF stat buckets

Inspecting all 24 vanilla `.bin` files (`Media/Player/*.bin`, `PlayerStats` block at `0x000..0x1DF`) alongside the character select stat bars (`Media/Disp/map/Stage00.bin`, section 2, sub-entry 0 at `0xB0D0`) shows that vanilla JSRF varies only **9 gameplay fields** across the roster (aside from `voiceSeconds` and minor damage-table quirks on Pots and Jazz).

The 24 vanilla characters collapse into **12 discrete buckets** (11 if you merge Gouji and Akumu, which differ only by `maxStamina`):

| Bucket | Vanilla characters | `maxStamina` | `gStamina` | `maxCans` | `sprayDelay` | `skateAccel` | `uphillSpeedLoss` | `turnSpread` | `cornering` | `railSearchRadius` (Grind) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| All-Rounder | Beat, Corn, Zero Beat | 110 | 6.0 | 30 | 0.27 | 0.116 | 0.694 | 0.60 | 91 | 7.5 |
| Agile / Light | Gum, Rapid 99 | 90 | 4.5 | 30 | 0.27 | 0.130 | 0.880 | 0.80 | 109 | 7.5 |
| Glass Hyper-Agile | Love Shockers, Immortals | 70 | 3.0 | 30 | 0.27 | 0.139 | 1.065 | 0.95 | 127 | 7.5 |
| Heavy Bruiser | Combo, Poison Jam | 140 | 8.0 | 30 | 0.27 | 0.102 | 0.509 | 0.45 | 72 | 7.5 |
| Super-Heavy Tank | Gouji | 180 | 10.0 | 30 | 0.27 | 0.093 | 0.324 | 0.30 | 54 | 7.5 |
| Ultra-Heavy Tank | Akumu | 220 | 10.0 | 30 | 0.27 | 0.093 | 0.324 | 0.30 | 54 | 7.5 |
| Fast-Tag Rail Specialist | Rhyth, Yo-Yo, NT-3000 | 110 | 4.5 | 30 | 0.26 | 0.102 | 0.880 | 0.60 | 72 | 10.0 |
| Heavy Rail Specialist | Garam, Boogie, Doom Riders | 140 | 6.0 | 30 | 0.27 | 0.102 | 0.880 | 0.60 | 72 | 10.0 |
| Power Sprinter | Soda, Cube¹ | 140 | 6.0 | 25 | 0.27 | 0.130 | 0.509 | 0.45 | 72 | 6.0 |
| Tank Dragster | Noise Tank, Roboy | 180 | 6.0 | 20 | 0.27 | 0.139 | 0.324 | 0.30 | 54 | 4.5 |
| High-Cap Tagger | Clutch, Jazz² | 90 | 6.0 | 35 | 0.30 | 0.116 | 0.694 | 0.60 | 91 | 7.5 |
| Fast-Tag Glass Dog | Pots² | 90 | 4.5 | 30 | 0.26 | 0.116 | 0.694 | 0.60 | 91 | 6.0 |

1. Cube's menu stat bars display Noise Tank-like values (`bar_acceleration = 1.00`, `bar_cornering = 0.30`, `bar_grind = 0.28`), but `Cube.bin` matches `soda.bin` byte-for-byte.
2. Pots has custom damage multipliers (lower misc/fence/fire/fall/hard-landing/stage-fall damage, higher gun/explosion damage). Jazz takes `10` instead of `15` stage-fall damage.

### Untapped stats vanilla never varied

Every vanilla character shares identical values for the following `PlayerStats` fields. All 11 are already wired up for `character.ini` overrides in `host/characters.cpp` and `src/JSRF/Player/PlayerHelpers.cpp`:

| `character.ini` key | `PlayerStats` field | Vanilla constant (all 24 chars) | Gameplay effect |
|---|---|---|---|
| `flat_speed` | `move[m].flatSkateSpeed` | `1.620` (`move[0]`), `2.315` (`move[1]`) | Base flat-ground cruising speed |
| `max_speed` | `move[m].maxSkateSpeed` | `2.315` | Top unboosted skate speed |
| `boost_speed` | `move[m].boostSpeed` | `2.778` | Top speed while boosting or invincible |
| `cans_to_boost` | `cansToBoost` | `10` | Spray cans consumed per boost |
| `jump_distance` | `jumpDistance` | `20.0` | Jump arc vertical/forward distance |
| `jump_frames` | `jumpFrames` | `60` | Total frames of a jump arc (at 60 Hz) |
| `air_accel` | `airAccel` | `0.2315` | Midair forward acceleration |
| `air_brake` | `airBrake` | `0.0154` | Midair braking deceleration |
| `air_trick_speed` | `airTrickSpeed` | `0.0579` | Speed contribution from air tricks |
| `grind_multiplier` | `grindWallrideStartSpeedMultiplier` | `1.429` | Speed burst multiplier when landing on a rail or wallride |
| `turn_base` | `move[m].turnBase` | `0.10` | Minimum ground turn rate kept even at top speed |

Note that three vanilla-varying fields (`uphillSpeedLoss`, `turnSpread`, and `railSearchRadius`) are not yet exposed in `CustomCharStatOverrides`, so they are currently inherited from `base`.

## Current state of installed mods

Auditing `/home/hbooth/Games/Jet2/custom/characters/` found **142 installed custom characters**:

- **137** inherit `base = Gum` with no stat overrides and no custom `.bin`.
- **5** ship a `model.bin` (`bel` -> Rhyth, `piranha` -> Boogie, and `gumm`, `jellyfish-sister`, `miku` -> Gum), all with unmodified vanilla stats.

## Proposed new stat buckets

These 9 buckets use the untouched physics levers above so modded characters play differently from vanilla instead of duplicating Gum 137 times. All override numbers are tuned relative to Beat's baseline (`flat_speed = 1.62`, `max_speed = 2.315`, `boost_speed = 2.778`, `cans_to_boost = 10`, `jump_distance = 20.0`, `jump_frames = 60`, `grind_multiplier = 1.429`, `turn_base = 0.10`, `spray_delay = 0.27`).

| Bucket | Role | Recommended `base` | `character.ini` overrides | Assigned characters (142 total) |
|---|---|---|---|---|
| **1. Velocity Demon** (11) | Breaks vanilla's speed cap. Highest cruise, top, and boost speeds, wider turns at top speed, fragile stamina. | `Love Shockers` | `flat_speed=1.90`, `max_speed=2.65`, `boost_speed=3.15`, `accel=0.145`, `cans_to_boost=8`, `turn_base=0.08`, `max_stamina=80`, `graffiti_stamina=4.0` | `ace-shaggy-rogers`, `fumo-aya`, `funki-fumo-aya`, `killua`, `matikanetannhauser`, `pupsi-kagura`, `ryuko-matoi-senketsu-kisaragi-red`, `ryuko-matoi-senketsu-kisaragi-yellow`, `soifon`, `yoruichi-shihouin`, `zoefunk` |
| **2. Rail Rocket** (14) | Momentum-chain grinder. Strong rail/wallride entry burst, max rail snap (`10.0` via base), snappy air tricks. | `Rhyth` or `Garam` | `grind_multiplier=1.62`, `air_trick_speed=0.075`, `max_speed=2.45`, `boost_speed=2.95`, `cans_to_boost=8`, `max_stamina=115`, `spray_delay=0.25` | `aero-crazyapple`, `bel`, `fumo-youmu`, `funki-fumo-youmu`, `gura-street`, `ibuki-mioda`, `ringo`, `ryuko-matoi`, `ryuko-matoi-jacket`, `ryuko-matoi-senketsu`, `sameko-saba`, `trickybrc`, `ume`, `viso-akito` |
| **3. Aerial Acrobat** (13) | High verticality and midair control. Tall jumps, longer hangtime, crisp air acceleration and braking, fast air tricks. | `Gum` | `jump_distance=25.0`, `jump_frames=70`, `air_accel=0.31`, `air_brake=0.022`, `air_trick_speed=0.080`, `cornering=120`, `max_stamina=95` | `bloom`, `dreammareexe-homura-akemi`, `dreammareexe-madoka-kaname`, `fay-ju-fufu`, `gon`, `hinata`, `kyu-sugardust`, `mina-deadlock`, `mint-fantome`, `nui-harime`, `panty-anarchy`, `paula-funkified`, `stocking-anarchy` |
| **4. Boost Junkie** (14) | Can-burning chaos. Slower unboosted skate, but half-cost boosts, large can pouch, and explosive boost speed. | `Clutch` | `cans_to_boost=5`, `max_cans=45`, `flat_speed=1.45`, `boost_speed=3.10`, `accel=0.135`, `spray_delay=0.24`, `max_stamina=90`, `graffiti_stamina=4.5` | `fumo-cirno`, `funki-fumo-cirno`, `glorpimiku`, `himiko-toga`, `junko-enoshima`, `luiz1068-carti-high-tex-ver`, `miu-iruma`, `neru`, `patty`, `pupsi-tomotakino`, `pupsi-yukaritanizaki`, `riley`, `tetoris`, `yumeko-jabami` |
| **5. Graffiti Virtuoso** (14) | Speed-tagger and turf controller. Near-instant sprays, huge can capacity, high G-stamina, nimble turns. | `Beat` | `spray_delay=0.17`, `max_cans=50`, `graffiti_stamina=9.5`, `cans_to_boost=9`, `turn_base=0.13`, `cornering=105`, `max_stamina=105` | `angie-yonaga`, `celeste-snow-miku`, `gumm`, `jeff-funkified`, `jellyfish-sister`, `kyoka-jiro`, `miku`, `pupparuni`, `pupparuni-no-voice`, `pupsi-chiyomihama`, `pupsi-hatsune-miku-crossworlds`, `pupsi-kaorin`, `ribbon-girl-miku-1-1-mocha`, `tsumugi-shirogane` |
| **6. Technical Carve** (14) | Pinpoint street handling. Carves tight even at top speed (`turn_base` 1.6x vanilla) with strong air braking for exact landings. | `Gum` or `Beat` | `turn_base=0.16`, `cornering=130`, `air_brake=0.030`, `air_accel=0.28`, `accel=0.132`, `jump_distance=21.5`, `jump_frames=56`, `max_stamina=110` | `ame`, `boomhauer`, `frankie`, `huey`, `kisuke-urahara`, `komaru-naegi`, `kurapika`, `liz`, `ness-funkified`, `pegasus`, `poo-funkified`, `pupsi-chihiro`, `pupsi-nyamo-minamokurosawa`, `pupsi-yomi-koyomimizuhara` |
| **7. Juggernaut** (12) | Freight-train bruiser. Huge stamina and uphill retention (via base), short heavy hops, slow start, high ramming boost. | `Noise Tank` or `Akumu` | `max_stamina=240`, `graffiti_stamina=11.0`, `flat_speed=1.55`, `max_speed=2.45`, `boost_speed=3.05`, `jump_distance=17.5`, `jump_frames=52`, `cans_to_boost=12`, `max_cans=25` | `chunli`, `deadlock`, `heavy-weapons-guy`, `leorio`, `piranha`, `pupsi-sakaki`, `tifa-lockhart-funkified`, `viso-rudofunkified`, `jasper`, `king`, `rald`, `waniyama` |
| **8. Floaty Chill** (13) | Low-gravity cruise. Very long floaty jump arcs with low air brake, relaxed ground speed, strong rail carry, high G-stamina. | `Boogie` | `jump_distance=23.5`, `jump_frames=82`, `air_brake=0.008`, `air_accel=0.20`, `flat_speed=1.48`, `grind_multiplier=1.55`, `graffiti_stamina=9.0`, `max_stamina=130` | `bucket-fumo-yuykou`, `fumo-yuyokou`, `matikanetannhauser-casual`, `pupsi-osaka-ayumukasuga`, `ryuko-matoi-bikini`, `ryuko-matoi-pj-s`, `angela`, `brownie`, `flora`, `luna`, `milky`, `sango`, `tata` |
| **9. Pocket Rocket** (37) | Tuned for tiny/chibi models (`scale 0.71–0.88`). Fastest rocket speed and instant acceleration, snappy short-hop bounces, hair-trigger turns, low HP, fast sprays. | `Love Shockers` or `Pots` | `max_stamina=65`, `graffiti_stamina=3.5`, `flat_speed=2.10`, `max_speed=2.95`, `boost_speed=3.55`, `accel=0.21`, `grind_multiplier=1.55`, `turn_base=0.18`, `cornering=140`, `jump_distance=22.0`, `jump_frames=48`, `spray_delay=0.21`, `cans_to_boost=6`, `max_cans=35` | `ace-konata-izumi-chibi`, `bytezbich-notachihuahua`, `bytezbich-notfuwawa`, `fumo-bel`, `fumo-mew`, `konata`, `matikanetannhauser-chibi`, `police`, `alex`, `amelie`, `azurite`, `charotte`, `chite`, `dian`, `diana`, `dianred`, `funky-labra`, `garnet`, `io`, `kaya`, `kohaku`, `kris`, `labra`, `lapis`, `nephrite`, `nyx`, `peridot`, `prase`, `red-sapphie`, `rosa`, `ruby`, `ryl`, `sapphie`, `titana`, `topaz`, `tour`, `yuku` |

## Optional engine follow-up

Right now, stat buckets still depend on `base` for three vanilla-varying fields in `PlayerMoveStats` that `CustomCharStatOverrides` does not expose yet:

| Proposed `character.ini` key | `PlayerMoveStats` field | `PlayerStats` offset (`move[0]` / `move[1]`) | Vanilla range | Gameplay effect |
|---|---|---|---|---|
| `uphill_loss` | `uphillSpeedLoss` | `0x0C4` / `0x15C` | `0.324`–`1.065` | Speed lost when skating uphill (lower climbs hills better) |
| `turn_spread` | `turnSpread` | `0x108` / `0x1A0` | `0.30`–`0.95` | Extra low-speed turning sharpness added on top of `turnBase` |
| `rail_search_radius` | `railSearchRadius` | `0x13C` / `0x1D4` | `4.5`–`10.0` | Snap radius for catching rails and wallrides (the actual vanilla Grind stat) |

To make custom stat buckets completely independent of `base`:

1. Add `CUSTOM_STAT_UPHILL_LOSS`, `CUSTOM_STAT_TURN_SPREAD`, and `CUSTOM_STAT_RAIL_RADIUS` bits plus three `float` fields to `CustomStatBit` and `CustomCharStatOverrides` in both `host/characters.h` and `src/JSRF/Core/CustomCharacters.hpp` (keeping both headers identical).
2. Parse `uphill_loss`, `turn_spread`, and `rail_search_radius` in `LoadCharacterIni` in `host/characters.cpp`.
3. Apply them across `s->move[0]` and `s->move[1]` inside `ApplyCustomCharStats` in `src/JSRF/Player/PlayerHelpers.cpp`.
4. Note one subtlety in `ApplyCustomCharStats`: in vanilla `.bin` files, `move[1]` (the invincible/boosted movement block) has higher `flatSkateSpeed` (`2.315`), `skateAccel` (`0.2315`), and `cornering` (`109`) than `move[0]`. Currently `ApplyCustomCharStats` overwrites both `move[0]` and `move[1]` with the same override value; for `uphill_loss` and `turn_spread` (and optionally `accel`/`flat_speed`), consider applying to `move[0]` only or preserving the `move[1]` bonus so invincibility power-ups still feel faster than normal skating.
5. Document the new keys in `docs/modding-characters.md`.
