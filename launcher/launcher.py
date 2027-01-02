#!/usr/bin/env python3
"""The launcher (ticket 310): downloads the game from GitHub, prepares it with the player's own ROM, keeps it up to date
and starts it, and looks after worlds, servers and settings. Built into a program by launcher/launcher.spec; from the
source, python3 launcher/launcher.py does the same.

Its page is served on 127.0.0.1 with a secret made at each start, so no other website or computer can use it. Only the
standard library is needed; with pywebview it has its own window, else the page opens in the browser.
"""
import hashlib
import hmac
import json
import os
import platform
import re
import runpy
import secrets
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import urllib.error
import urllib.request
import webbrowser
import zipfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

LAUNCHER = 1  # Raise it when players need a new launcher, not only a new game: tools/package.py puts it in each version.
RELEASES = os.environ.get('SMW_LAUNCHER_RELEASES') or 'https://api.github.com/repos/matooch/smw/releases?per_page=15'
HERE = os.path.dirname(os.path.abspath(__file__))
WINDOWS, MAC = platform.system() == 'Windows', platform.system() == 'Darwin'
PACKAGE = 'game-%s.zip' % ('windows' if WINDOWS else 'mac' if MAC else 'linux')
PROGRAM = 'smw.exe' if WINDOWS else 'smw'


def home():
    if os.environ.get('SMW_LAUNCHER_HOME'):
        return os.environ['SMW_LAUNCHER_HOME']
    base = (os.environ.get('LOCALAPPDATA') or '~/AppData/Local') if WINDOWS else '~/Library/Application Support' if MAC else \
        (os.environ.get('XDG_DATA_HOME') or '~/.local/share')
    return os.path.join(os.path.expanduser(base), 'Super Mario Biome')


HOME = home()
GAME = os.path.join(HOME, 'game')  # The program, saves/, smw.ini and what was made from the ROM. An update keeps the last three.
PORT = int(os.environ.get('SMW_LAUNCHER_PORT') or 47870)
ROM_SHA1 = '6b47bb75d16514b6a476aa0c73a683a2a4c18765'  # As in assets/util.py.
ROM_MAX = 8 << 20
WORLD = re.compile(r'ow_\d{1,20}')
BACKUP = re.compile(r'(ow_\d{1,20})-\d{8}-\d{6}(-\d+)?\.zip')

# Section, key, default when the file says nothing, the values allowed.
SETTINGS = [
    ('Graphics', 'WindowScale', '3', ['1', '2', '3', '4', '5', '6']),
    ('Graphics', 'Fullscreen', '0', ['0', '1', '2']),
    ('Graphics', 'IgnoreAspectRatio', '0', ['0', '1']),
    ('Graphics', 'LinearFiltering', '0', ['0', '1']),
    ('Graphics', 'NoSpriteLimits', '1', ['0', '1']),
    ('Sound', 'EnableAudio', '1', ['0', '1']),
    ('General', 'HurtVillagers', '1', ['0', '1']),
]


class Problem(Exception):
    """Something to tell the player, in words."""


def game(*parts):
    return os.path.join(GAME, *parts)


def own(*parts):
    return os.path.join(HOME, *parts)


def write(path, data):
    """Replace a file in one step, so that a crash leaves the old one."""
    fd, tmp = tempfile.mkstemp(dir=os.path.dirname(path), prefix='.launcher-')
    try:
        with os.fdopen(fd, 'wb') as f:
            f.write(data)
        if os.path.exists(path):
            shutil.copymode(path, tmp)
        os.replace(tmp, path)
    except BaseException:
        os.unlink(tmp)
        raise


def child_env():
    """The environment for other programs: on Linux a packed launcher points the library path at its own files."""
    env = dict(os.environ, PYINSTALLER_RESET_ENVIRONMENT='1')
    if getattr(sys, 'frozen', False) and 'LD_LIBRARY_PATH' in env:
        before = env.pop('LD_LIBRARY_PATH_ORIG', None)
        del env['LD_LIBRARY_PATH']
        if before:
            env['LD_LIBRARY_PATH'] = before
    return env


NO_WINDOW = {'creationflags': subprocess.CREATE_NO_WINDOW} if WINDOWS else {}


# ---- Work in the background: one job at a time. ----

