#!/usr/bin/env python3
"""Applies the 9 custom stat buckets from docs/character-stat-buckets.md to custom/characters/*/character.ini.

Preserves existing identity/visual keys (name, base, outfit_name, trail_color, scale, y_offset,
asset paths) and writes each bucket's gameplay overrides (including uphill_loss, turn_spread,
and rail_search_radius so stat buckets are independent of `base`) plus calibrated carousel stat bars.

Usage:
    python3 tools/apply_stat_buckets.py [--chars-dir ~/Games/Jet2/custom/characters] [--update-base]
"""
import argparse
from pathlib import Path

BUCKETS = {
    'velocity-demon': {
        'label': 'Velocity Demon',
        'base': 'Love Shockers',
        'stats': {
            'flat_speed': '1.90',
            'max_speed': '2.65',
            'boost_speed': '3.15',
            'accel': '0.145',
            'cans_to_boost': '8',
            'turn_base': '0.08',
            'turn_spread': '0.95',
            'uphill_loss': '1.065',
            'rail_search_radius': '7.5',
            'max_stamina': '80',
            'graffiti_stamina': '4.0',
        },
        'bars': {
            'bar_stamina': '0.36',
            'bar_gstamina': '0.40',
            'bar_spray': '0.67',
            'bar_graffiti': '0.65',
            'bar_acceleration': '1.00',
            'bar_cornering': '0.82',
            'bar_grind': '0.70',
        },
        'chars': [
            'ace-shaggy-rogers', 'fumo-aya', 'funki-fumo-aya', 'killua',
            'matikanetannhauser', 'pupsi-kagura',
            'ryuko-matoi-senketsu-kisaragi-red', 'ryuko-matoi-senketsu-kisaragi-yellow',
            'soifon', 'yoruichi-shihouin', 'zoefunk',
        ],
    },
    'rail-rocket': {
        'label': 'Rail Rocket',
        'base': 'Rhyth',
        'stats': {
            'grind_multiplier': '1.62',
            'rail_search_radius': '10.0',
            'air_trick_speed': '0.075',
            'max_speed': '2.45',
            'boost_speed': '2.95',
            'cans_to_boost': '8',
            'uphill_loss': '0.880',
            'turn_spread': '0.60',
            'max_stamina': '115',
            'spray_delay': '0.25',
        },
        'bars': {
            'bar_stamina': '0.52',
            'bar_gstamina': '0.50',
            'bar_spray': '0.67',
            'bar_graffiti': '0.74',
            'bar_acceleration': '0.78',
            'bar_cornering': '0.65',
            'bar_grind': '1.00',
        },
        'chars': [
            'aero-crazyapple', 'bel', 'fumo-youmu', 'funki-fumo-youmu',
            'gura-street', 'ibuki-mioda', 'ringo', 'ryuko-matoi',
            'ryuko-matoi-jacket', 'ryuko-matoi-senketsu', 'sameko-saba',
            'trickybrc', 'ume', 'viso-akito',
        ],
    },
    'aerial-acrobat': {
        'label': 'Aerial Acrobat',
        'base': 'Gum',
        'stats': {
            'jump_distance': '25.0',
            'jump_frames': '70',
            'air_accel': '0.31',
            'air_brake': '0.022',
            'air_trick_speed': '0.080',
            'cornering': '120',
            'turn_spread': '0.80',
            'uphill_loss': '0.880',
            'rail_search_radius': '7.5',
            'max_stamina': '95',
        },
        'bars': {
            'bar_stamina': '0.43',
            'bar_gstamina': '0.45',
            'bar_spray': '0.67',
            'bar_graffiti': '0.65',
            'bar_acceleration': '0.82',
            'bar_cornering': '0.90',
            'bar_grind': '0.78',
        },
        'chars': [
            'bloom', 'dreammareexe-homura-akemi', 'dreammareexe-madoka-kaname',
            'fay-ju-fufu', 'gon', 'hinata', 'kyu-sugardust', 'mina-deadlock',
            'mint-fantome', 'nui-harime', 'panty-anarchy', 'paula-funkified',
            'stocking-anarchy',
        ],
    },
    'boost-junkie': {
        'label': 'Boost Junkie',
        'base': 'Clutch',
        'stats': {
            'cans_to_boost': '5',
            'max_cans': '45',
            'flat_speed': '1.45',
            'boost_speed': '3.10',
            'accel': '0.135',
            'spray_delay': '0.24',
            'uphill_loss': '0.694',
            'turn_spread': '0.60',
            'rail_search_radius': '7.5',
            'max_stamina': '90',
            'graffiti_stamina': '4.5',
        },
        'bars': {
            'bar_stamina': '0.41',
            'bar_gstamina': '0.45',
            'bar_spray': '0.95',
            'bar_graffiti': '0.78',
            'bar_acceleration': '0.92',
            'bar_cornering': '0.68',
            'bar_grind': '0.70',
        },
        'chars': [
            'fumo-cirno', 'funki-fumo-cirno', 'glorpimiku', 'himiko-toga',
            'junko-enoshima', 'luiz1068-carti-high-tex-ver', 'miu-iruma',
            'neru', 'patty', 'pupsi-tomotakino', 'pupsi-yukaritanizaki',
            'riley', 'tetoris', 'yumeko-jabami',
        ],
    },
    'graffiti-virtuoso': {
        'label': 'Graffiti Virtuoso',
        'base': 'Beat',
        'stats': {
            'spray_delay': '0.17',
            'max_cans': '50',
            'graffiti_stamina': '9.5',
            'cans_to_boost': '9',
            'turn_base': '0.13',
            'turn_spread': '0.60',
            'uphill_loss': '0.694',
            'rail_search_radius': '7.5',
            'cornering': '105',
            'max_stamina': '105',
        },
        'bars': {
            'bar_stamina': '0.48',
            'bar_gstamina': '0.95',
            'bar_spray': '1.00',
            'bar_graffiti': '1.00',
            'bar_acceleration': '0.68',
            'bar_cornering': '0.82',
            'bar_grind': '0.70',
        },
        'chars': [
            'angie-yonaga', 'celeste-snow-miku', 'gumm', 'jeff-funkified',
            'jellyfish-sister', 'kyoka-jiro', 'miku', 'pupparuni',
            'pupparuni-no-voice', 'pupsi-chiyomihama',
            'pupsi-hatsune-miku-crossworlds', 'pupsi-kaorin',
            'ribbon-girl-miku-1-1-mocha', 'tsumugi-shirogane',
        ],
    },
    'technical-carve': {
        'label': 'Technical Carve',
        'base': 'Gum',
        'stats': {
            'turn_base': '0.16',
            'turn_spread': '0.80',
            'cornering': '130',
            'air_brake': '0.030',
            'air_accel': '0.28',
            'accel': '0.132',
            'uphill_loss': '0.694',
            'rail_search_radius': '7.5',
            'jump_distance': '21.5',
            'jump_frames': '56',
            'max_stamina': '110',
        },
        'bars': {
            'bar_stamina': '0.50',
            'bar_gstamina': '0.55',
            'bar_spray': '0.67',
            'bar_graffiti': '0.65',
            'bar_acceleration': '0.80',
            'bar_cornering': '1.00',
            'bar_grind': '0.72',
        },
        'chars': [
            'ame', 'boomhauer', 'frankie', 'huey', 'kisuke-urahara',
            'komaru-naegi', 'kurapika', 'liz', 'ness-funkified', 'pegasus',
            'poo-funkified', 'pupsi-chihiro', 'pupsi-nyamo-minamokurosawa',
            'pupsi-yomi-koyomimizuhara',
        ],
    },
    'juggernaut': {
        'label': 'Juggernaut',
        'base': 'Noise Tank',
        'stats': {
            'max_stamina': '240',
            'graffiti_stamina': '11.0',
            'flat_speed': '1.55',
            'max_speed': '2.45',
            'boost_speed': '3.05',
            'accel': '0.102',
            'uphill_loss': '0.324',
            'turn_spread': '0.30',
            'cornering': '60',
            'rail_search_radius': '6.0',
            'jump_distance': '17.5',
            'jump_frames': '52',
            'cans_to_boost': '12',
            'max_cans': '25',
        },
        'bars': {
            'bar_stamina': '1.00',
            'bar_gstamina': '1.00',
            'bar_spray': '0.55',
            'bar_graffiti': '0.60',
            'bar_acceleration': '0.50',
            'bar_cornering': '0.35',
            'bar_grind': '0.55',
        },
        'chars': [
            'chunli', 'deadlock', 'heavy-weapons-guy', 'leorio', 'piranha',
            'pupsi-sakaki', 'tifa-lockhart-funkified', 'viso-rudofunkified',
            'jasper', 'king', 'rald', 'waniyama',
        ],
    },
    'floaty-chill': {
        'label': 'Floaty Chill',
        'base': 'Boogie',
        'stats': {
            'jump_distance': '23.5',
            'jump_frames': '82',
            'air_brake': '0.008',
            'air_accel': '0.20',
            'flat_speed': '1.48',
            'grind_multiplier': '1.55',
            'rail_search_radius': '10.0',
            'uphill_loss': '0.880',
            'turn_spread': '0.60',
            'graffiti_stamina': '9.0',
            'max_stamina': '130',
        },
        'bars': {
            'bar_stamina': '0.60',
            'bar_gstamina': '0.90',
            'bar_spray': '0.67',
            'bar_graffiti': '0.65',
            'bar_acceleration': '0.55',
            'bar_cornering': '0.65',
            'bar_grind': '0.92',
        },
        'chars': [
            'bucket-fumo-yuykou', 'fumo-yuyokou', 'matikanetannhauser-casual',
            'pupsi-osaka-ayumukasuga', 'ryuko-matoi-bikini', 'ryuko-matoi-pj-s',
            'angela', 'brownie', 'flora', 'luna', 'milky', 'sango', 'tata',
        ],
    },
    'pocket-rocket': {
        'label': 'Pocket Rocket',
        'base': 'Love Shockers',
        'stats': {
            'max_stamina': '65',
            'graffiti_stamina': '3.5',
            'flat_speed': '2.10',
            'max_speed': '2.95',
            'boost_speed': '3.55',
            'accel': '0.21',
            'grind_multiplier': '1.55',
            'turn_base': '0.18',
            'turn_spread': '0.95',
            'uphill_loss': '1.065',
            'cornering': '140',
            'rail_search_radius': '6.5',
            'jump_distance': '22.0',
            'jump_frames': '48',
            'spray_delay': '0.21',
            'cans_to_boost': '6',
            'max_cans': '35',
        },
        'bars': {
            'bar_stamina': '0.30',
            'bar_gstamina': '0.35',
            'bar_spray': '0.78',
            'bar_graffiti': '0.88',
            'bar_acceleration': '1.00',
            'bar_cornering': '1.00',
            'bar_grind': '0.80',
        },
        'chars': [
            'ace-konata-izumi-chibi', 'bytezbich-notachihuahua',
            'bytezbich-notfuwawa', 'fumo-bel', 'fumo-mew', 'konata',
            'matikanetannhauser-chibi', 'police', 'alex', 'amelie', 'azurite',
            'charotte', 'chite', 'dian', 'diana', 'dianred', 'funky-labra',
            'garnet', 'io', 'kaya', 'kohaku', 'kris', 'labra', 'lapis',
            'nephrite', 'nyx', 'peridot', 'prase', 'red-sapphie', 'rosa',
            'ruby', 'ryl', 'sapphie', 'titana', 'topaz', 'tour', 'yuku',
        ],
    },
}

