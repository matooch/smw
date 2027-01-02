#!/usr/bin/env python3
"""Ticket 310: the launcher's parts that can lose or leak something. In temporary folders, without ROM or network."""
import hashlib
import http.client
import http.server
import importlib.util
import io
import json
import os
import sys
import tempfile
import threading
import time
import zipfile

tmp = tempfile.TemporaryDirectory()
os.environ['SMW_LAUNCHER_HOME'] = os.path.join(tmp.name, 'home')
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location('launcher', os.path.join(os.path.dirname(__file__), '..', 'launcher', 'launcher.py'))
L = importlib.util.module_from_spec(spec)
spec.loader.exec_module(L)
os.makedirs(L.own('backups'))
os.makedirs(L.game('saves', 'ow_5', 'deep'))


def refused(f, *args):
    try:
        f(*args)
    except L.Problem:
        return
    raise AssertionError('not refused: %s%r' % (f.__name__, args))


def put(path, text):
    with open(path, 'w', newline='') as f:
        f.write(text)


def get(path):
    with open(path, newline='') as f:
        return f.read()


# Installing and updating from a made-up GitHub: this stands in for restool.py and the program.
def version(name, tool, rom=b'r' * 0x80000):
    z = io.BytesIO()
    with zipfile.ZipFile(z, 'w') as f:
        for n, text in ((L.PROGRAM, name), ('smw.ini', '[Graphics]\nWindowScale = 3\n'), ('assets/restool.py', tool), ('version.json', json.dumps({'version': name, 'launcher': 1}))):
            f.writestr('smw/' + n, text)
    return z.getvalue()