class Job:
    lock = threading.Lock()
    name, running, ok, note = '', False, True, ''

    @classmethod
    def start(cls, name, work):
        with cls.lock:
            if cls.running:
                raise Problem('Wait until this is done: ' + cls.name)
            not_playing()
            cls.name, cls.running, cls.ok, cls.note = name, True, True, ''
        threading.Thread(target=cls._run, args=(work,), daemon=True).start()

    @classmethod
    def _run(cls, work):
        try:
            work()
            cls.note = ''
        except Exception as e:  # Whatever it was, the page must hear of it.
            cls.ok, cls.note = False, str(e) or type(e).__name__
        finally:
            cls.running = False


# ---- Installing and updating ----

def fetch(url, accept='*/*'):
    try:
        import certifi  # A packed Python doesn't find the system's certificates.
        context = ssl.create_default_context(cafile=certifi.where())
    except ImportError:
        context = ssl.create_default_context()
    return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'smw-launcher', 'Accept': accept}), timeout=20, context=context)


def latest():
    """The newest version on GitHub with a download for this system (the Mac's comes later): its name, what is new, the download."""
    try:
        with fetch(RELEASES, 'application/vnd.github+json') as r:
            releases = json.load(r)
    except urllib.error.HTTPError as e:
        raise Problem('GitHub answered with an error (%d). Try again later.' % e.code)
    except (OSError, ValueError):
        raise Problem("GitHub can't be reached. Are you online?")
    found = next(((d, a) for d in releases if not d.get('draft') and not d.get('prerelease') for a in d['assets']
                  if a['name'] == PACKAGE and str(a.get('digest')).startswith('sha256:')), None)
    if not found:
        raise Problem('There is no version for this system yet.')
    d, asset = found
    return {'version': d['tag_name'], 'news': d.get('body') or '', 'page': d['html_url'], 'url': asset['browser_download_url'],
            'size': asset['size'], 'sha256': asset['digest'][7:]}


def installed():
    try:
        with open(game('version.json'), encoding='utf-8') as f:
            v = json.load(f)
        return v if os.path.exists(game(PROGRAM)) else None
    except (OSError, ValueError):
        return None


def extract(folder, out):
    """Makes smw_assets.dat from the ROM with the tool that came with the game in `folder`, as the two must fit."""
    me = [sys.executable] if getattr(sys, 'frozen', False) else [sys.executable, os.path.abspath(__file__)]
    with tempfile.TemporaryDirectory(dir=HOME, prefix='.extract-') as work:
        log = os.path.join(work, 'log')
        r = subprocess.run(me + ['--restool', log, os.path.join(folder, 'assets', 'restool.py'), '-r', game('smw.sfc')], cwd=work,
                           env=child_env(), stdin=subprocess.DEVNULL, **NO_WINDOW)
        made = os.path.join(work, 'smw_assets.dat')
        if r.returncode or not os.path.exists(made):
            with open(log, errors='replace') as f:
                raise Problem('The ROM could not be read: ' + (f.read().strip().splitlines() or ['no output'])[-1])
        os.replace(made, out)


def restool(log, script, *args):
    """The other side of extract(): this program runs the game's Python script, as a player may have no Python."""
    sys.stdout = sys.stderr = open(log, 'w', encoding='utf-8')
    sys.argv = [script, *args]
    sys.path.insert(0, os.path.dirname(script))
    try:
        runpy.run_path(script, run_name='__main__')
    except Exception:
        traceback.print_exc()
        sys.exit(1)
    finally:
        sys.stdout.flush()


def install():
    if not os.path.exists(game('smw.sfc')):
        raise Problem('Choose your ROM first.')
    Job.start('Updating the game' if installed() else 'Installing the game', download)


