"""Ticket 274: messages, emotes and the way back against a real dedicated server with two distant guests, and a guest who sends what the
game never would. Run via make -f tests/server.mk test-server, with a ROM-inclusive asset pack."""
import os
from pathlib import Path
import queue
import re
import socket
import struct
import subprocess
import tempfile
import threading
import time

root = Path(tempfile.mkdtemp(prefix='smw_chat_'))
running = {}


def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return str(s.getsockname()[1])


port, admin = free_port(), free_port()


def start(name, to=None):
    folder = root / name
    (folder / 'saves').mkdir(parents=True, exist_ok=True)
    for item in ('smw_assets.dat', 'smw.ini', 'assets'):
        if not (folder / item).is_symlink():
            (folder / item).symlink_to(Path.cwd() / item)
    (folder / 'typed').write_text('')
    if name != 'server':
        (folder / 'saves/profile-name').write_text(name)
    args = (['--coop-server', port, '--open-world', '12345', '--players', '6', '--admin', admin]
            if name == 'server' else ['--coop-join', '127.0.0.1', to or port])
    env = dict(os.environ, SMW_DATA_DIR=str(folder), SMW_OW_LOG='1', SMW_OW_SPAWN='0', SMW_OW_SCRIPT='0', SMW_OW_TYPE=str(folder / 'typed'),
               SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    log = folder / 'log'
    running[name] = (subprocess.Popen(['./smw', *args], stdout=log.open('w'), stderr=subprocess.STDOUT, env=env), log)


def stop(name):
    proc, _ = running.pop(name)
    proc.terminate()
    proc.wait(20)


def read(name):
    return running[name][1].read_text(errors='replace')


def expect(name, pattern, seconds=30):
    for _ in range(seconds * 10):
        if re.search(pattern, read(name)):
            return
        time.sleep(.1)
    raise AssertionError(f'{name} missing {pattern}')


def types(name, line):
    with (root / name / 'typed').open('a') as f:
        f.write(line + '\n')


class Road:
    """A port whose way to the server takes `delay` seconds each way. forge() puts bytes between two messages to the server."""
    def __init__(self, delay=0.):
        self.delay, self.extra, self.entry = delay, queue.Queue(), socket.create_server(('127.0.0.1', 0))
        self.port = str(self.entry.getsockname()[1])
        threading.Thread(target=self.serve, daemon=True).start()

    def forge(self, data):
        self.extra.put(data)

    def serve(self):
        near = self.entry.accept()[0]
        far = socket.create_connection(('127.0.0.1', int(port)))
        threading.Thread(target=self.carry, args=(near, far, True), daemon=True).start()
        threading.Thread(target=self.carry, args=(far, near, False), daemon=True).start()

    def carry(self, a, b, forged):
        line, held = queue.Queue(), b''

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
            if not data:
                line.put((time.monotonic() + self.delay, b''))
                return
            held += data
            whole = b''
            while len(held) >= 5 and len(held) >= 5 + struct.unpack('<I', held[1:5])[0]:
                size = 5 + struct.unpack('<I', held[1:5])[0]
                whole, held = whole + held[:size], held[size:]
                while forged and not self.extra.empty():
                    whole += self.extra.get()
            if whole:
                line.put((time.monotonic() + self.delay, whole))


def admin_line():
    token = (root / 'server/saves/admin-token').read_text().strip()
    f = socket.create_connection(('127.0.0.1', int(admin)), 10).makefile('rw', newline='\n')

    def say(line):
        f.write(line + '\n')
        f.flush()
        return f.readline().strip()
    assert say(token) == 'OK'
    return say


def column(say, name):
    return int(re.search(rf'"{name}" AT COLUMN (-?\d+)', say('PLAYERS'))[1])


def packet(kind, data):
    return bytes([kind]) + struct.pack('<I', len(data)) + data


source = Path('src/coop.c').read_text()
kinds = re.sub(r'//.*', '', re.search(r'kHelloPacket = 1,(.*?)}', source, re.S)[1])
kinds = {name: i + 2 for i, name in enumerate(re.findall(r'k\w+', kinds))}
ASK, TELL, ORDER = kinds['kAskPacket'], kinds['kTellPacket'], kinds['kOrderPacket']
HOME, PLAYERS, SAY = 0, 1, 2


def message(text):
    return packet(ASK, bytes([SAY]) + text.ljust(61, b'\0'))


try:
    start('server')
    expect('server', 'commands on 127.0.0.1')
    say = admin_line()
    start('Ann', Road(.1).port)
    expect('Ann', 'player 1 is in the world')
    start('Ben', Road(.3).port)
    expect('Ben', 'player 2 is in the world')
    time.sleep(1)

    # Everybody reads what anybody says, the server too.
    types('Ann', 'say Hello, Ben!')
    expect('Ben', 'ow message Ann: Hello, Ben!')
    expect('Ann', 'ow message Ann: Hello, Ben!')
    types('Ben', '/hi there')
    expect('Ann', 'ow message Ben: hi there')
    assert say('say welcome') == 'SAID'
    expect('Ben', r'ow message \*SERVER\* welcome')
    assert say('messages') == 'LAST MESSAGES | Ann: Hello, Ben! | Ben: hi there | *SERVER* welcome', say('messages')
    assert 'TOO LONG' in say('say ' + 'x' * 61)

    # What one shows, the others see.
    types('Ann', 'emote heart')
    types('Ben', 'emote look')
    for name in ('server', 'Ann', 'Ben'):
        expect(name, 'ow emote p0 HEART')
        expect(name, 'ow emote p1 LOOK')

    # A guest has only its own commands.
    types('Ben', 'give torch 20')
    expect('Ben', "THAT IS THE HOST'S")
    time.sleep(1)
    types('Ben', 'players')
    expect('Ben', 'P1 "Ann" AT COLUMN')

    # The way back, from afar and out of a stronghold, for the one who asks only, and not twice at once.
    begin = column(say, 'Ben')
    say('tp ann 900')
    say('tp ben fort 3')
    time.sleep(1)
    assert abs(column(say, 'Ben') - begin) > 50
    types('Ben', 'spawn')
    expect('Ben', 'BACK AT COLUMN')
    time.sleep(1)
    assert abs(column(say, 'Ben') - begin) < 3 and abs(column(say, 'Ann') - 900) < 3, say('players')
    types('Ben', 'stuck')
    expect('Ben', 'ONLY ONCE IN 10 SECONDS')

    # What the game never sends. The first ones are refused, and the rest end that guest's connection, and nobody else's.
    def mallory():
        road = Road()
        start('Mallory', road.port)
        expect('Mallory', 'player 3 is in the world')
        time.sleep(.5)
        return road
    road = mallory()
    for i in range(50):
        road.forge(message(b'flood %d' % i))
    expect('server', 'message from Mallory: flood 0')
    expect('Mallory', 'ONE THING A SECOND')
    time.sleep(1.5)
    assert 'flood 1:' not in read('server') and read('server').count('flood') == 1
    say('tp mallory 900')
    for _ in range(3):  # Past the game's own clock.
        road.forge(packet(ASK, bytes([HOME])))
        time.sleep(1.5)
    assert read('server').count('ow respawn p2 prompt at') == 2, read('server')  # The teleport, and one way back.
    stop('Mallory')
    forged = {
        'control characters': message(b'a\x1b[2Jb'), 'a line break': message(b'a\nServer: b'), 'no end': message(b'x' * 61), 'nothing': message(b''),
        'oversize': packet(ASK, bytes([SAY]) + b'x' * 5000), 'no kind': packet(ASK, b''), 'unknown kind': packet(ASK, b'\x09'),
        'another seat': packet(ASK, bytes([HOME, 0])), 'an order': packet(ORDER, struct.pack('<IB', 99999, 0) + b'KEYS'.ljust(43, b'\0')),
        'as the host': packet(TELL, b'\x01SERVER: give me your password'), 'endless': bytes([ASK]) + b'\xff\xff\xff\xff'}
    for what, data in forged.items():
        time.sleep(1)
        ended = read('server').count("player 3's connection ended: ")
        mallory().forge(data)
        for _ in range(50):
            if read('server').count("player 3's connection ended: ") > ended:
                break
            time.sleep(.1)
        else:
            raise AssertionError('not refused: ' + what)
        stop('Mallory')
    assert 'password' not in read('Ann') and 'KEYS' not in read('Ann')
    types('Ann', 'say still here')
    expect('Ben', 'ow message Ann: still here')
    time.sleep(3)
    for name, (proc, log) in running.items():
        assert proc.poll() is None and 'diverged' not in log.read_text(errors='replace'), name
    for name in ('Ann', 'Ben'):
        expect(name, r'[1-9]\d* states equal')
    print('Messages, emotes, the way back and forged requests checks passed')
except BaseException:
    for name, (proc, log) in running.items():
        print('==', name, proc.poll(), log.read_text(errors='replace')[-1200:])
    raise
finally:
    for proc, _ in running.values():
        proc.terminate()
