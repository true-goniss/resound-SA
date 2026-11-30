"""
Check that every asset the plugin's code refers to exists in Resources/resound.

Collects from Source: file names written as whole strings, LoadPNGTexture("folder", "name") calls
(with the names that are passed as variables resolved from the code), the textures of every cassette
skin and the textures of the cassette player interface.

Usage: python -I check_assets.py [<repo root>]
"""
import re
import sys
from pathlib import Path

REPO = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
SRC = REPO / 'Source'
# works for both layouts: the repository (Resources/resound) and a release zip root (resound)
RES = (REPO / 'Resources' / 'resound') if (REPO / 'Resources' / 'resound').is_dir() else (REPO / 'resound')


def norm(s):
    return s.strip().replace('\\\\', '/').replace('\\', '/').lstrip('/')


def main():
    text = ''
    for p in sorted(SRC.rglob('*')):
        if p.suffix in ('.h', '.cpp', '.c'):
            text += p.read_bytes().decode('cp1251', 'replace') + '\n'

    checked, missing = [], []

    def need(rel):
        rel = norm(rel)
        checked.append(rel)
        if not (RES / rel).is_file():
            missing.append(rel)

    # whole file paths in string literals (format strings are filled in at run time)
    for name in sorted(set(re.findall(r'"([^"\n]+\.(?:png|mp3|wav|ttf))"', text))):
        n = norm(name)
        if '%' in n:
            continue
        if n.startswith('resound/'):      # bare file names are joined with a folder at run time
            need(n[len('resound/'):])

    # textures loaded as (folder, name); the folder is relative to resound/textures
    loads = sorted(set(re.findall(r'LoadPNGTexture\(\s*"([^"]+)"\s*,\s*(?:"([^"]+)"|(\w+))', text)))
    interface = sorted(set(re.findall(r'SetTexture\(\s*"([^"]+)"', text)))
    for folder, literal, variable in loads:
        folder = 'textures/' + norm(folder)
        if literal:
            need(f'{folder}/{literal}.png')
        elif folder == 'textures/radio_icons':
            for i in range(1, 14):
                need(f'{folder}/{i}.png')
                need(f'{folder}/{i}_round.png')
            need(f'{folder}/radio_selector.png')
        elif folder == 'textures/cassette_player':
            for n in interface:
                need(f'{folder}/{n}.png')
        else:
            print(f'note: {folder} is loaded with a variable ({variable}) and was not resolved')

    skins = sorted(p for p in (RES / 'textures' / 'cassette' / 'skins').iterdir() if p.is_dir())
    for s in skins:
        for f in ('cassette.png', 'cassette_roller.png'):
            need(f'textures/cassette/skins/{s.name}/{f}')

    print(f'repository: {REPO}')
    print(f'cassette skins: {len(skins)}, interface textures named in code: {len(interface)}, LoadPNGTexture call sites: {len(loads)}')
    print(f'files checked: {len(checked)}')
    if missing:
        print(f'MISSING ({len(missing)}):')
        for m in missing:
            print('  ', m)
        sys.exit(1)
    print('every asset the code refers to is in Resources/resound')


if __name__ == '__main__':
    main()
