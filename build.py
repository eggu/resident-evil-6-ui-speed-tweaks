#!/usr/bin/env python3
"""Build and package the ASI without requiring a game installation."""
from pathlib import Path
import hashlib, re, subprocess, zipfile

ROOT = Path(__file__).resolve().parent
VERSION = '1.1.1'
NAME = 'RE6.UISpeedTweaks'


def embedded_defaults():
    """The settings file the ASI writes when none exists, as stored in the source."""
    source = (ROOT / 'src/ui_speed_tweaks.c').read_text(encoding='utf-8')
    block = source[source.index('static const char default_settings[] ='):]
    block = block[:block.index(';\n')]
    return ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', block)).encode().decode('unicode_escape').encode()


def main():
    build = ROOT / 'build'
    build.mkdir(exist_ok=True)
    asi = build / f'{NAME}.asi'
    subprocess.run(['i686-w64-mingw32-gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-shared',
                    '-static-libgcc', '-Wl,--no-insert-timestamp', str(ROOT / 'src/ui_speed_tweaks.c'),
                    str(ROOT / 'src/resolve.c'), '-o', str(asi)], check=True)
    ini = ROOT / f'{NAME}.ini'
    if ini.read_bytes() != embedded_defaults():
        raise SystemExit(f'{ini.name} differs from the defaults in src/ui_speed_tweaks.c')
    dist = ROOT / 'dist'
    dist.mkdir(exist_ok=True)
    archive = dist / f'RE6-UI-Speed-Tweaks-{VERSION}.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
        for path in (asi, ini, ROOT / 'README.md', ROOT / 'README.ko.md', ROOT / 'LICENSE'):
            z.write(path, path.name)
    for path in (asi, archive):
        print(hashlib.sha256(path.read_bytes()).hexdigest(), path.relative_to(ROOT))


if __name__ == '__main__':
    main()