def download():
    new = latest()
    with tempfile.TemporaryDirectory(dir=HOME, prefix='.update-') as work:
        path, sha, got = os.path.join(work, 'game.zip'), hashlib.sha256(), 0
        with fetch(new['url']) as r, open(path, 'wb') as f:
            while block := r.read(1 << 16):
                f.write(block)
                sha.update(block)
                got += len(block)
                Job.note = 'Downloading %s: %d%%' % (new['version'], 100 * got // max(1, new['size']))
        if sha.hexdigest() != new['sha256']:
            raise Problem('The download is damaged. Try again.')
        with zipfile.ZipFile(path) as z:
            z.extractall(work)
        top = os.path.join(work, 'smw')
        os.chmod(os.path.join(top, PROGRAM), 0o755)
        Job.note = 'Reading your ROM'
        extract(top, os.path.join(top, 'smw_assets.dat'))  # Before the old version is touched.
        not_playing()
        Job.note = 'Installing'
        files = [os.path.relpath(os.path.join(d, f), top) for d, _, names in os.walk(top) for f in names]
        # version.json goes last: after a crash halfway the old number is there, and the update is offered again.
        for f in sorted(files, key=lambda f: f == 'version.json'):
            if f == 'smw.ini' and os.path.exists(game(f)):
                continue  # The player's settings. What a new version adds has a default in the game.
            os.makedirs(os.path.dirname(game(f)), exist_ok=True)
            os.replace(os.path.join(top, f), game(f))


def save_rom(data):
    if len(data) % 1024 == 512:  # An old copier's header.
        data = data[0x200:]
    if hashlib.sha1(data).hexdigest() != ROM_SHA1:
        raise Problem("This isn't an unchanged copy of Super Mario World (USA).")
    not_playing()
    write(game('smw.sfc'), data)


# ---- Playing ----

g_game = None
g_play_lock = threading.Lock()


def playing():
    return g_game is not None and g_game.poll() is None


def address(host, port):
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9.:_-]{0,252}', host or ''):
        raise Problem("That address doesn't look right.")
    try:
        port = int(port)
    except (TypeError, ValueError):
        port = 0
    if not 1 <= port <= 65535:
        raise Problem('The port is a number from 1 to 65535.')
    return host, str(port)


def arguments(how):
    kind = how.get('kind')
    if kind == 'original':
        return []
    if kind == 'biome':
        return ['--open-world']
    if kind in ('world', 'host'):
        name = world(how.get('world'))
        return (['--coop-host', '', '47861', '--simultaneous'] if kind == 'host' else []) + ['--open-world', name[3:]]
    if kind == 'join':
        return ['--coop-join', *address(how.get('host'), how.get('port'))]
    raise Problem('Unknown way to play.')


def play(how):
    global g_game
    args = arguments(how)
    with g_play_lock:
        if playing():
            raise Problem('The game is already running.')
        if Job.running:
            raise Problem('Wait until this is done: ' + Job.name)
        if not installed() or not os.path.exists(game('smw_assets.dat')):
            raise Problem('Install the game first.')
        with open(own('game.log'), 'wb') as log:
            g_game = subprocess.Popen([game(PROGRAM)] + args, cwd=GAME, env=child_env(), stdin=subprocess.DEVNULL, stdout=log,
                                      stderr=subprocess.STDOUT, **NO_WINDOW)


def game_log(lines=40):
    try:
        with open(own('game.log'), 'rb') as f:
            f.seek(max(0, os.path.getsize(own('game.log')) - 20000))
            return f.read().decode('utf-8', 'replace').splitlines()[-lines:]
    except OSError:
        return []


# ---- Worlds and their backups ----

def world(name):
    if not isinstance(name, str) or not WORLD.fullmatch(name) or not os.path.isdir(game('saves', name)):
        raise Problem('That world is not here.')
    return name


def worlds():
    found = []
    for name in os.listdir(game('saves')) if os.path.isdir(game('saves')) else []:
        folder = game('saves', name)
        if not WORLD.fullmatch(name) or not os.path.isdir(folder):
            continue
        title = ''
        try:
            with open(os.path.join(folder, 'name.txt'), encoding='utf-8', errors='replace') as f:
                title = f.read(64).strip()
        except OSError:
            pass
        files = [os.stat(os.path.join(folder, f)) for f in os.listdir(folder)]
        found.append({'id': name, 'name': title or 'World ' + name[3:], 'seed': name[3:], 'bytes': sum(f.st_size for f in files),
                      'played': max([f.st_mtime for f in files], default=0)})
    return sorted(found, key=lambda w: -w['played'])


def backups():
    return [{'file': f, 'world': BACKUP.fullmatch(f)[1], 'made': os.path.getmtime(own('backups', f))}
            for f in sorted(os.listdir(own('backups')), reverse=True) if BACKUP.fullmatch(f)]


