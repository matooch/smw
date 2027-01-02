"""Ticket 260: commands, PvP and the MCP server against a real dedicated server with two players.
Run via make -f tests/server.mk test-server, with a ROM-inclusive asset pack."""
import json
import os
from pathlib import Path
import queue
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time

root = Path(tempfile.mkdtemp(prefix='smw_commands_'))
running = {}


def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return str(s.getsockname()[1])


port, admin = free_port(), free_port()


def start(name, to=None, **extra):
    folder = root / name
    (folder / 'saves').mkdir(parents=True, exist_ok=True)
    for item in ('smw_assets.dat', 'smw.ini', 'assets'):
        if not (folder / item).is_symlink():
            (folder / item).symlink_to(Path.cwd() / item)
    if name != 'server':
        (folder / 'saves/profile-name').write_text(name)
    args = (['--coop-server', port, '--open-world', '12345', '--players', '6', '--admin', admin]
            if name == 'server' else ['--coop-join', '127.0.0.1', to or port])
    env = dict(os.environ, SMW_DATA_DIR=str(folder), SMW_OW_LOG='1', SMW_OW_SPAWN='0', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', **extra)
    log = folder / 'log'
    running[name] = (subprocess.Popen(['./smw', *args], stdout=log.open('a'), stderr=subprocess.STDOUT, env=env), log)


def stop(name):
    proc, _ = running.pop(name)
    proc.terminate()
    proc.wait(20)


def expect(name, pattern, seconds=30):
    for _ in range(seconds * 10):
        if re.search(pattern, running[name][1].read_text(errors='replace')):
            return
        time.sleep(.1)
    raise AssertionError(f'{name} missing {pattern}')


class Admin:
    def __init__(self, token):
        self.sock = socket.create_connection(('127.0.0.1', int(admin)), 10)
        self.file = self.sock.makefile('rw', newline='\n')
        self.hello = self.ask(token)

    def ask(self, line):
        try:
            self.file.write(line + '\n')
            self.file.flush()
            return self.file.readline().strip()
        except ConnectionError:
            return ''


def slow_road(delay):
    """A port whose way to the server takes this many seconds each way."""
    entry = socket.create_server(('127.0.0.1', 0))

    def carry(a, b):
        line = queue.Queue()

        def out():
            while True:
                due, data = line.get()
                time.sleep(max(0, due - time.monotonic()))
                try:
                    b.sendall(data) if data else b.shutdown(socket.SHUT_WR)
                except OSError:
                    return
                if not data:
                    return
        threading.Thread(target=out, daemon=True).start()
        while True:
            try:
                data = a.recv(1 << 16)
            except OSError:
                data = b''
            line.put((time.monotonic() + delay, data))
            if not data:
                return

    def serve():
        near = entry.accept()[0]
        far = socket.create_connection(('127.0.0.1', int(port)))
        threading.Thread(target=carry, args=(near, far), daemon=True).start()
        threading.Thread(target=carry, args=(far, near), daemon=True).start()
    threading.Thread(target=serve, daemon=True).start()
    return str(entry.getsockname()[1])


def fight():
    """Dora and Eve swing swords at each other. Eve is so far away that commands reach her after their frame."""
    for name in ('Alice', 'Bob', 'Carol'):
        stop(name)
    log = running['server'][1]
    say('pvp off')
    time.sleep(1)
    hits = lambda: log.read_text(errors='replace').count('ow pvp')
    earlier = hits()  # PvP was on until now.
    # What she digs up on the way may take the second place in her pack, so the sword is in the second or the third.
    swings = '1,0,2,4 1,0,b,14 -1,0,b,14 1,0,3,4 1,0,b,14 -1,0,b,14 ' * 100
    start('Dora', SMW_OW_SCRIPT='29', SMW_OW_AIM=swings)
    start('Eve', to=slow_road(.6), SMW_OW_SCRIPT='0')
    expect('Eve', 'player [1-6] is in the world')
    expect('Dora', 'player [1-6] is in the world')
    names = say('players')
    assert '"Dora"' in names and '"Eve"' in names, names
    say('time day')
    say('tp dora 900')
    assert 'SWORD' in say('give dora iron sword'), names
    time.sleep(1)
    say('tp eve dora')
    time.sleep(4)
    assert hits() == earlier, 'hurt with PvP off'
    assert say('pvp on') == 'PVP IS ON'
    say('heal eve')
    for _ in range(300):
        if hits() > earlier:
            break
        time.sleep(.1)
    assert hits() > earlier, 'nobody hurt with PvP on'
    for i in range(6):
        say(f'coins eve {i + 1}')
    time.sleep(5)
    late = re.findall(r'(\d+) rollbacks', running['Eve'][1].read_text(errors='replace'))
    assert late and max(map(int, late)) > 0, 'nothing reached Eve late'
    for name in ('Dora', 'Eve', 'server'):
        proc, out = running[name]
        assert proc.poll() is None and 'diverged' not in out.read_text(errors='replace'), name
    expect('Eve', r'[1-9]\d* states equal')


def places(say):
    return {m[0]: (int(m[1]), int(m[2])) for m in re.findall(r'"(\w+)" AT COLUMN (-?\d+) ROW (\d+)', say('PLAYERS'))}


try:
    start('server')
    expect('server', 'commands on 127.0.0.1')
    token = (root / 'server/saves/admin-token').read_text().strip()
    assert os.stat(root / 'server/saves/admin-token').st_mode & 0o77 == 0
    assert Admin('0' * 64).hello == ''  # A wrong token gets nothing.
    a = Admin(token)
    assert a.hello == 'OK'
    say = a.ask
    time.sleep(1)
    assert 'NOBODY IS PLAYING' in say('PLAYERS'), say('PLAYERS')
    assert say('pvp on') == 'PVP IS ON'  # Settings need no players.
    assert say('pvp off') == 'PVP IS OFF'
    assert 'WHICH PLAYER' in say('give alice torch 20')
    start('Alice', SMW_OW_SCRIPT='0')
    expect('Alice', 'player 1 is in the world')
    start('Bob', SMW_OW_SCRIPT='0')
    expect('Bob', 'player 2 is in the world')
    assert say('give alice torch 20') == 'P1 "Alice": 20 TORCH'
    assert '3 COPPER SWORD' in say('give P2 copper sword 3')
    assert 'WHICH PLAYER' in say('give carol torch 20')
    assert 'NOTHING IS CALLED' in say('give alice zzz')
    assert '500 COINS' in say('coins bob 500')
    assert say('difficulty hard') == 'DIFFICULTY HARD'
    assert say('time day') == 'DAY'
    assert 'GOOMBA' in say('spawn alice goomba 2')
    assert 'COLUMN' in say('tp alice 900')
    time.sleep(1)
    assert abs(places(say)['Alice'][0] - 900) < 3, say('players')
    assert 'COLUMN' in say('tp bob to alice')
    time.sleep(1)
    p = places(say)
    assert abs(p['Alice'][0] - p['Bob'][0]) < 3, p
    # The same through MCP, as an agent would.
    mcp = subprocess.run([sys.executable, 'tools/smw_mcp.py'], text=True, capture_output=True, timeout=60,
                         env=dict(os.environ, SMW_ADMIN_PORT=admin, SMW_ADMIN_TOKEN=token), input='\n'.join(json.dumps(m) for m in [
        {'jsonrpc': '2.0', 'id': 1, 'method': 'initialize', 'params': {'protocolVersion': '2025-06-18', 'capabilities': {}, 'clientInfo': {'name': 't', 'version': '1'}}},
        {'jsonrpc': '2.0', 'method': 'notifications/initialized'},
        {'jsonrpc': '2.0', 'id': 2, 'method': 'tools/list'},
        {'jsonrpc': '2.0', 'id': 3, 'method': 'tools/call', 'params': {'name': 'give_item', 'arguments': {'player': 'Bob', 'item': 'torch', 'count': 5}}},
        {'jsonrpc': '2.0', 'id': 4, 'method': 'tools/call', 'params': {'name': 'set_pvp', 'arguments': {'on': True}}},
        {'jsonrpc': '2.0', 'id': 5, 'method': 'tools/call', 'params': {'name': 'give_item', 'arguments': {'player': 'Bob\nKEYS', 'item': 'torch'}}},
    ]) + '\n')
    out = {m['id']: m for m in map(json.loads, mcp.stdout.splitlines())}
    assert out[1]['result']['protocolVersion'] == '2025-06-18' and len(out[2]['result']['tools']) > 8, mcp
    assert out[3]['result']['content'][0]['text'] == 'P2 "Bob": 5 TORCH', out[3]
    assert out[4]['result']['content'][0]['text'] == 'PVP IS ON', out[4]
    assert out[5]['result']['isError'], out[5]
    # Raid, boss, and someone who arrives later: all of it must come out the same everywhere.
    assert 'COLUMN' in say('tp alice village')
    time.sleep(1)
    assert 'DUSK' in say('raid alice')
    assert 'HERE COMES' in say('boss bob iggy'), say('boss bob iggy')
    say('spawn alice koopa 3')  # On its way while Carol loads.
    start('Carol', SMW_OW_SCRIPT='0')
    for i in range(12):
        assert say(f'coins alice {i + 1}').startswith('P1')
    expect('Carol', 'player 3 is in the world')
    say('give carol torch 7')
    time.sleep(8)
    for name in ('Alice', 'Bob', 'Carol'):
        expect(name, r'[1-9]\d* states equal')
    for name, (proc, log) in running.items():
        assert proc.poll() is None and 'diverged' not in log.read_text(errors='replace'), name
    fight()
    # PvP outlives a restart of the server.
    for name in list(running):
        stop(name)
    start('server')
    expect('server', 'commands on 127.0.0.1.*[\\s\\S]*commands on')
    admin_again = Admin(token)
    for _ in range(100):  # It answers before the world is loaded.
        if 'PVP ON' in admin_again.ask('PLAYERS'):
            break
        time.sleep(.2)
    else:
        raise AssertionError('PvP was lost in the restart')
    print('Server commands, MCP, PvP setting and late arrival checks passed')
except BaseException:
    for name, (proc, log) in running.items():
        print('==', name, proc.poll(), log.read_text(errors='replace')[-1200:])
    raise
finally:
    for proc, _ in running.values():
        proc.terminate()
