#!/usr/bin/env python3
"""Pack the bundled game resources into entry/src/main/resources/rawfile/corsix-data.zip.

Archive layout (extracted on device to <filesDir>/corsix/data):
  CorsixTH.lua, Lua/, Bitmap/, Campaigns/, Levels/
                                    from CorsixTH-0.70.3/CorsixTH
  CorsixTHUnicode.ttf               from third_party/fonts/GoNotoKurrent-Regular.ttf

The zip is a generated artifact and is not committed (see .gitignore).
Run from the project root: python3 tools/make_data_zip.py
"""
import os
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'CorsixTH-0.70.3/CorsixTH')
FONT = os.path.join(ROOT, 'third_party/fonts/GoNotoKurrent-Regular.ttf')
OUT = os.path.join(ROOT, 'entry/src/main/resources/rawfile/corsix-data.zip')
DIRS = ('Lua', 'Bitmap', 'Campaigns', 'Levels')
DATE = (2026, 1, 1, 0, 0, 0)


def add(z, arcname, path):
    info = zipfile.ZipInfo(arcname, DATE)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o644 << 16
    with open(path, 'rb') as f:
        z.writestr(info, f.read())


def main():
    if not os.path.exists(FONT):
        raise SystemExit('缺少字体: ' + FONT + '（见 third_party/fonts/README.txt）')
    entries = [('CorsixTH.lua', os.path.join(SRC, 'CorsixTH.lua'))]
    for sub in DIRS:
        base = os.path.join(SRC, sub)
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames.sort()
            for name in sorted(filenames):
                full = os.path.join(dirpath, name)
                rel = os.path.relpath(full, SRC).replace(os.sep, '/')
                entries.append((rel, full))
    entries.append(('CorsixTHUnicode.ttf', FONT))

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
        for arcname, path in entries:
            add(z, arcname, path)
    print(OUT, len(entries), 'entries,', os.path.getsize(OUT), 'bytes')


if __name__ == '__main__':
    main()