def not_playing():
    if playing():
        raise Problem('Close the game first.')


def backup(name):
    not_playing()
    world(name)
    base, n = '%s-%s' % (name, time.strftime('%Y%m%d-%H%M%S')), 1
    path = own('backups', base + '.zip')
    while os.path.exists(path):
        n += 1
        path = own('backups', '%s-%d.zip' % (base, n))
    with zipfile.ZipFile(path + '.part', 'w', zipfile.ZIP_DEFLATED) as z:
        for folder, _, files in os.walk(game('saves', name)):
            for f in files:
                full = os.path.join(folder, f)
                z.write(full, os.path.relpath(full, game('saves', name)))
    os.replace(path + '.part', path)
    return os.path.basename(path)


def restore(file):
    """The world as it is now is backed up first, then replaced."""
    not_playing()
    if not isinstance(file, str) or not BACKUP.fullmatch(file) or not os.path.isfile(own('backups', file)):
        raise Problem('That backup is not here.')
    name = BACKUP.fullmatch(file)[1]
    os.makedirs(game('saves'), exist_ok=True)
    new = tempfile.mkdtemp(dir=game('saves'), prefix='.restore-')
    old = new + '-old'
    try:
        with zipfile.ZipFile(own('backups', file)) as z:
            z.extractall(new)  # Drops absolute paths and "..".
        if os.path.isdir(game('saves', name)):
            backup(name)
            os.rename(game('saves', name), old)
        try:
            os.rename(new, game('saves', name))
        except OSError:
            if os.path.isdir(old):
                os.rename(old, game('saves', name))
            raise
    finally:
        shutil.rmtree(new, ignore_errors=True)
    shutil.rmtree(old, ignore_errors=True)


def remove_world(name):
    file = backup(name)
    shutil.rmtree(game('saves', name))
    return file


# ---- Servers and friends ----

def load_servers():
    try:
        with open(own('servers.json'), encoding='utf-8') as f:
            return json.load(f)
    except FileNotFoundError:
        return []
    except ValueError:
        raise Problem('%s is damaged. Repair it or move it away.' % own('servers.json'))


def add_server(name, host, port):
    host, port = address(host, port)
    name = ' '.join(str(name or host).split())[:40]
    servers = [s for s in load_servers() if (s['host'], s['port']) != (host, port)] + [{'name': name, 'host': host, 'port': port}]
    write(own('servers.json'), json.dumps(servers, indent=1).encode())


def remove_server(host, port):
    write(own('servers.json'), json.dumps([s for s in load_servers() if (s['host'], s['port']) != (host, port)], indent=1).encode())


def reachable(host, port):
    host, port = address(host, port)
    try:
        socket.create_connection((host, int(port)), 3).close()
        return True
    except OSError:
        return False


def tailscale():
    """Computers in the player's Tailscale network, for the address book. Empty without Tailscale."""
    tool = shutil.which('tailscale') or '/Applications/Tailscale.app/Contents/MacOS/Tailscale'
    try:
        r = subprocess.run([tool, 'status', '--json'], capture_output=True, timeout=5, env=child_env(), **NO_WINDOW)
        peers = (json.loads(r.stdout).get('Peer') or {}).values()
    except (OSError, ValueError, subprocess.TimeoutExpired):
        return []
    return sorted(({'name': str(p.get('HostName', ''))[:40], 'host': p['TailscaleIPs'][0]} for p in peers if p.get('Online') and p.get('TailscaleIPs')),
                  key=lambda p: p['name'].lower())


# ---- Settings: smw.ini keeps its comments, order and line endings. ----

def read_settings():
    if not os.path.exists(game('smw.ini')):
        return []  # It comes with the game.
    with open(game('smw.ini'), encoding='utf-8', errors='surrogateescape', newline='') as f:
        text = f.read()
    values, section = {}, ''
    for line in text.splitlines():
        line = line.strip()
        if line.startswith('['):
            section = line.strip('[]')
        elif '=' in line and line[0] != '#':
            k, v = line.split('=', 1)
            values[section, k.strip()] = v.strip()
    return [{'key': k, 'value': values.get((s, k), d), 'choices': c} for s, k, d, c in SETTINGS]


