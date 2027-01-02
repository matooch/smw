#!/usr/bin/env python3
"""The launcher (ticket 310): python3 launcher/launcher.py opens a page in the browser that installs, updates and starts
the game, and looks after worlds, servers and settings. Standard library only.

The page talks to this program on 127.0.0.1, with a secret made at each start, so no other website or computer can use
it. Its own files (servers, backups, the last game's output) are in ~/.smw-launcher, never in the repo.
"""
import hashlib
import hmac
import json
import os
import platform
import re
import secrets
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import webbrowser
import zipfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
HOME = os.environ.get('SMW_LAUNCHER_HOME') or os.path.expanduser('~/.smw-launcher')
PORT = int(os.environ.get('SMW_LAUNCHER_PORT') or 47870)
WINDOWS = platform.system().startswith(('Windows', 'MSYS', 'MINGW', 'CYGWIN'))
PROGRAM = 'smw.exe' if WINDOWS else 'smw'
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


# ---- Work in the background: one job at a time. ----

class Job:
    lock = threading.Lock()
    name, running, ok, lines = '', False, True, []

    @classmethod
    def start(cls, name, steps):
        """steps: commands (lists), run in the game's folder one after another until one fails."""
        with cls.lock:
            if cls.running:
                raise Problem('Wait until this is done: ' + cls.name)
            if playing():
                raise Problem('Close the game first.')
            cls.name, cls.running, cls.ok, cls.lines = name, True, True, []
        threading.Thread(target=cls._run, args=(steps,), daemon=True).start()

    @classmethod
    def _run(cls, steps):
        try:
            for step in steps:
                cls.lines.append('$ ' + ' '.join(step))
                p = subprocess.Popen(step, cwd=GAME, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, text=True, errors='replace')
                for line in p.stdout:
                    cls.lines.append(line.rstrip()[:500])
                    del cls.lines[:-400]
                if p.wait():
                    cls.ok = False
                    cls.lines.append('Stopped: the last command failed (%d).' % p.returncode)
                    break
        except OSError as e:
            cls.ok = False
            cls.lines.append(str(e))
        finally:
            cls.running = False


# ---- Installing and updating ----

def components():
    """What is missing to build the game, and the command that gets it. Only commands without a password are run here."""
    missing = [n for n in (['make', 'gcc', 'sdl2-config'] if WINDOWS else ['make', 'cc', 'sdl2-config']) if not shutil.which(n)]
    command, run = [], False
    if missing and platform.system() == 'Darwin':
        if missing == ['sdl2-config']:
            command, run = ['brew', 'install', 'sdl2'], bool(shutil.which('brew'))
        else:
            command = ['xcode-select', '--install']
            run = True
    elif missing and WINDOWS:
        command = ['pacman', '-S', '--needed', '--noconfirm', 'make', 'mingw-w64-ucrt-x86_64-gcc', 'mingw-w64-ucrt-x86_64-SDL2']
        run = bool(shutil.which('pacman'))
    elif missing:
        for tool, rest in (('apt', ['install', 'build-essential', 'libsdl2-dev']), ('dnf', ['install', 'make', 'gcc', 'SDL2-devel']),
                           ('pacman', ['-S', '--needed', 'base-devel', 'sdl2'])):
            if shutil.which(tool):
                command = ['sudo', tool] + rest
                break
    return {'missing': missing, 'command': ' '.join(command), 'run': run, 'argv': command}


def save_rom(data):
    if len(data) % 1024 == 512:  # An old copier's header.
        data = data[0x200:]
    if hashlib.sha1(data).hexdigest() != ROM_SHA1:
        raise Problem("This isn't an unchanged copy of Super Mario World (USA).")
    write(game('smw.sfc'), data)


def extract_step():
    return [sys.executable, 'assets/restool.py', '-r', game('smw.sfc')]  # It reads other paths from assets/.


def build_step():
    return ['make', '-j%d' % max(1, (os.cpu_count() or 2) - 1), 'smw']


def install():
    if components()['missing']:
        raise Problem('Install the missing components first.')
    rom = os.path.exists(game('smw.sfc'))
    if not rom and not os.path.exists(game('smw_assets.dat')):
        raise Problem('Choose your ROM first.')
    Job.start('Installing the game', ([extract_step()] if rom else []) + [build_step()])


def git(*args):
    try:
        r = subprocess.run(['git', *args], cwd=GAME, capture_output=True, text=True, errors='replace', timeout=60,
                           env={**os.environ, 'GIT_TERMINAL_PROMPT': '0'})
    except (OSError, subprocess.TimeoutExpired) as e:
        raise Problem('git: %s' % e)
    if r.returncode:
        raise Problem(r.stderr.strip() or 'git failed')
    return r.stdout.strip()


def version():
    try:
        return {'id': git('rev-parse', '--short', 'HEAD'), 'date': git('log', '-1', '--format=%cs'), 'branch': git('branch', '--show-current')}
    except Problem:
        return None  # A folder from a ZIP.