class GitHub(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        me = 'http://127.0.0.1:%d' % self.server.server_address[1]
        body = offer[1] if self.path == '/zip' else json.dumps([  # The newest one isn't there for this system yet.
            {'tag_name': 'v9', 'html_url': me, 'assets': [{'name': 'game-other.zip', 'digest': 'sha256:0'}]},
            {'tag_name': offer[0], 'html_url': me, 'assets': [{'name': L.PACKAGE, 'browser_download_url': me + '/zip', 'size': len(offer[1]),
                                                               'digest': 'sha256:' + offer[2]}]}]).encode()
        self.send_response(200)
        self.end_headers()
        self.wfile.write(body)


def update(name, tool, digest=None):
    data = version(name, tool)
    offer[:] = [name, data, digest or hashlib.sha256(data).hexdigest()]
    L.install()
    for _ in range(200):
        if not L.Job.running:
            return L.Job.ok
        time.sleep(.05)
    raise AssertionError('the update hangs: ' + L.Job.note)


offer = []
github = http.server.ThreadingHTTPServer(('127.0.0.1', 0), GitHub)
threading.Thread(target=github.serve_forever, daemon=True).start()
L.RELEASES = 'http://127.0.0.1:%d/latest' % github.server_address[1]
TOOL = "import sys, hashlib\nopen('smw_assets.dat', 'w').write('%s ' + hashlib.sha1(open(sys.argv[2], 'rb').read()).hexdigest())\n"
refused(L.install)  # No ROM yet.
put(L.game('smw.sfc'), 'rom')
assert update('v1', TOOL % 'one'), L.Job.note
assert L.installed()['version'] == 'v1' and os.access(L.game(L.PROGRAM), os.X_OK) and get(L.game('smw_assets.dat')).startswith('one ')
put(L.game('smw.ini'), '[Graphics]\nWindowScale = 5\n')
assert not update('v2', TOOL % 'two', '0' * 64) and 'damaged' in L.Job.note
assert not update('v2', "raise Exception('strange rom')") and 'strange rom' in L.Job.note, L.Job.note
assert L.installed()['version'] == 'v1' and get(L.game('smw_assets.dat')).startswith('one ')
assert update('v2', TOOL % 'two'), L.Job.note
assert L.installed()['version'] == 'v2' and get(L.game('smw_assets.dat')).startswith('two ') and 'WindowScale = 5' in get(L.game('smw.ini'))
assert sorted(os.listdir(L.HOME)) == ['backups', 'game'], os.listdir(L.HOME)
os.unlink(L.game('smw.sfc'))
github.shutdown()

# Worlds: backup, change, restore, and the state before the restore is in a backup too.
put(L.game('saves', 'ow_5', 'world.dat'), 'one')
put(L.game('saves', 'ow_5', 'deep', 'x'), 'deep')
put(L.game('saves', 'ow_5', 'name.txt'), 'My <b>world')
first = L.backup('ow_5')
put(L.game('saves', 'ow_5', 'world.dat'), 'two')
L.restore(first)
assert get(L.game('saves', 'ow_5', 'world.dat')) == 'one' and get(L.game('saves', 'ow_5', 'deep', 'x')) == 'deep'
second = next(b['file'] for b in L.backups() if b['file'] != first)
L.restore(second)
assert get(L.game('saves', 'ow_5', 'world.dat')) == 'two'
removed = L.remove_world('ow_5')
assert L.worlds() == []
L.restore(removed)
assert [(w['id'], w['name']) for w in L.worlds()] == [('ow_5', 'My <b>world')]
assert os.listdir(L.game('saves')) == ['ow_5'], os.listdir(L.game('saves'))
# A damaged backup leaves the world alone.
put(L.own('backups', 'ow_5-20270101-000000.zip'), 'junk')
try:
    L.restore('ow_5-20270101-000000.zip')
    raise AssertionError('junk restored')
except L.zipfile.BadZipFile:
    pass
assert get(L.game('saves', 'ow_5', 'world.dat')) == 'two' and os.listdir(L.game('saves')) == ['ow_5']
for bad in ('..', 'ow_5/..', '../ow_5', 'ow_', 'ow_6', '', None, 5):
    refused(L.world, bad)
    refused(L.restore, bad)

# The ROM: only the right one is kept; a copier's header goes.
refused(L.save_rom, b'x' * 0x80000)
assert not os.path.exists(L.game('smw.sfc'))
rom = b'r' * 0x80000
L.ROM_SHA1 = hashlib.sha1(rom).hexdigest()
L.save_rom(b'h' * 0x200 + rom)
assert get(L.game('smw.sfc')) == rom.decode()

# Settings: everything else in the file stays as it is, line endings too.
ini = '[General]\r\n# HurtVillagers\r\nHurtVillagers = 1\r\n[Graphics]\r\n#LinearFiltering = 0\r\nWindowScale = 3\r\n[KeyMap]\r\nWindowScale = Ctrl+w\r\n'
put(L.game('smw.ini'), ini)
L.set_setting('WindowScale', '5')
assert get(L.game('smw.ini')) == ini.replace('WindowScale = 3', 'WindowScale = 5')
L.set_setting('LinearFiltering', '1')
L.set_setting('EnableAudio', '0')
now = {s['key']: s['value'] for s in L.read_settings()}
assert (now['WindowScale'], now['LinearFiltering'], now['EnableAudio'], now['HurtVillagers']) == ('5', '1', '0', '1')
refused(L.set_setting, 'WindowScale', '5\nShader = x')
refused(L.set_setting, 'Shader', 'x')

# What reaches the game's command line.
assert L.arguments({'kind': 'world', 'world': 'ow_5'}) == ['--open-world', '5']
assert L.arguments({'kind': 'host', 'world': 'ow_5'}) == ['--coop-host', '', '47861', '--simultaneous', '--open-world', '5']
assert L.arguments({'kind': 'join', 'host': 'fd7a::1', 'port': '47861'}) == ['--coop-join', 'fd7a::1', '47861']
for host, port in (('--config', 1), ('a b', 1), ('a\n', 1), ('', 1), ('a', 0), ('a', 65536), ('a', 'x')):
    refused(L.address, host, port)

# Servers.
L.add_server('Home', 'a.example', 1)
L.add_server(' New  name ', 'a.example', '1')
assert L.load_servers() == [{'name': 'New name', 'host': 'a.example', 'port': '1'}]
L.remove_server('a.example', '1')
assert L.load_servers() == []

# A report names no address and no home folder.
put(L.own('game.log'), 'joined 192.168.0.9 from %s/smw, fd7a:115c:a1e0::1\n' % os.path.expanduser('~'))
text = L.report('It broke')
assert 'It broke' in text and '192.168' not in text and 'fd7a' not in text and os.path.expanduser('~') not in text

# The page's door: no secret, a wrong one, or another host name gets nothing.
server = L.Server(('127.0.0.1', 0), L.Handler)
L.Handler.secret = 'right'
threading.Thread(target=server.serve_forever, daemon=True).start()
port = server.server_address[1]


def post(path, secret, host=None, body='{}'):
    c = http.client.HTTPConnection('127.0.0.1', port, timeout=5)
    c.request('POST', path, body, {'X-Launcher': secret, 'Host': host or '127.0.0.1:%d' % port})
    r = c.getresponse()
    return r.status, json.loads(r.read())


assert post('/api/server-add', '')[0] == 403
assert post('/api/server-add', 'wrong')[0] == 403
assert post('/api/server-add', 'right', 'evil.example:%d' % port)[0] == 403
assert post('/api/server-add', 'right', body='{"host": "-x", "port": 1}')[0] == 400
assert post('/api/nothing', 'right')[0] == 400
assert post('/api/server-add', 'right', body='{"host": "b.example", "port": 2}') == (200, {})
assert L.load_servers()[0]['host'] == 'b.example'
server.shutdown()
server.server_close()
tmp.cleanup()
print('ok')