def set_setting(key, value):
    not_playing()
    entry = next((e for e in SETTINGS if e[1] == key), None)
    if not entry or value not in entry[3]:
        raise Problem('Unknown setting.')
    with open(game('smw.ini'), encoding='utf-8', errors='surrogateescape', newline='') as f:
        lines = f.read().splitlines(True)
    end = '\r\n' if lines and lines[0].endswith('\r\n') else '\n'
    section, header, at = '', None, None
    for i, line in enumerate(lines):
        s = line.strip()
        if s.startswith('['):
            section = s.strip('[]')
            header = i if section == entry[0] else header
        elif section == entry[0] and '=' in s and s.split('=', 1)[0].strip() == key:
            at = i
    new = '%s = %s%s' % (key, value, end)
    if at is not None:
        lines[at] = new
    elif header is not None:
        lines.insert(header + 1, new)
    else:
        lines += [end, '[%s]%s' % (entry[0], end), new]
    write(game('smw.ini'), ''.join(lines).encode('utf-8', 'surrogateescape'))


# ---- Links and bug reports ----

def links():
    with open(os.path.join(HERE, 'links.json'), encoding='utf-8') as f:
        return [l for l in json.load(f) if l['url'].startswith('https://')]


def report(what):
    """Text for a bug report. The player reads it before sending it; addresses and the home folder are taken out."""
    v = installed()
    text = '\n'.join(['What happened:', str(what or '').strip()[:4000] or '(nothing written)', '',
                      'Version: %s, launcher %d' % (v['version'] if v else 'none', LAUNCHER),
                      'System: %s %s, %s' % (platform.system(), platform.release(), platform.machine()), '',
                      'The last game, last lines:', *(game_log() or ['(none)'])])
    text = text.replace(os.path.expanduser('~'), '~')
    return re.sub(r'\b\d{1,3}(\.\d{1,3}){3}\b|\b[0-9a-fA-F]{0,4}(:[0-9a-fA-F]{0,4}){3,}\b', '<address>', text)


# ---- The page's questions ----

def state():
    v = installed()
    return {
        'version': v and v['version'], 'old_launcher': bool(v and v.get('launcher', 0) > LAUNCHER), 'ready': bool(v) and os.path.exists(game('smw_assets.dat')),
        'rom': os.path.exists(game('smw.sfc')), 'playing': playing(), 'worlds': worlds(), 'backups': backups(), 'folder': game('saves'),
        'servers': load_servers(), 'settings': read_settings(), 'links': links(), 'window': Handler.window,
        'exit': None if g_game is None or playing() else g_game.returncode,
        'job': {'name': Job.name, 'running': Job.running, 'ok': Job.ok, 'note': Job.note},
    }


def open_folder(which):
    folder = {'saves': game('saves'), 'backups': own('backups')}.get(which)
    if not folder:
        raise Problem('Unknown folder.')
    os.makedirs(folder, exist_ok=True)
    if WINDOWS:
        os.startfile(folder)
    else:
        subprocess.Popen(['open' if MAC else 'xdg-open', folder], env=child_env(), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL)


def leave():
    if Job.running:
        raise Problem('Wait until this is done: ' + Job.name)
    threading.Timer(0.3, os._exit, (0,)).start()  # After the answer. The game, if it runs, goes on.


ACTIONS = {
    'state': lambda a: state(),
    'check': lambda a: latest(),
    'install': lambda a: install(),
    'open': lambda a: open_folder(a.get('folder')),
    'quit': lambda a: leave(),
    'play': lambda a: play(a),
    'backup': lambda a: {'file': backup(a.get('world'))},
    'restore': lambda a: restore(a.get('file')),
    'remove': lambda a: {'file': remove_world(a.get('world'))},
    'server-add': lambda a: add_server(a.get('name'), a.get('host'), a.get('port')),
    'server-remove': lambda a: remove_server(a.get('host'), a.get('port')),
    'server-check': lambda a: {'up': reachable(a.get('host'), a.get('port'))},
    'tailscale': lambda a: {'peers': tailscale()},
    'setting': lambda a: set_setting(a.get('key'), a.get('value')),
    'report': lambda a: {'text': report(a.get('what'))},
}


