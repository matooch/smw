#!/usr/bin/env python3
"""Ticket 304: a folder to give to a friend. `python3 tools/package.py [OUTPUT.zip]` puts the program and its
files in one zip, all under a top folder `smw/`. Game data from the ROM (smw_assets.dat) is never in it: each
player needs their own. Standard library only."""
import os
import platform
import shutil
import sys
import tempfile
import zipfile

# Relative paths, from the repo root. The licence is optional; everything else must exist.
REQUIRED = [
    ('smw.ini',),
    ('assets/ow_terrain.dat',),
    ('assets/coop_characters.dat',),
    ('LICENSE.txt', True),
]
# The program: smw.exe on Windows, else smw. On Windows also SDL2.dll, looked for first in the repo root and
# then with shutil.which('SDL2.dll').

READ_ME = """How to start Super Mario World: open-world edition

Windows:
  1. Make smw_assets.dat from your own Super Mario World ROM (the tool that does this comes with the
     source) and put it in this folder, next to smw.exe. It is not included: every player needs their own.
  2. Double-click smw.exe.

Linux / Mac:
  1. Install the SDL2 library (for example: apt install libsdl2-2.0-0, or brew install sdl2).
  2. Make smw_assets.dat from your own Super Mario World ROM and put it in this folder, next to smw.
  3. Start it from a terminal: ./smw --open-world 5

The game saves into the saves/ folder next to it.
"""


def _is_forbidden(name):
    """True for ROM data or saves: a name ending in smw_assets.dat, .sfc, .smc or .sav, or lying in saves."""
    parts = name.split('/')
    base = parts[-1]
    if base == 'smw_assets.dat' or base.endswith(('.sfc', '.smc', '.sav')):
        return True
    return 'saves' in parts[:-1]


def _repo_root():
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def _program_name():
    return 'smw.exe' if platform.system() == 'Windows' else 'smw'


def _file_list(root):
    """(arcname, source path) pairs from the fixed list, program first. SDL2.dll is searched in the repo root
    and then with shutil.which (Windows only). The licence may be missing; the rest must exist (checked in
    _collect)."""
    entries = [(_program_name(), os.path.join(root, _program_name()))]
    for entry in REQUIRED:
        rel = entry[0]
        entries.append((rel, os.path.join(root, rel)))
    if platform.system() == 'Windows':
        dll = os.path.join(root, 'SDL2.dll')
        if not os.path.isfile(dll):
            dll = shutil.which('SDL2.dll')
        if dll:
            entries.append(('SDL2.dll', dll))
    return entries


def _collect(root):
    """Resolve the fixed list against root, raising on a missing file. Returns (arcname, source path) pairs."""
    entries = []
    for arcname, src in _file_list(root):
        if os.path.isfile(src):
            entries.append((arcname, src))
        elif arcname == 'LICENSE.txt':
            continue  # the licence is optional
        else:
            sys.exit('package.py: missing file: %s' % arcname)
    for arcname, _ in entries:
        if _is_forbidden(arcname):
            sys.exit('package.py: forbidden file in the list: %s (ROM data or a save)' % arcname)
    return entries


def _add(zf, arcname, src):
    executable = arcname.rsplit('/', 1)[-1] == _program_name()
    info = zipfile.ZipInfo(arcname, (1980, 1, 1, 0, 0, 0))
    info.compress_type = zipfile.ZIP_DEFLATED
    mode = 0o755 if executable else 0o644
    if executable:
        # Keep the real permission bits where we can read them.
        try:
            real = os.stat(src).st_mode & 0o7777
            if real:
                mode = real
        except OSError:
            pass
    info.external_attr = (mode & 0xFFFF) << 16
    with open(src, 'rb') as f, zf.open(info, 'w') as dst:
        shutil.copyfileobj(f, dst)


def package(root, out_path):
    """Zip the fixed list from root (the repo root) into out_path. A temporary file beside the output is
    written first and renamed at the end, so a failure leaves no half zip."""
    entries = _collect(root)
    out_path = os.path.abspath(out_path)
    out_dir = os.path.dirname(out_path)
    os.makedirs(out_dir, exist_ok=True)
    fd, tmp_path = tempfile.mkstemp(dir=out_dir, prefix='.smw-package-', suffix='.tmp')
    os.close(fd)
    try:
        with zipfile.ZipFile(tmp_path, 'w', zipfile.ZIP_DEFLATED) as zf:
            for arcname, src in entries:
                _add(zf, 'smw/' + arcname, src)
            info = zipfile.ZipInfo('smw/READ ME.txt', (1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            zf.writestr(info, READ_ME)
        os.replace(tmp_path, out_path)
    except BaseException:
        try:
            os.unlink(tmp_path)
        except OSError:
            pass
        raise
    return out_path


def main(argv):
    root = _repo_root()
    if len(argv) > 1:
        out_path = argv[1]
    else:
        system = platform.system()
        plat = {'Windows': 'windows', 'Darwin': 'mac'}.get(system, 'linux')
        out_path = os.path.join(root, 'smw-%s.zip' % plat)
    package(root, out_path)
    print('wrote %s' % out_path)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))