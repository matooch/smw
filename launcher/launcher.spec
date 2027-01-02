# The launcher as one program: pyinstaller launcher/launcher.spec (ticket 311). Needs pywebview for its own window and certifi.
import sys

mac = sys.platform == 'darwin'
a = Analysis(['launcher.py'], datas=[('index.html', '.'), ('links.json', '.'), ('icon.png', '.')],
             # Used only by the game's own scripts, which this program runs (restool).
             hiddenimports=['argparse', 'array', 'collections', 'functools', 'hashlib', 'json', 'struct', 'certifi'])
pyz = PYZ(a.pure)
if mac:
    exe = EXE(pyz, a.scripts, exclude_binaries=True, name='Super Mario Biome', console=False)
    app = BUNDLE(COLLECT(exe, a.binaries, a.datas, name='Super Mario Biome'), name='Super Mario Biome.app', icon='icon.png', bundle_identifier='com.matooch.smw-launcher',
                 info_plist={'NSBonjourServices': ['_smwcoop._tcp'], 'NSLocalNetworkUsageDescription': 'Finds and hosts co-op games on your network.',
                             'NSHighResolutionCapable': True})
else:
    exe = EXE(pyz, a.scripts, a.binaries, a.datas, name='Super-Mario-Biome', console=False, icon='icon.png' if sys.platform == 'win32' else None)
