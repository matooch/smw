"""Ticket 292. Real processes, private data directories and loopback ports only."""
import os
from pathlib import Path
import re
import runpy
import secrets
import socket
import subprocess
import tempfile
import time

root = Path(tempfile.mkdtemp(prefix='smw_access_'))
running = {}
logs = []
secret = secrets.token_hex(16)
wrong = secrets.token_hex(15)
host = '127.0.0.1'


def port():
    with socket.socket() as sock:
        sock.bind((host, 0))
        return sock.getsockname()[1]


game, admin = port(), port()
assert game != admin and 47861 not in (game, admin)


def start(name, password=None, to=game):
    folder = root / name
    saves = folder / 'saves'
    saves.mkdir(parents=True, exist_ok=True)
    for item in ('smw_assets.dat', 'smw.ini', 'assets'):
        if not (folder / item).is_symlink():
            (folder / item).symlink_to(Path.cwd() / item)
    typed = folder / 'typed'
    typed.write_text('')
    env = dict(os.environ, SMW_DATA_DIR=str(folder), SMW_OW_LOG='1', SMW_OW_SPAWN='0',
               SMW_OW_SCRIPT='0', SMW_OW_TYPE=str(typed), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    env.pop('SMW_JOIN_PASSWORD', None)
    if name == 'server':
        args = ['--coop-server', str(game), '--open-world', '12345', '--players', '3', '--admin', str(admin)]
        if password:
            env['SMW_JOIN_PASSWORD'] = password
    else:
        args = ['--coop-join', host, str(to)]
        (saves / 'profile-name').write_text(name)
        if password:
            (saves / f'join-7f000001-{to}').write_text(password)
    log = folder / f'log{len(logs)}'
    logs.append(log)
    with log.open('w') as stream:
        running[name] = subprocess.Popen(['./smw', *args], env=env, stdout=stream, stderr=stream), log


def stop(name):
    proc, _ = running.pop(name)
    proc.terminate()
    proc.wait(5)
    if name == 'server':
        assert proc.returncode == 0


def expect(name, pattern, offset=0):
    proc, log = running[name]
    for _ in range(300):
        if re.search(pattern, log.read_bytes()[offset:].decode(errors='replace')):
            return
        assert proc.poll() is None, name
        time.sleep(.05)
    raise AssertionError(f'{name} missing {pattern} in {root}')


def server(password=None):
    start('server', password)
    expect('server', 'commands on')
    sock = socket.create_connection((host, admin), 5)
    file = sock.makefile('rw', newline='\n')

    def ask(line):
        file.write(line + '\n')
        file.flush()
        return file.readline().strip()

    assert ask((root / 'server/saves/admin-token').read_text().strip()) == 'OK'
    for _ in range(100):
        if 'NOT READY' not in ask('players'):
            break
        time.sleep(.05)
    return ask


os.environ.update(SMW_ADMIN_HOST=host, SMW_ADMIN_PORT=str(admin),
                  SMW_ADMIN_TOKEN_FILE=str(root / 'server/saves/admin-token'))
os.environ.pop('SMW_ADMIN_TOKEN', None)
call = runpy.run_path('tools/smw_mcp.py')['call']


def mcp(tool, **args):
    reply = call({'name': tool, 'arguments': args})
    assert not reply['isError'], reply
    return reply['content'][0]['text']


def packet(sock):
    stream = sock.makefile('rb')
    kind = stream.read(1)
    size = int.from_bytes(stream.read(4), 'little')
    return kind, stream.read(size)


def probe(data, expected):
    with socket.create_connection((host, game), 3) as sock:
        sock.sendall(b'\x01' + len(data).to_bytes(4, 'little') + data)
        kind, reason = packet(sock)
        assert kind == b'\x12' and expected.encode() in reason, expected


try:
    with socket.create_server((host, 0)) as listener:
        listener.settimeout(5)
        start('Probe', to=listener.getsockname()[1])
        with listener.accept()[0] as peer:
            _, hello = packet(peer)
        stop('Probe')
    assert len(hello) == 152 and hello[:4] == b'SMWC'
    protocol = int.from_bytes(hello[4:8], 'little')
    say = server()
    start('Alice')
    expect('Alice', 'player 1 is in the world')
    stop('Alice')
    stop('server')
    (root / 'server/saves/join-password').write_text(secret + '\nignored')
    say = server()
    for version in (protocol - 1, protocol + 1):
        probe(b'SMWC' + version.to_bytes(4, 'little'), 'older')
    probe(hello[:7], 'Invalid hello length')
    probe(hello[:-1], 'Invalid hello length')
    probe(hello + b'x', 'Invalid hello length')
    probe(hello[:119] + b'x' + hello[120:], 'Invalid username')
    probe(hello, 'needs a password')
    probe(hello[:-32] + wrong.encode().ljust(32, b'\0'), 'Wrong password')
    start('Alice', secret)
    expect('Alice', 'player 1 is in the world')
    assert mcp('ban', player='P1') == 'BANNED'
    saves = root / 'server/saves'
    assert (saves / 'bans').stat().st_mode & 0o77 == 0
    expect('Alice', 'Banned from this world')
    stop('Alice')
    probe(hello, 'Banned')
    stop('server')
    (root / 'server/saves/join-password').write_text(wrong)
    say = server(secret)
    start('Alice', secret)
    expect('Alice', 'Banned from this world')
    stop('Alice')
    assert 'Alice' in mcp('bans') and mcp('unban', player='Alice') == 'UNBANNED'
    assert say('bans') == 'NO BANS'
    for i, name in enumerate(('Alice', 'Bob', 'Carol'), 1):
        start(name, secret)
        expect(name, f'player {i} is in the world')
    (root / 'Bob/typed').write_text('kick Alice\n')
    expect('Bob', "THAT IS THE HOST'S")
    assert 'HERE' in say('free Alice yes')
    assert mcp('kick', player='Alice') == 'KICKED'
    expect('Alice', 'Kicked by the host')
    stop('Alice')
    join_offset = running['server'][1].stat().st_size
    start('Alice', secret)
    expect('Alice', 'player 1 is in the world')
    expect('server', 'player 0 is here', join_offset)
    assert '20 TORCH' in say('give Alice torch 20')
    assert '500 COINS' in say('coins Alice 500')
    assert 'ALL SEVEN KEYS' in say('keys Alice')  # Shared progress must still load after FREE.
    assert say('kick P1') == 'KICKED'
    stop('Alice')
    time.sleep(.3)
    assert 'PACK' in mcp('free', player='Alice')
    start('Dana', secret)
    expect('Dana', 'game is full')
    stop('Dana')
    assert mcp('free', player='P1', confirm=True) == 'SEAT FREED'
    join_offset = running['server'][1].stat().st_size
    start('Dana', secret)
    expect('Dana', 'player 1 is in the world')
    # The join message announces a future frame. Wait for the slot to be active.
    expect('server', 'player 0 is here', join_offset)
    coins = say('coins Dana 1')
    assert 'HAVE 1 COINS' in coins, coins
    # Require fresh comparisons from both observers after the replacement joined.
    offsets = {name: running[name][1].stat().st_size for name in ('Bob', 'Carol')}
    for _ in range(5):
        probe(hello[:-32] + wrong.encode().ljust(32, b'\0'), 'Wrong password')
    probe(hello[:-32] + secret.encode(), 'Too many tries')
    for name in ('Bob', 'Carol', 'Dana'):
        expect(name, r'[1-9]\d* states equal', offsets.get(name, 0))
        assert running[name][0].poll() is None
    stop('server')
    save = root / 'server/saves/ow_12345/world.dat'
    record = subprocess.check_output(['tests/bin/server_save', save], text=True).splitlines()[0]
    assert not any(map(int, record.split()[3::2]))

    # An empty server keeps one runnable slot. Clear it, restart and reuse it.
    for name in ('Bob', 'Carol', 'Dana'):
        stop(name)
    say = server(secret)
    assert 'PACK' in say('free Dana')
    assert say('free Dana yes') == 'SEAT FREED'
    stop('server')
    say = server(secret)
    start('Eve', secret)
    expect('Eve', 'player 1 is in the world')
    time.sleep(.4)
    coins = say('coins Eve 1')
    assert 'HAVE 1 COINS' in coins, coins
finally:
    for name in list(running):
        stop(name)
    for log in logs:
        text = log.read_text(errors='replace')
        assert secret not in text and wrong not in text
        assert 'diverged' not in text, log
print('Server access, guest refusal, seat reset and password secrecy passed. 0 divergences.')
