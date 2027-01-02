"""Run via make -f tests/server.mk test-server with a ROM-inclusive asset pack."""
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time


def start(name):
    folder = root / name
    folder.mkdir(exist_ok=True)
    for item in ('smw_assets.dat', 'smw.ini', 'assets'):
        if not (folder / item).is_symlink():
            (folder / item).symlink_to(Path.cwd() / item)
    args = (['--coop-server', port, '--open-world', '12345', '--players', '2']
            if name == 'server' else ['--coop-join', '127.0.0.1', port])
    log = folder / 'log'
    with log.open('w') as stream:
        proc = subprocess.Popen(['./smw', *args], stdout=stream, stderr=stream,
                                env=dict(os.environ, SMW_DATA_DIR=str(folder),
                                         SMW_OW_SCRIPT=script.get(name, "0"),
                                         SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'))
    running.append((proc, log))
    return log


def expect(log, message):
    for _ in range(300):
        if message in log.read_text():
            return
        time.sleep(.1)
    raise AssertionError(f'{log.parent.name} missing {message}')


def drop_joiners():
    """More connections than the store has places say hello and go. None may keep one."""
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        sock.listen()
        (root / 'hello').mkdir()
        for item in ('smw_assets.dat', 'smw.ini', 'assets'):
            (root / 'hello' / item).symlink_to(Path.cwd() / item)
        proc = subprocess.Popen(['./smw', '--coop-join', '127.0.0.1', str(sock.getsockname()[1])],
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                env=dict(os.environ, SMW_DATA_DIR=str(root / 'hello'),
                                         SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'))
        with sock.accept()[0] as peer:
            hello = b''
            while len(hello) < 5 or len(hello) < 5 + int.from_bytes(hello[1:5], 'little'):
                chunk = peer.recv(1024)
                assert chunk
                hello += chunk
        proc.terminate()
        proc.wait()
    for _ in range(20):
        with socket.create_connection(('127.0.0.1', int(port))) as peer:
            peer.sendall(hello[:29] + os.urandom(32) + hello[61:])
            assert peer.recv(1) == b'\x10'  # Welcome
        time.sleep(.05)
    assert not (root / 'server/saves/profiles.dat').exists()


def stop():
    for proc, log in reversed(running):
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
    server = running[0][0] if running else None
    running.clear()
    if server:
        assert server.returncode == 0


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    running = []
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = str(sock.getsockname()[1])
    try:
        for first, second in [('alice', 'bob'), ('bob', 'alice')]:
            script = {"alice": "1", "bob": "2"} if first == "alice" else {}
            server = start('server')
            expect(server, 'no seat')
            time.sleep(3)  # Nobody plays: the server must still be there after its first state check.
            if first == 'alice':
                drop_joiners()
            if first == 'bob':
                expect(start('other'), 'game is full')
                expect(server, 'was turned away')
            for name in (first, second):
                client = start(name)
                seat = 1 if name == 'alice' else 2
                expect(client, f'as player {seat} of 2')
                expect(server, f'player {seat} is in the world')
            if first == 'alice':
                (root / 'duplicate/saves').mkdir(parents=True)
                shutil.copy(root / 'alice/saves/profile-credential', root / 'duplicate/saves')
                expect(start('duplicate'), 'already connected')
                expect(start('other'), 'game is full')
            expect(client, "states equal")
            for proc, log in running:
                assert "diverged" not in log.read_text()
            assert all(p.poll() is None for p, log in running if log.parent.name in ('server', 'alice', 'bob'))
            stop()
            assert "Open world: saved" in server.read_text()
            world = root / 'server/saves/ow_12345'
            records = subprocess.check_output(
                ['tests/bin/server_save', world / 'world.dat'], text=True)
            players = [list(map(int, row.split())) for row in records.splitlines()]
            regions = {p.name: p.read_bytes() for p in world.glob('r_*.dat')}
            assert all(not (root / name / 'saves/ow_12345/world.dat').exists()
                       for name in ('alice', 'bob'))
            seats = (world / 'seats.dat').read_bytes()
            if first == 'alice':
                assert regions and players[0][0] != players[1][0]
                assert players[0][2:] != players[1][2:]
                saved, edits = players, regions
                original = seats
                (root / 'alice/saves/profile-name').write_text('Renamed')
            else:
                assert seats == original and edits == regions
                for before, after in zip(saved, players):
                    assert before[2:] == after[2:]
                    assert abs(before[0] - after[0]) <= 16
                    assert abs(before[1] - after[1]) <= 32
                assert b'Renamed' in (root / 'server/saves/profiles.dat').read_bytes()
        print('Dedicated server restart, capacity, rename and seat checks passed')
    except BaseException:
        for log in root.glob('*/log'):
            print(log.parent.name, log.read_text()[-1300:])
        raise
    finally:
        stop()
