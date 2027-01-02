#!/usr/bin/env python3
"""Ticket 304: builds a fake repo in a temporary folder with small dummy files plus a dummy smw_assets.dat and
saves/x.sav, runs tools/package.py's function on it, and checks: the exact list of names, no ROM data or saves,
the program's mode is executable, and a missing file fails and leaves no zip."""
import os
import shutil
import sys
import tempfile
import zipfile

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(here, '..', 'tools'))
import package as pkg  # noqa: E402

for name in ('SMW_VERSION', 'SMW_STATIC_SDL'):  # The release builds set them.
    os.environ.pop(name, None)

EXPECTED = [  # exact list of names inside the zip (no licence in the fake repo)
    'smw/' + pkg._program_name(),
    'smw/smw.ini',
    'smw/assets/ow_terrain.dat',
    'smw/assets/coop_characters.dat',
    'smw/assets/restool.py',
    'smw/assets/compile_resources.py',
    'smw/assets/util.py',
    'smw/smw-icon.png',
    'smw/READ ME.txt',
]


def make_fake_repo(root):
    os.makedirs(os.path.join(root, 'assets'))
    os.makedirs(os.path.join(root, 'saves'))
    prog = os.path.join(root, pkg._program_name())
    with open(prog, 'wb') as f:
        f.write(b'#!/bin/sh\necho smw\n')
    os.chmod(prog, 0o755)
    for rel in ('smw.ini', 'assets/ow_terrain.dat', 'assets/coop_characters.dat',
                'assets/restool.py', 'assets/compile_resources.py', 'assets/util.py', 'smw-icon.png', 'smw_assets.dat', 'saves/x.sav'):
        with open(os.path.join(root, rel), 'wb') as f:
            f.write(b'dummy\n')


def test_names_and_modes(root, out):
    pkg.package(root, out)
    with zipfile.ZipFile(out) as zf:
        names = zf.namelist()
        assert names == EXPECTED, names
        for name in names:
            assert not name.endswith(('smw_assets.dat', '.sfc', '.smc', '.sav')), name
            assert 'saves' not in name.split('/'), name
        info = zf.getinfo('smw/' + pkg._program_name())
        mode = (info.external_attr >> 16) & 0o7777
        assert mode & 0o111, 'program is not executable: %o' % mode
    print('ok: names, no ROM data or saves, program mode %o' % mode)


def test_missing_file(root, out):
    os.unlink(os.path.join(root, 'smw.ini'))
    try:
        pkg.package(root, out)
    except SystemExit as e:
        assert e.code != 0 and 'smw.ini' in str(e.code), e.code
    else:
        raise AssertionError('missing smw.ini did not fail')
    assert not os.path.exists(out), 'half zip left behind: %s' % out
    leftovers = [n for n in os.listdir(os.path.dirname(out)) if n.startswith('.smw-package-')]
    assert not leftovers, 'temp files left behind: %s' % leftovers
    print('ok: missing file fails and leaves no zip')


def test_windows(root, out):
    pkg.platform.system = lambda: 'MSYS_NT-10.0'
    shutil.copy(os.path.join(root, 'smw'), os.path.join(root, 'smw.exe'))
    pkg.shutil.which = lambda name: None
    try:
        pkg.package(root, out)
    except SystemExit as e:
        assert 'SDL2.dll' in str(e.code), e.code
    else:
        raise AssertionError('missing SDL2.dll did not fail')
    with open(os.path.join(root, 'SDL2.dll'), 'wb') as f:
        f.write(b'dummy')
    pkg.package(root, out)
    with zipfile.ZipFile(out) as zf:
        assert {'smw/smw.exe', 'smw/SDL2.dll'} <= set(zf.namelist()), zf.namelist()
    os.unlink(out)
    print('ok: Windows takes SDL2.dll, or says that it is missing')


def test_version(root, out):
    os.makedirs(os.path.join(root, 'launcher'))
    with open(os.path.join(root, 'launcher', 'launcher.py'), 'w') as f:
        f.write('x = 1\nLAUNCHER = 7  # why\n')
    os.environ['SMW_VERSION'] = 'v1.2.3'
    pkg.package(root, out)
    del os.environ['SMW_VERSION']
    with zipfile.ZipFile(out) as zf:
        assert zf.read('smw/version.json') == b'{"version": "v1.2.3", "launcher": 7}'
    os.unlink(out)
    print('ok: version.json for the launcher')


def main():
    tmp = tempfile.mkdtemp(prefix='smw304-test-')
    try:
        root = os.path.join(tmp, 'repo')
        os.makedirs(root)
        make_fake_repo(root)
        out = os.path.join(tmp, 'out', 'smw-test.zip')
        test_names_and_modes(root, out)
        os.unlink(out)
        test_version(root, out)
        if pkg._program_name() == 'smw':
            test_windows(root, out)
            pkg.platform.system = lambda: 'Linux'
        test_missing_file(root, out)
    finally:
        shutil.rmtree(tmp)
    print('ok (all)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
