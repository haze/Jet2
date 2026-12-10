#!/usr/bin/env python3
"""Parallel visual test harness for Jet2 custom characters.

Spawns each named character silently in isolated per-worker sandboxes in the Garage
(JSRF_BACKGROUND=1, JSRF_MUTE=1), captures a standing 3/4 front shot and a midair
jump/trick shot, crops around the skater, and stitches a labeled contact sheet PNG.

Usage:
    uv run --python 3.12 --with pillow tools/inspect_chars.py \
        --out /tmp/char_audit.png -j 6 zoefunk neru ryuko-matoi mint-fantome
"""
import argparse
import os
import subprocess
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from PIL import Image, ImageDraw


def find_wine():
    proton = Path.home() / '.local/share/Steam/steamapps/common/Proton - Experimental/files/bin/wine'
    if proton.exists():
        return str(proton), str(Path.home() / '.local/share/Steam/steamapps/compatdata/2212436288/pfx')
    return 'wine', os.environ.get('WINEPREFIX', '')


def resolve_x11_env() -> dict[str, str]:
    out = {}
    disp = os.environ.get('DISPLAY', '')
    xauth = os.environ.get('XAUTHORITY', '')
    if not disp or not xauth or not Path(xauth).is_file():
        try:
            r = subprocess.run(['systemctl', '--user', 'show-environment'], capture_output=True, text=True, timeout=3)
            for line in r.stdout.splitlines():
                if line.startswith('DISPLAY=') and not disp:
                    disp = line.split('=', 1)[1]
                elif line.startswith('XAUTHORITY='):
                    cand = line.split('=', 1)[1]
                    if Path(cand).is_file():
                        xauth = cand
        except Exception:
            pass
    if not xauth or not Path(xauth).is_file():
        rt = Path(os.environ.get('XDG_RUNTIME_DIR') or f'/run/user/{os.getuid()}')
        for cand in sorted(rt.glob('xauth_*'), key=lambda p: p.stat().st_mtime, reverse=True):
            xauth = str(cand)
            break
    out['DISPLAY'] = disp or ':0'
    if xauth:
        out['XAUTHORITY'] = xauth
    return out


def capture_character(game_dir: Path, char_name: str, wine_bin: str, prefix: str, front: bool = True, jump: bool = True) -> list[Image.Image]:
    with tempfile.TemporaryDirectory(prefix='jet2-shot-') as tmp:
        work = Path(tmp)
        for item in ('jsrf.exe', 'dxcompiler.dll', 'nvngx_dlss.dll', 'game', 'custom', 'hd', 'jsrf.ini'):
            src = game_dir / item
            if src.exists():
                (work / item).symlink_to(src)
        save_dir = work / 'save'
        save_dir.mkdir()
        if (game_dir / 'save' / 'Z').is_dir():
            (save_dir / 'Z').symlink_to(game_dir / 'save' / 'Z')

        env = dict(os.environ)
        env.update(resolve_x11_env())
        if prefix:
            env['WINEPREFIX'] = prefix
            proton_dir = str(Path(wine_bin).parent)
            env['PATH'] = proton_dir + ':' + env.get('PATH', '')
            env['WINESERVER'] = str(Path(proton_dir) / 'wineserver')
        env['WINEDEBUG'] = '-all'
        env['JSRF_BACKGROUND'] = '1'
        env['JSRF_MUTE'] = '1'
        env['JSRF_SAVE'] = str(save_dir)
        env['JSRF_START'] = f'1,0,{char_name}'
        if jump:
            if front:
                env['JSRF_MOUSE'] = '3100,0'
            env['JSRF_INPUT'] = 'up@p1.4+1.0,a@p1.85+0.2,x@p2.05+0.2'
            env['JSRF_SHOT'] = '3.6'
            env['JSRF_EXIT'] = 'p2.25'
        elif front:
            env['JSRF_MOUSE'] = '3100,0'
            env['JSRF_SHOT'] = '3.75'
            env['JSRF_EXIT'] = '4.0'
        else:
            env['JSRF_SHOT'] = '3.2'
            env['JSRF_EXIT'] = '3.7'

        for attempt in range(3):
            try:
                subprocess.run(
                    [wine_bin, str(work / 'jsrf.exe'), '--windowed'],
                    cwd=str(work), env=env,
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                    timeout=25,
                )
            except subprocess.TimeoutExpired:
                pass
            shots = sorted(work.glob('shot*.bmp'))
            if shots or attempt == 2:
                break
            time.sleep(0.5 * (attempt + 1))

        imgs = [Image.open(s).convert('RGB') for s in shots]
        if not imgs:
            return []
        if jump and len(imgs) >= 2:
            return [imgs[0], imgs[-1]]
        return [imgs[-1]]