def check_update():
    git('fetch', '-q', 'origin', 'main')
    return {'news': git('log', '--no-merges', '--format=%s', '-50', 'HEAD..FETCH_HEAD').splitlines()}


def update():
    if version() is None:
        raise Problem("This folder isn't a git checkout, so it can't update itself.")
    if git('branch', '--show-current') != 'main':
        raise Problem('This folder is on the branch %s. Only main is updated here.' % (git('branch', '--show-current') or '(none)'))
    if components()['missing']:
        raise Problem('Install the missing components first.')
    # --ff-only changes nothing when this folder has work of its own. A new version can need new data from the ROM.
    steps = [['git', 'fetch', 'origin', 'main'], ['git', 'merge', '--ff-only', 'FETCH_HEAD']]
    if os.path.exists(game('smw.sfc')):
        steps.append(extract_step())
    Job.start('Updating the game', steps + [build_step()])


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
        if not os.path.exists(game(PROGRAM)) or not os.path.exists(game('smw_assets.dat')):
            raise Problem('Install the game first.')
        with open(own('game.log'), 'wb') as log:
            g_game = subprocess.Popen([game(PROGRAM)] + args, cwd=GAME, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT)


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
        r = subprocess.run([tool, 'status', '--json'], capture_output=True, timeout=5)
        peers = (json.loads(r.stdout).get('Peer') or {}).values()
    except (OSError, ValueError, subprocess.TimeoutExpired):
        return []
    return sorted(({'name': str(p.get('HostName', ''))[:40], 'host': p['TailscaleIPs'][0]} for p in peers if p.get('Online') and p.get('TailscaleIPs')),
                  key=lambda p: p['name'].lower())


# ---- Settings: smw.ini keeps its comments, order and line endings. ----

def read_settings():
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
    v = version()
    text = '\n'.join(['What happened:', str(what or '').strip()[:4000] or '(nothing written)', '',
                      'Version: %s' % ('%s, %s, %s' % (v['id'], v['date'], v['branch']) if v else 'from a ZIP'),
                      'System: %s %s, %s' % (platform.system(), platform.release(), platform.machine()), '',
                      'The last game, last lines:', *(game_log() or ['(none)'])])
    text = text.replace(os.path.expanduser('~'), '~')
    return re.sub(r'\b\d{1,3}(\.\d{1,3}){3}\b|\b[0-9a-fA-F]{0,4}(:[0-9a-fA-F]{0,4}){3,}\b', '<address>', text)


# ---- The page's questions ----

def state():
    return {
        'version': version(), 'installed': os.path.exists(game(PROGRAM)), 'assets': os.path.exists(game('smw_assets.dat')),
        'rom': os.path.exists(game('smw.sfc')), 'components': components(), 'playing': playing(), 'worlds': worlds(), 'backups': backups(),
        'servers': load_servers(), 'settings': read_settings(), 'links': links(),
        'exit': None if g_game is None or playing() else g_game.returncode,
        'job': {'name': Job.name, 'running': Job.running, 'ok': Job.ok, 'lines': Job.lines[-200:]},
    }


def install_components():
    c = components()
    if not c['run']:
        raise Problem('Run this in a terminal: ' + (c['command'] or 'install a C compiler, make and SDL2'))
    Job.start('Installing components', [c['argv']])


ACTIONS = {
    'state': lambda a: state(),
    'components': lambda a: install_components(),
    'install': lambda a: install(),
    'check': lambda a: check_update(),
    'update': lambda a: update(),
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
        files = {'/': (os.path.join(HERE, 'index.html'), 'text/html; charset=utf-8'), '/icon.png': (game('smw-icon.png'), 'image/png')}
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
            else:
                raise Problem('Unknown request.')
            self.answer(200, json.dumps(result if result is not None else {}).encode())
        except Problem as e:
            self.answer(400, json.dumps({'error': str(e)}).encode())
        except (OSError, ValueError, zipfile.BadZipFile) as e:
            self.answer(500, json.dumps({'error': str(e)}).encode())


class Server(ThreadingHTTPServer):
    allow_reuse_address = not WINDOWS  # There it would let two launchers share the port.


def main():
    os.makedirs(own('backups'), exist_ok=True)
    os.chmod(HOME, 0o700)
    try:
        server = Server(('127.0.0.1', PORT), Handler)
    except OSError as e:
        try:  # Most likely it is open already.
            with open(own('address'), encoding='utf-8') as f:
                url = f.read()
            socket.create_connection(('127.0.0.1', PORT), 2).close()
        except OSError:
            sys.exit('The launcher cannot use port %d: %s' % (PORT, e))
        print('The launcher is open already.')
        return webbrowser.open(url)
    Handler.secret = secrets.token_urlsafe(24)
    url = 'http://127.0.0.1:%d/#%s' % (PORT, Handler.secret)  # After the #, so it is never in a request or a log.
    write(own('address'), url.encode())
    print('The launcher is open in your browser. Keep this window open; Ctrl+C closes the launcher.')
    if not os.environ.get('SMW_LAUNCHER_QUIET'):
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main()