class Handler(BaseHTTPRequestHandler):
    secret = ''
    window = False  # It has its own window; else the page is in the browser and needs a way to quit.
    asked = threading.Event()

    def log_message(self, *args):
        pass

    def answer(self, code, body, kind='application/json'):
        self.send_response(code)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('Content-Security-Policy', "default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'unsafe-inline'; "
                         "img-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'")
        self.end_headers()
        self.wfile.write(body)

    def ours(self):  # Against a website whose name was pointed at 127.0.0.1.
        return self.headers.get('Host') == '127.0.0.1:%d' % self.server.server_address[1]

    def do_GET(self):
        files = {'/': (os.path.join(HERE, 'index.html'), 'text/html; charset=utf-8'), '/icon.png': (os.path.join(HERE, 'icon.png'), 'image/png')}
        if not self.ours() or self.path not in files:
            return self.answer(404, b'{}')
        with open(files[self.path][0], 'rb') as f:
            self.answer(200, f.read(), files[self.path][1])

    def do_POST(self):
        name = self.path[5:] if self.path.startswith('/api/') else ''
        if not self.ours() or not hmac.compare_digest(self.headers.get('X-Launcher', '').encode(), self.secret.encode()):
            self.close_connection = True
            return self.answer(403, b'{"error": "Open the launcher again."}')
        try:
            size = int(self.headers.get('Content-Length') or 0)
            if not 0 <= size <= (ROM_MAX if name == 'rom' else 65536):
                self.close_connection = True
                raise Problem('That file is too big to be the ROM.')
            body = self.rfile.read(size)
            if name == 'rom':
                result = save_rom(body)
            elif name in ACTIONS:
                args = json.loads(body or b'{}')
                result = ACTIONS[name](args if isinstance(args, dict) else {})
                self.asked.set()
            else:
                raise Problem('Unknown request.')
            self.answer(200, json.dumps(result if result is not None else {}).encode())
        except Problem as e:
            self.answer(400, json.dumps({'error': str(e)}).encode())
        except (OSError, ValueError, zipfile.BadZipFile) as e:
            self.answer(500, json.dumps({'error': str(e)}).encode())


class Server(ThreadingHTTPServer):
    allow_reuse_address = not WINDOWS  # There it would let two launchers share the port.


def show(url):
    """The launcher's own window. Returns when it is closed; False if there can be none."""
    try:
        import webview
    except ImportError:
        return False
    try:
        webview.create_window('Super Mario Biome', url, width=1120, height=780, min_size=(480, 500))
        Handler.window = True
        webview.start(gui='edgechromium' if WINDOWS else None)
        return True
    except Exception:  # No web view on this computer.
        traceback.print_exc()
        Handler.window = False
        return False


def main():
    os.makedirs(own('backups'), exist_ok=True)
    os.makedirs(GAME, exist_ok=True)
    try:
        server = Server(('127.0.0.1', PORT), Handler)
    except OSError as e:
        try:  # Most likely it is open already.
            with open(own('address'), encoding='utf-8') as f:
                url = f.read()
            socket.create_connection(('127.0.0.1', PORT), 2).close()
        except OSError:
            sys.exit('The launcher cannot use port %d: %s' % (PORT, e))
        return show(url) or webbrowser.open(url)
    Handler.secret = secrets.token_urlsafe(24)
    url = 'http://127.0.0.1:%d/#%s' % (PORT, Handler.secret)  # After the #, so it is never in a request or a log.
    write(own('address'), url.encode())  # Only this user can read it.
    threading.Thread(target=server.serve_forever, daemon=True).start()
    if os.environ.get('SMW_LAUNCHER_SMOKE'):  # For the builds: does the page come up and ask its first question?
        threading.Thread(target=lambda: os._exit(0 if Handler.asked.wait(60) else 1), daemon=True).start()
    if os.environ.get('SMW_LAUNCHER_QUIET') or not show(url):
        if not os.environ.get('SMW_LAUNCHER_QUIET'):
            webbrowser.open(url)
        try:
            threading.Event().wait()
        except KeyboardInterrupt:
            pass


if __name__ == '__main__':
    if sys.argv[1:2] == ['--restool']:
        restool(*sys.argv[2:])
    else:
        main()