def crop_skater(img: Image.Image, wide: bool = False) -> Image.Image:
    w, h = img.size
    if wide:
        cw, ch = int(w * 0.58), int(h * 0.78)
        x0 = (w - cw) // 2
        y0 = int(h * 0.14)
    else:
        cw, ch = int(w * 0.42), int(h * 0.65)
        x0 = (w - cw) // 2
        y0 = int(h * 0.25)
    return img.crop((x0, y0, x0 + cw, min(h, y0 + ch))).resize((420, 360), Image.LANCZOS)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('characters', nargs='+', help='Character names or folder slugs to spawn and capture')
    ap.add_argument('--game-dir', type=Path, default=Path.home() / 'Games/Jet2')
    ap.add_argument('--out', type=Path, default=Path('/tmp/jet2_char_audit.png'))
    ap.add_argument('--back', action='store_true', help='Capture from behind instead of orbiting to the front')
    ap.add_argument('--no-jump', action='store_true', help='Capture standing shot only (skip midair jump+trick)')
    ap.add_argument('-j', '--jobs', type=int, default=6, help='Concurrent jsrf.exe instances (default: 6)')
    args = ap.parse_args()

    t0 = time.monotonic()
    wine_bin, prefix = find_wine()
    if prefix:
        pdir = Path(wine_bin).parent
        ws_env = dict(
            os.environ,
            WINEPREFIX=prefix,
            WINEDEBUG='-all',
            PATH=str(pdir) + ':' + os.environ.get('PATH', ''),
            WINESERVER=str(pdir / 'wineserver'),
        )
        # Synchronously warm wineserver so parallel workers never race cold startup
        ws = pdir / 'wineserver'
        if ws.exists():
            subprocess.run([str(ws), '-p30'], env=ws_env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run([wine_bin, 'cmd', '/c', 'exit'], env=ws_env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=15)
    workers = max(1, min(args.jobs, len(args.characters)))
    print(f'Capturing {len(args.characters)} character(s) with {workers} parallel worker(s)...', flush=True)

    def run_one(name):
        return name, capture_character(args.game_dir, name, wine_bin, prefix, front=not args.back, jump=not args.no_jump)

    with ThreadPoolExecutor(max_workers=workers) as pool:
        results = list(pool.map(run_one, args.characters))

    tiles = []
    for name, imgs in results:
        if not imgs:
            tile = Image.new('RGB', (420, 360), (40, 10, 10))
            ImageDraw.Draw(tile).text((12, 12), f'{name} (FAILED)', fill=(255, 100, 100))
            tiles.append(tile)
        else:
            labels = [f'{name} (stand)', f'{name} (jump/trick)'] if len(imgs) == 2 else [name]
            for idx, (im, label) in enumerate(zip(imgs, labels)):
                tile = crop_skater(im, wide=(idx == 1))
                draw = ImageDraw.Draw(tile)
                draw.rectangle([0, 0, 420, 26], fill=(0, 0, 0))
                draw.text((8, 6), label, fill=(255, 255, 255))
                tiles.append(tile)

    cols = 2 if (not args.no_jump and len(tiles) >= 2) else min(3, len(tiles))
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * 420, rows * 360), (20, 20, 20))
    for i, tile in enumerate(tiles):
        r, c = divmod(i, cols)
        sheet.paste(tile, (c * 420, r * 360))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(args.out)
    print(f'Saved contact sheet to {args.out} in {time.monotonic() - t0:.1f}s')


if __name__ == '__main__':
    main()