MANAGED_KEYS = {
    'bucket', 'stat_bucket', 'class',
    'bar_stamina', 'bar_gstamina', 'bar_g_stamina', 'bar_spray', 'bar_graffiti',
    'bar_acceleration', 'bar_accel', 'bar_cornering', 'bar_grind',
    'max_stamina', 'max_cans', 'cans_to_boost', 'spray_delay', 'graffiti_stamina',
    'g_stamina', 'jump_distance', 'jump_frames', 'air_accel', 'air_brake',
    'air_trick_speed', 'max_speed', 'flat_speed', 'boost_speed', 'accel',
    'acceleration', 'cornering', 'turn_base', 'turn_spread', 'uphill_loss',
    'uphill_speed_loss', 'rail_search_radius', 'rail_radius', 'grind_multiplier',
}


def apply_bucket(ini_path: Path, bucket: dict, update_base: bool = False):
    kept = []
    for raw in ini_path.read_text().splitlines():
        s = raw.strip()
        if not s or s.startswith('#') or s.startswith(';'):
            continue
        if '=' not in s:
            kept.append(raw)
            continue
        k, v = s.split('=', 1)
        kl = k.strip().lower()
        if kl in MANAGED_KEYS:
            continue
        if kl == 'base' and update_base:
            kept.append(f'base = {bucket["base"]}')
            continue
        kept.append(f'{k.strip()} = {v.strip()}')

    out = list(kept)
    out.append(f'bucket = {bucket["label"]}')
    for k, v in bucket['bars'].items():
        out.append(f'{k} = {v}')
    for k, v in bucket['stats'].items():
        out.append(f'{k} = {v}')
    ini_path.write_text('\n'.join(out) + '\n')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--chars-dir', type=Path, default=Path.home() / 'Games/Jet2/custom/characters')
    ap.add_argument('--update-base', action='store_true', help='Also set base= to each bucket default')
    args = ap.parse_args()

    char_to_bucket = {}
    for bkey, bdef in BUCKETS.items():
        for slug in bdef['chars']:
            char_to_bucket[slug] = (bkey, bdef)

    applied = 0
    missing = []
    unassigned = []
    for d in sorted(args.chars_dir.iterdir()):
        ini = d / 'character.ini'
        if not d.is_dir() or not ini.exists():
            continue
        entry = char_to_bucket.get(d.name)
        if not entry:
            unassigned.append(d.name)
            continue
        apply_bucket(ini, entry[1], update_base=args.update_base)
        applied += 1

    for slug in sorted(char_to_bucket):
        if not (args.chars_dir / slug / 'character.ini').exists():
            missing.append(slug)

    print(f'Applied stat buckets to {applied} characters ({len(missing)} missing, {len(unassigned)} unassigned)')
    if missing:
        print('  missing:', missing)
    if unassigned:
        print('  unassigned:', unassigned)


if __name__ == '__main__':
    main()
