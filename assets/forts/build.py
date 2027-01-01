#!/usr/bin/env python3
"""Checks the stronghold room files in this folder and writes src/ow_fort_data.h.

  build.py            check every file, then write the header
  build.py --check    check, and fail if the header is out of date
  build.py FILE       check one file only

The checks are STRONGHOLDS.md section 2.3: sizes and letters, openings that line up, a careful player who can always still
reach the boss and the way out, and an expert who cannot get past a room without its parts. It is a search over tiles: it
knows nothing about enemies, timers or exact physics.
"""
import glob
import heapq
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
HEADER = os.path.join(HERE, '..', '..', 'src', 'ow_fort_data.h')
ENEMIES = {'goomba': 0x0F, 'paragoomba': 0x10, 'sumo': 0x9A, 'cheep': 0x15, 'parakoopa': 0x09, 'boo': 0x37, 'drybones': 0x30, 'bonybeetle': 0x31}  # SMW sprite ids.
CHESTS = {'key': 0, 'supply': 1, 'reward': 2}
HOSTS = ('bigboo', 'captain', 'cloudguy', 'swarm')  # Whoever fights in a hall of his own, right before the vault.
TWO_HIGH = {'door', 'lock', 'gate', 'hatch', 'order'}
KINDS = {'switch': 'Switch', 'block': 'Block', 'door': 'Door', 'lock': 'Lock', 'push': 'Push', 'timed': 'Timed',
         'chest': 'Chest', 'lantern': 'Lantern', 'exit': 'Exit', 'pipe': 'Pipe', 'gate': 'Gate', 'boss': 'Boss',
         'enemy': 'Enemy', 'cap': 'Cap', 'raft': 'Raft', 'beat': 'Beat', 'lift': 'Lift',
         'lamp': 'Lamp', 'shy': 'Shy', 'ghost': 'Ghost', 'hatch': 'Hatch', 'order': 'Order', 'start': 'Start', 'portrait': 'Portrait', 'ring': 'Ring',
         'crusher': 'Crusher', 'plate': 'Plate', 'guard': 'Guard', 'bigboo': 'BigBoo', 'captain': 'Captain', 'cloudguy': 'CloudGuy', 'swarm': 'Swarm', 'bell': 'Bell', 'note': 'Note'}
ALIASES = {'valve': 'switch', 'passage': 'hatch', 'false': 'hatch', 'torch': 'lamp'}
RAFT = 3  # Cells wide, lifts too.
CLOCK = 65520  # The room's clock starts over here (ow_fort.c).
NO_CHANNEL = 4
TORCH = 4  # The channel of torches that burn for good, and of the door they open: on once all of the room's burn (kFortTorch in ow_fort.h).
KEY = 255  # A lava's start column: it starts with the key.
LAVA_REST = 240  # Frames it stays at its top row before it drains (kFortLavaRest in ow_fort.h).
LIGHT = 25  # A lamp's radius squared, in cells (kFortLight in ow_fort.h).
OPEN = '.o'   # Air and a coin.
GROUPS = ('cap', 'beat', 'lift')
BARE = '#?' + OPEN  # A coin block is as solid as a wall.
LIMITS = {'push': 8, 'lock': 4, 'chest': 2, 'enemy': 6}  # Per room.
APRON_ROWS = 5  # The entrance opens on this many rows of clear air (ow_fort.c).


class Bad(Exception):
    pass


class Part:
    """x, y: sheet cell, the bottom one of a two-high part. a, b, c: see OwFortPart in ow_fort.h."""
    def __init__(self, kind, room, x, y, channel=0, a=0, b=0, c=0):
        self.kind, self.room, self.x, self.y, self.channel, self.a, self.b, self.c = kind, room, x, y, channel, a, b, c


class Room:
    def __init__(self, n, x, y, w, h, name):
        self.n, self.x, self.y, self.w, self.h, self.name = n, x, y, w, h, name
        self.decl, self.map, self.parts = {}, [], []
        self.water = None  # (channel, top row while it is off, while it is on, in the finished room), sheet rows.
        self.lava = None  # (channel, frames per row, first top row, last top row, start column or KEY), sheet cells.

    def cells(self):
        for y in range(self.y, self.y + self.h):
            for x in range(self.x, self.x + self.w):
                yield x, y


class Fort:
    pass


def parse(text, name):
    fort, room, in_map = None, None, False
    for number, line in enumerate(text.splitlines(), 1):
        where = '%s:%d: ' % (name, number)
        if in_map:
            if line == 'end':
                in_map = False
            else:
                room.map.append(line)
            continue
        words = re.sub(r'(^|\s)#.*', '', line).split()
        if not words:
            continue
        if words[0] == 'fort':
            m = re.fullmatch(r'fort (\d+) (\w+) (\d+)x(\d+)', ' '.join(words))
            if not m or fort:
                raise Bad(where + 'expected one "fort N name WxH"')
            fort = Fort()
            fort.n, fort.name, fort.w, fort.h, fort.rooms = int(m[1]), m[2], int(m[3]), int(m[4]), []
        elif words[0] == 'room':
            m = re.match(r'\s*room (\d+) at (\d+),(\d+) (\d+)x(\d+) "(.*)"', line)
            if not m or not fort:
                raise Bad(where + 'expected "room N at X,Y WxH "Name""')
            room = Room(*map(int, m.groups()[:5]), m[6])
            if room.n != len(fort.rooms) + 1:
                raise Bad(where + 'rooms are numbered 1, 2, 3 in the order they are played')
            fort.rooms.append(room)
        elif words[0] == 'water' and room:  # water CHANNEL OFF ON END: rows of the room, END is "off" or "on".
            m = re.fullmatch(r'water ([0-3]) (\d+) (\d+) (off|on)', ' '.join(words))
            if not m or room.water or not all(3 <= int(m[i]) <= room.h for i in (2, 3)):
                raise Bad(where + 'expected one "water CHANNEL OFF-ROW ON-ROW off|on"')
            off, on = room.y + int(m[2]), room.y + int(m[3])
            room.water = int(m[1]), off, on, off if m[4] == 'off' else on
        elif words[0] == 'lava' and room:  # lava CHANNEL RATE FROM-ROW TO-ROW COLUMN|key: rises a row every RATE frames once someone is past the column.
            m = re.fullmatch(r'lava ([0-3]) (\d+) (\d+) (\d+) (\d+|key)', ' '.join(words))
            if not m or room.water or room.lava or not 32 <= int(m[2]) <= 240 or not 2 <= int(m[4]) < int(m[3]) <= room.h or \
                    (m[5] != 'key' and not 0 < int(m[5]) < room.w - 1) or int(m[2]) * (int(m[3]) - int(m[4])) + LAVA_REST > 3600:
                raise Bad(where + 'expected one "lava CHANNEL RATE FROM-ROW TO-ROW COLUMN|key"')
            room.lava = int(m[1]), int(m[2]), room.y + int(m[3]), room.y + int(m[4]), KEY if m[5] == 'key' else room.x + int(m[5])
        elif words == ['map'] and room:
            in_map = True
        elif room and len(words) > 1 and len(words[0]) == 1 and words[0] not in BARE and (words[1] in KINDS or words[1] in ALIASES):
            if words[0] in room.decl:
                raise Bad(where + 'letter %s is declared twice' % words[0])
            room.decl[words[0]] = (words[1], words[2:], where)
        else:
            raise Bad(where + 'cannot read "%s"' % line.strip())
    if not fort or not fort.rooms or in_map:
        raise Bad(name + ': no complete stronghold')
    return fort


def build_part(fort, room, letter, cells):
    kind, args, where = room.decl[letter]
    parts = []
    alias, kind = kind, ALIASES.get(kind, kind)  # A valve is a switch that looks like one; passages and false doors are hatches.

    def number(i, top, low=0):
        if i >= len(args) or not args[i].isdigit() or not low <= int(args[i]) <= top:
            raise Bad(where + '%s: argument %d must be %d to %d' % (kind, i + 1, low, top))
        return int(args[i])

    def choice(i, options):
        if i >= len(args) or args[i] not in options:
            raise Bad(where + '%s: argument %d must be one of %s' % (kind, i + 1, ', '.join(options)))
        return args[i]

    def cell(i):
        m = re.fullmatch(r'(\d+),(\d+)', args[i]) if i < len(args) else None
        if not m or int(m[1]) >= room.w or not 0 < int(m[2]) < room.h - 1 or \
                [room.map[int(m[2]) + d][int(m[1])] == '#' for d in (-1, 0, 1)] != [False, False, True]:
            raise Bad(where + '%s: expected a cell of the room to stand in' % alias)
        return room.x + int(m[1]), room.y + int(m[2])

    spare = kind in ('switch', 'lamp', 'plate') and args[-1:] == ['spare']  # Not needed to get through.
    if spare:
        args = args[:-1]
    if kind == 'cap' and len(args) > 1 or kind == 'plate' and len(args) not in (1, 2) or kind not in ('cap', 'door', 'lift', 'portrait', 'plate') and len(args) != {'switch': 1, 'beat': 3, 'block': 2, 'timed': 2, 'chest': 3 if args[0:1] == ['key'] and len(args) == 3 else 1 + (args[1:] == ['falls']), 'crusher': 2, 'enemy': 1, 'push': len(cells),
                                                                                    'lamp': 1 if alias == 'torch' else 2, 'shy': 1, 'ghost': 1, 'hatch': 2 if alias == 'passage' and len(args) == 2 else 1, 'order': 2, 'ring': 3, 'guard': 4, 'bigboo': 1, 'captain': 1, 'cloudguy': 1, 'swarm': 1}.get(kind, 0) or \
            kind == 'door' and len(args) not in (1, 2) or kind == 'portrait' and len(args) > 1 or kind == 'lift' and len(args) not in (1, 2, 3):
        raise Bad(where + '%s: wrong number of arguments' % kind)
    if kind in TWO_HIGH:
        bottoms = [c for c in cells if (c[0], c[1] - 1) in cells and (c[0], c[1] + 1) not in cells]
        if len(cells) != 2 * len(bottoms):
            raise Bad(where + '%s must be two cells high' % kind)
        cells = bottoms
    if kind == 'cap' and any(sum((x + d, y) in cells for d in (-1, 1)) != 1 for x, y in cells):
        raise Bad(where + 'cap must be two cells wide')
    if kind == 'raft':
        rafts = [c for c in cells if (c[0] - 1, c[1]) not in cells]
        if not room.water or sorted(cells) != sorted((x + i, y) for x, y in rafts for i in range(RAFT)):
            raise Bad(where + 'raft must be %d cells wide, in a room with water' % RAFT)
        cells = rafts
    if kind == 'lift':  # lift X,Y [CHANNEL [SECONDS]]: the letter is where it starts, X,Y the left cell of where it turns back.
        lifts = [c for c in cells if (c[0] - 1, c[1]) not in cells]
        if sorted(cells) != sorted((x + i, y) for x, y in lifts for i in range(RAFT)):
            raise Bad(where + 'lift must be %d cells wide' % RAFT)
        cells = lifts
    if kind == 'crusher':  # Two cells wide and high; its place is its lower left cell.
        crushers = [c for c in cells if (c[0] - 1, c[1]) not in cells and (c[0], c[1] + 1) not in cells]
        if sorted(cells) != sorted((x + i, y - j) for x, y in crushers for i in (0, 1) for j in (0, 1)):
            raise Bad(where + 'crusher must be two cells wide and two high')
        cells = crushers
    both = re.fullmatch(r'([0-3])&([0-3])', args[0]) if kind == 'door' and args else None  # door A&B: open while both are on.
    if both:
        args = [both[1]] + args[1:]
    for i, (x, y) in enumerate(cells):
        p = Part(kind, room, x, y)
        p.spare = spare
        if alias == 'torch':  # torch N: struck once it burns for good. b: its bit in the saved state, N - 1.
            p.channel, p.b = TORCH, number(0, 7, 1) - 1
        elif kind == 'door' and args == ['torches']:
            p.channel = TORCH
        elif kind in ('switch', 'door', 'block', 'timed', 'lamp', 'plate', 'guard') + HOSTS or kind == 'portrait' and args:
            p.channel = number(0, 3)
        if kind == 'switch':
            p.a = int(alias == 'valve')
        if kind == 'door' and len(args) == 2:  # It shuts again.
            p.a = number(1, 60, 1)
        if both:
            p.b = int(both[2]) + 1
        if kind == 'block':
            p.a = int(choice(1, ('bridge', 'wall')) == 'bridge')
        elif kind == 'beat':  # beat PERIOD ON OFFSET, in frames.
            p.a, p.c = number(0, 240, 60), number(2, 239)
            p.b = number(1, p.a - 30, 30)
            # A hatch: only air between it, or its neighbour, and a cap. A finished room leaves it open.
            under = [next(c for c in [line[i - room.x] for line in room.map[y - room.y + 1:]] + ['#'] if c not in OPEN) for i, j in cells if j == y]
            p.channel = int(any(room.decl.get(c, ' ')[0] == 'cap' for c in under))
            if CLOCK % p.a:
                raise Bad(where + 'beat: the period must divide %d' % CLOCK)
        elif kind == 'plate':  # plate CHANNEL [SECONDS]: how long the channel stays on after the weight is gone.
            p.a = number(1, 60, 1) if len(args) > 1 else 0
        elif kind == 'guard':  # guard CHANNEL FROM TO LAVA: Reznor, over a bridge from column to column, over a row of lava. The letter: the wheel's hub.
            p.a, p.b, p.c = room.x + number(1, room.w - 2, 1), room.x + number(2, room.w - 2, 1), room.y + number(3, room.h - 2, 1)
        elif kind in HOSTS:  # Beaten by whoever gets into his room, a to b wide, over a floor in row c.
            p.a, p.b, p.c = room.x + 1, room.x + room.w - 2, room.y + room.h - 1
        elif kind == 'crusher':  # crusher PERIOD OFFSET, in frames. b: the row it comes down to (presses).
            p.a, p.c = number(0, 240, 60), number(1, 239)
        elif kind == 'lift':
            m = re.fullmatch(r'(\d+),(\d+)', args[0])
            if not m or int(m[1]) + RAFT > room.w or int(m[2]) >= room.h:
                raise Bad(where + 'lift: expected the cell where it turns back')
            p.a, p.b = room.x + int(m[1]), room.y + int(m[2])
            if (p.a == x) == (p.b == y):
                raise Bad(where + 'lift: it goes straight across or straight up')
            p.channel = number(1, 3) if len(args) > 1 else NO_CHANNEL
            p.c = number(2, 60, 1) if len(args) > 2 else 0
            tiles = abs(p.a - x) + abs(p.b - y)
            if p.channel == NO_CHANNEL and CLOCK % (120 + 32 * tiles):
                raise Bad(where + 'lift: its round must divide %d: go 5, 6, 12 or 19 cells' % CLOCK)
        elif kind in ('timed', 'lamp') and alias != 'torch':
            p.a = number(1, 60, 1)
        elif kind in ('shy', 'ghost'):
            p.a = int(choice(0, ('bridge', 'wall')) == 'bridge')
        elif kind == 'portrait':  # a: the one that is a switch.
            p.a = len(args)
        elif kind == 'hatch':  # a, b: where it leads. c: a real one.
            (p.a, p.b), p.c = cell(0), int(alias == 'passage')
            p.channel = number(1, 7, 1) if len(args) == 2 else 0  # The torch it leads to, for its looks.
        elif kind == 'order':  # c: its number.
            p.c, (p.a, p.b) = number(0, 4, 1), cell(1)
        elif kind == 'ring':  # a: radius in cells. b: places left out of 8. c: a quarter of its period, in frames.
            p.a, p.b, p.c = number(0, 9, 1), number(1, 7), number(2, 1020, 60) // 4
            if CLOCK % (4 * p.c) or int(args[2]) % 4:
                raise Bad(where + 'ring: the period must divide %d, and 4 it' % CLOCK)
        elif kind == 'cap':  # One part a cell. a: its right half. b: asleep while its channel is off.
            p.a, p.b, p.channel = int((x - 1, y) in cells), len(args), number(0, 3) if args else 0
        elif kind == 'chest':
            p.a, p.c = CHESTS[choice(0, CHESTS)], int(len(args) == 2)  # c: 1, it falls, once nothing is under it.
            if len(args) == 3:  # chest key CHANNEL SECONDS: taking the key turns the channel on; when its time is up the key goes back.
                p.channel, p.c = number(1, 3), number(2, 60, 2)
        elif kind == 'enemy':
            p.a = ENEMIES[choice(0, ENEMIES)]
        elif kind == 'push':
            m = re.fullmatch(r'(\d+),(\d+)', args[i])
            if not m or int(m[1]) >= room.w or int(m[2]) >= room.h:
                raise Bad(where + 'push: every block needs an end cell inside the room')
            p.a, p.b = room.x + int(m[1]), room.y + int(m[2])
        parts.append(p)
    return parts


def wet(fort, room, where):
    """Water stays in its room, and a raft never carries anyone into a wall."""
    solid = {(p.x, p.y - i) for p in room.parts for i in range(2 if p.kind in TWO_HIGH else 1)
             if p.kind in ('switch', 'block', 'door', 'lock', 'gate', 'timed', 'cap')}
    solid |= {c for c in room.cells() if fort.grid[c[1]][c[0]] in '#?'}
    channel, off, on, end = room.water
    for x, y in room.cells():
        if y >= min(off, on) and fort.grid[y][x] in 'o?':
            raise Bad(where + 'a coin under water at %d,%d' % (x - room.x, y - room.y))
        if y >= end and fort.grid[y][x] in OPEN and (x in (room.x, room.x + room.w - 1) or y in (room.y, room.y + room.h - 1)):
            raise Bad(where + 'the water runs out at %d,%d' % (x - room.x, y - room.y))
    for p in room.parts:
        if p.kind != 'raft':
            continue
        top = min(off, on, p.y) - 2 - any(q.kind == 'push' for q in room.parts)  # The head of a player on it, or on a push block.
        for y in range(top, p.y + 1):
            over = any((p.x + i, y) in solid for i in range(RAFT))
            # Someone who stands half off the raft must not meet a ledge from below.
            over |= any((x, y) in solid and (x, y + 1) not in solid and y < p.y for x in (p.x - 1, p.x + RAFT))
            if over:
                raise Bad(where + 'the raft at %d,%d would crush its rider at row %d' % (p.x - room.x, p.y - room.y, y - room.y))


def roams(fort, room, enemy):
    """Every cell of its room an enemy could get to, with all doors open."""
    seen, todo = set(), [(enemy.x, enemy.y)]
    while todo:
        x, y = todo.pop()
        if (x, y) in seen or not (room.x <= x < room.x + room.w and room.y <= y < room.y + room.h) or fort.grid[y][x] == '#':
            continue
        seen.add((x, y))
        todo += [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
    return seen


def basin(fort, room, where):
    """Where the lava is: every hollow below its last row but shafts that lead out of the room. The way in and out stays over it."""
    channel, rate, first, top, start = room.lava
    begins = [p for p in room.parts if p.kind == 'start']
    if len(begins) != 1 or begins[0].y + 2 > top or (start != KEY and begins[0].x == start):
        raise Bad(where + 'lava needs one start, at least two rows over its last row and beside its column')
    if start == KEY and not any(p.kind == 'chest' and p.a == CHESTS['key'] and not p.c for p in room.parts):
        raise Bad(where + 'lava that starts with the key needs a key')
    if any(p.kind in ('raft', 'enemy', 'order') for p in room.parts):
        raise Bad(where + 'lava does not mix with rafts, enemies and order doors')
    if any(p.kind in ('switch', 'lamp', 'timed', 'plate') and p.channel == channel for p in room.parts):
        raise Bad(where + 'the lava needs a channel of its own')
    left = {(x, y) for x, y in room.cells() if y >= top and fort.grid[y][x] != '#'}
    inside = set()
    while left:
        todo, hollow = [left.pop()], set()
        while todo:
            x, y = todo.pop()
            hollow.add((x, y))
            for c in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if c in left:
                    left.remove(c)
                    todo.append(c)
        beyond = start == KEY or any(x > start if begins[0].x < start else x < start for x, y in hollow)  # What lies before the column stays dry.
        if beyond and not any(x in (room.x, room.x + room.w - 1) or y == room.y + room.h - 1 for x, y in hollow):
            inside |= hollow
    if not any(y >= first for x, y in inside):
        raise Bad(where + 'the lava runs out, or has no pool to rise from')
    room.span = min(x for x, y in inside), max(x for x, y in inside)
    if any(room.span[0] <= x <= room.span[1] and y >= top and fort.grid[y][x] != '#' and (x, y) not in inside for x, y in room.cells()):
        raise Bad(where + 'a shaft leads out in the middle of the lava')


def bridge(fort, room, where):
    """Reznor's bridge can fall: six pairs of tiles over lava that stays in its bed, with firm ground at both ends and a start on it."""
    guards = [p for p in room.parts if p.kind == 'guard']
    if not guards:
        return
    g = guards[0]
    if len(guards) > 1 or any(p.kind not in ('guard', 'door', 'start') for p in room.parts) or not any(p.kind == 'start' for p in room.parts):
        raise Bad(where + 'a guard needs a start, and nothing else but doors')
    if g.x - g.a != 6 or g.b - g.x != 5 or g.y != g.c - 7:  # kReznorPairs in ow_boss.h, and the height of a jump under the wheel.
        raise Bad(where + 'a guard needs a bridge of 12 tiles, 6 rows under the middle of his wheel')
    rows = [''.join(fort.grid[y][g.a - 1:g.b + 2]) for y in range(g.y - 5, g.c + 2)]
    if rows[-3:] != ['#' * 14, '#' + '.' * 12 + '#', '#' * 14] or any(set(row[1:-1]) != {'.'} for row in rows[:-3]):
        raise Bad(where + 'the bridge is not whole, or its lava runs out')
    if any(g.a <= p.x <= g.b for p in room.parts if p is not g):
        raise Bad(where + 'nothing stands on a bridge that falls')


def den(fort, room, where):
    """Big Boo's room is bare, so that he gets everywhere and blocks can be thrown from anywhere, and comes right before the vault."""
    boos = [p for p in room.parts if p.kind in HOSTS]
    if any(p.kind == 'captain' for p in boos):
        if len(boos) != 1 or room.n != len(fort.rooms) - 1 or room.w != 24 or room.map[-1] != '#' * room.w or any(
                set(row[1:-1]) - {'.'} for row in room.map[-3:-1]):
            raise Bad(where + 'captain needs a clear 24-wide runway before the vault')
        return
    if any(p.kind == 'cloudguy' for p in boos):
        clouds = [(x, y) for y, row in enumerate(room.map[1:-1], 1) for x, c in enumerate(row[1:-1], 1) if c == '#']
        want = [(x + i, y) for y, xs in ((5, (7, 15)), (8, (3, 11, 19))) for x in xs for i in range(4)]  # kNestClouds in ow_side_boss.c.
        if len(boos) != 1 or room.n != len(fort.rooms) - 1 or (room.w, room.h) != (26, 12) or room.map[-1] != '#' * room.w or clouds != want:
            raise Bad(where + 'the cloud guy needs his five clouds over a whole floor, before the vault')
        return
    if any(p.kind == 'swarm' for p in boos):
        # OwSwarmFish and the lance collision use this pair of pillars and the waterline.
        if len(boos) != 1 or room.n != len(fort.rooms) - 1 or (room.w, room.h) != (26, 10) or not room.water or \
                room.water[1:] != (room.y + 4,) * 3 or room.map[4:] != ['###....................###', '#........................#'] + ['#.......##......##.......#'] * 3 + ['#' * 26]:
            raise Bad(where + 'the swarm needs its flooded hold with two pillars before the vault')
        return
    if not boos:
        return
    if len(boos) > 1 or any(p.kind not in ('bigboo', 'door') for p in room.parts) or room.n != len(fort.rooms) - 1:
        raise Bad(where + 'Big Boo has the room before the last one to himself')
    if room.w < 16 or room.h < 10 or any(fort.grid[y][x] != '.' for x, y in room.cells() if room.x < x < room.x + room.w - 1 and room.y < y < room.y + room.h - 1) or \
            any(c != '#' for c in fort.grid[room.y + room.h - 1][room.x:room.x + room.w]):
        raise Bad(where + 'Big Boo needs a bare hall of at least 16x10 with a whole floor')


def begin_of(room):
    """Where a gate leads in the room after it."""
    return next((p for kind in ('start', 'chest') for p in room.parts if p.kind == kind), None)


def past(room, x, key):
    """The lava runs for whoever is here."""
    start = room.lava[4]
    return bool(key) if start == KEY else (x >= start) if begin(room).x < start else (x <= start)


def begin(room):
    return next(p for p in room.parts if p.kind == 'start')


def ways(fort, room, where):
    """A lift never carries anyone into a wall, and lifts that share a channel share their round."""
    solid = {(p.x, p.y - i) for p in room.parts for i in range(2 if p.kind in TWO_HIGH else 1)
             if p.kind in ('switch', 'block', 'door', 'lock', 'gate', 'timed', 'cap', 'beat')}
    solid |= {c for c in room.cells() if fort.grid[c[1]][c[0]] in '#?'}
    lifts, trips = [p for p in room.parts if p.kind == 'lift'], {}
    if lifts and any(p.kind == 'push' for p in room.parts):
        raise Bad(where + 'lifts and push blocks do not mix')
    for p in lifts:
        if p.channel != NO_CHANNEL and trips.setdefault(p.channel, abs(p.a - p.x) + abs(p.b - p.y)) != abs(p.a - p.x) + abs(p.b - p.y):
            raise Bad(where + 'lifts on one channel must go equally far')
        for x, y in track(p):
            for row in range(y - 2, y + 1):
                over = any((x + i, row) in solid for i in range(RAFT))
                # Going up, nobody who stands half off it may meet a ledge from below.
                over |= p.a == p.x and any((c, row) in solid and (c, row + 1) not in solid and row < y for c in (x - 1, x + RAFT))
                if over:
                    raise Bad(where + 'the lift at %d,%d would crush its rider at %d,%d' % (p.x - room.x, p.y - room.y, x - room.x, row - room.y))


def dark(room, where):
    """Doors taken in turn use all four channels, and what falls is a room's only thing that moves."""
    kinds = [p.kind for p in room.parts]
    order = sorted(p.c for p in room.parts if p.kind == 'order')
    if order and (order != [1, 2, 3, 4] or kinds.count('start') != 1 or {'switch', 'lamp', 'portrait'} & set(kinds)):
        raise Bad(where + 'order needs doors 1 to 4, one start, and nothing else on a channel')
    if any(p.kind == 'chest' and p.c == 1 for p in room.parts) and sum(falls(p) for p in room.parts) > 1:
        raise Bad(where + 'a chest that falls and push blocks do not mix')
    lamps = {}
    for p in room.parts:
        if p.kind == 'beat' and p.channel != next(q for q in room.parts if q.kind == 'beat').channel:
            raise Bad(where + 'hatches and other beats do not mix')
        if p.kind == 'lamp' and lamps.setdefault(p.channel, p.a) != p.a:
            raise Bad(where + 'lamps on one channel must burn equally long')


def held(room, channel):
    """A plate has the channel: its lamps burn under the weight, and a blow does nothing to them."""
    return any(p.kind == 'plate' and p.channel == channel for p in room.parts)


def falls(p):
    return p.kind == 'push' or p.kind == 'chest' and p.c == 1


def runs_out(p):
    """A key that has to be used in time."""
    return p.kind == 'chest' and p.c > 1


def presses(fort, room, where):
    """How far the crushers come down, and that whoever is under one has somewhere to go."""
    solid = {(p.x, p.y - i) for p in room.parts for i in range(2 if p.kind in TWO_HIGH else 1)
             if p.kind in ('switch', 'block', 'door', 'lock', 'gate', 'timed', 'cap', 'beat', 'shy', 'ghost')}
    solid |= {c for c in room.cells() if fort.grid[c[1]][c[0]] in '#?'}
    for p in room.parts:
        if p.kind != 'crusher':
            continue
        p.b = p.y
        while not {(p.x, p.b + 1), (p.x + 1, p.b + 1)} & solid:
            p.b += 1
        if CLOCK % p.a or p.a - 75 - 20 * (p.b - p.y) < 60:  # It shakes 30 frames, falls 4 a row, rests 45, rises 16 a row (ow_fort.c).
            raise Bad(where + 'crusher: the period must divide %d and leave 60 frames to pass' % CLOCK)
        if p.b == p.y or all({(x, p.b), (x, p.b - 1)} & solid for x in (p.x - 1, p.x + 2)):
            raise Bad(where + 'the crusher at %d,%d leaves nobody a way out' % (p.x - room.x, p.y - room.y))
        if any(q.kind == 'raft' or q.kind == 'enemy' and (p.x, p.y) in roams(fort, room, q) for q in room.parts):
            raise Bad(where + 'crushers do not mix with rafts, or with enemies that can walk under them')
        # Nor does one ever meet a lift, or whoever rides it, half off it too.
        if any(q.kind == 'lift' and x - 1 <= p.x + 1 and p.x <= x + RAFT and y - 2 <= p.b and p.y - 1 <= y for q in room.parts for x, y in (track(q) if q.kind == 'lift' else ())):
            raise Bad(where + 'the crusher at %d,%d comes down on a lift' % (p.x - room.x, p.y - room.y))


def track(lift):
    """Every place of its left cell."""
    return [(x, y) for x in range(min(lift.x, lift.a), max(lift.x, lift.a) + 1) for y in range(min(lift.y, lift.b), max(lift.y, lift.b) + 1)]


def layout(fort, name):
    """Fills fort.grid, fort.owner and every room's parts."""
    fort.grid = [['?'] * fort.w for _ in range(fort.h)]
    fort.owner = {}
    counts = {'lock': 0, 'chest': 0}
    for room in fort.rooms:
        where = '%s: room %d: ' % (name, room.n)
        if len(room.map) != room.h or any(len(line) != room.w for line in room.map):
            raise Bad(where + 'the map is not %dx%d' % (room.w, room.h))
        cells = {}
        for x, y in room.cells():
            if x >= fort.w or y >= fort.h or (x, y) in fort.owner:
                raise Bad(where + 'overlaps another room or leaves the sheet')
            c = room.map[y - room.y][x - room.x]
            if c not in BARE and c not in room.decl:
                raise Bad(where + 'unknown letter "%s" at %d,%d' % (c, x - room.x, y - room.y))
            fort.owner[x, y] = room
            fort.grid[y][x] = c if c in BARE else '.'
            if c not in BARE:
                cells.setdefault(c, []).append((x, y))
        for letter in room.decl:
            if letter not in cells:
                raise Bad(where + 'letter "%s" is not on the map' % letter)
            room.parts += build_part(fort, room, letter, cells[letter])
        for kind, most in LIMITS.items():
            if sum(p.kind == kind for p in room.parts) > most:
                raise Bad(where + 'more than %d of %s' % (most, kind))
        for p in room.parts:
            if p.kind == 'push' and fort.grid[p.b][p.a] not in OPEN:
                raise Bad(where + 'a push block ends inside a wall')
            if p.kind in counts:  # A number in the stronghold: its bit in the saved state.
                p.b = counts[p.kind]
                counts[p.kind] += 1
                if counts[p.kind] > 8:
                    raise Bad(where + 'more than 8 of %s in the stronghold' % p.kind)
        if room.water:
            wet(fort, room, where)
        if room.lava:
            basin(fort, room, where)
        ways(fort, room, where)
        dark(room, where)
        bridge(fort, room, where)
        den(fort, room, where)
        presses(fort, room, where)
        torches = [p.b for p in room.parts if p.kind == 'lamp' and p.channel == TORCH]
        if any(p.kind == 'door' and p.channel == TORCH for p in room.parts) != bool(torches) or sorted(p.channel - 1 for p in room.parts if p.kind == 'hatch' and p.channel) != sorted(torches):
            raise Bad(where + 'every torch needs a passage to it, and all together a door')
    torches = [p.b for room in fort.rooms for p in room.parts if p.kind == 'lamp' and p.channel == TORCH]
    if len(set(torches)) != len(torches) or torches and counts['lock']:
        raise Bad(name + ': a torch has a number of its own, and none is left for locks')
    if len(fort.owner) != fort.w * fort.h:
        raise Bad(name + ': the rooms leave a gap in the sheet')
    fort.parts = [p for room in fort.rooms for p in room.parts]
    bosses = [p.room for p in fort.parts if p.kind == 'boss']
    if len(bosses) > 1 or not any(p.kind == 'lantern' for p in fort.parts):
        raise Bad(name + ': needs one boss and a lantern')
    # A boss with an arena of his own is behind a gate; once he is beaten it leads up to the vault, the room after it.
    # Until such a boss is built the stronghold ends at the gate.
    gates = [room for room in fort.rooms if any(p.kind == 'gate' for p in room.parts)]
    haunted = any(p.kind in HOSTS for p in fort.parts)
    if haunted and (bosses or gates or not {'chest', 'pipe'} <= {p.kind for p in fort.rooms[-1].parts} or not any(p.kind == 'lantern' for p in fort.rooms[-3].parts)):
        raise Bad(name + ': Big Boo needs a lantern in the room before him, a vault with a chest and a pipe behind him, and no gate')
    if not bosses and not gates and not haunted:
        raise Bad(name + ': needs a boss, or a gate')
    # In the castle there are more gates: each leads to the start of the room after it, and the last is the goal.
    fort.goal = bosses[0] if bosses else fort.rooms[-1] if haunted else gates[-1]  # A ghost house ends in its vault.
    fort.doors = [] if bosses else gates[:-1]
    if any(not begin_of(fort.rooms[room.n]) for room in fort.doors):
        raise Bad(name + ': the room after a gate needs a start or a chest')
    vault = fort.rooms[fort.goal.n:] if not bosses else []
    if len(vault) > 1 or any(not {'chest', 'pipe'} <= {p.kind for p in room.parts} for room in vault):
        raise Bad(name + ': after its gate comes one room, a vault with a chest and a pipe')
    # The fight takes the last row of the gate's room for its floor, and puts its players back on that.
    if vault and any(p.kind == 'lantern' and p.y != fort.goal.y + fort.goal.h - 2 for p in fort.goal.parts):
        raise Bad(name + ': the last row of the gate room must be its floor')


def openings(fort, name):
    grid = fort.grid
    for (x, y), room in fort.owner.items():
        for dx, dy in ((1, 0), (0, 1)):
            other = fort.owner.get((x + dx, y + dy))
            if other and other is not room and (grid[y][x] in OPEN) != (grid[y + dy][x + dx] in OPEN):
                raise Bad('%s: the openings of rooms %d and %d do not line up at %d,%d' % (name, room.n, other.n, x, y))
            if other and grid[y][x] in OPEN and any(min(room.n, other.n) <= door.n < max(room.n, other.n) for door in fort.doors):
                raise Bad('%s: rooms %d and %d open past the great door between them' % (name, room.n, other.n))
        edge = x in (0, fort.w - 1) or y in (0, fort.h - 1)
        if edge and grid[y][x] in OPEN and (x or room.n != 1):
            raise Bad('%s: room %d is open to the outside at %d,%d' % (name, room.n, x, y))
    door = [y for y in range(fort.h) if grid[y][0] in OPEN]
    if len(door) < 2 or door != list(range(door[0], door[-1] + 1)) or len(door) > APRON_ROWS:
        raise Bad(name + ': the entrance must be one opening, 2 to %d high, in the left edge of room 1' % APRON_ROWS)
    fort.entry = door[-1]


class Search:
    """Every state one player can get into. A state is (x, y, up, across, dyn): the cell of the feet, what is left of the
    jump, and dyn = (finished rooms, room, channels, push cells, open locks, has key, top row of the room's water). Rooms start
    over when left."""
    def __init__(self, fort, tall, up, across, midair, bounce, swim, without=None, done=0, torch=0):
        self.done = done  # Rooms that are finished from the start.
        # Torches change nothing but a room's last door, so it is enough that each can be reached with the others burning.
        burn = [[1 << p.b for p in r.parts if p.kind == 'lamp' and p.channel == TORCH] for r in fort.rooms]
        self.burning = sum(sum(bits) - bits[torch % len(bits)] for bits in burn if bits)
        self.fort, self.tall, self.up, self.across, self.midair, self.without = fort, tall, up, across, midair, without
        self.bounce = bounce  # Up and across from a cap.
        self.swim = swim      # Out of the water, from the cell under its surface.
        self.burns = True
        self.level = {r.n: r.water[1] if r.water else fort.h for r in fort.rooms}
        self.cache, self.lifts = {}, {}
        self.start = {r.n: tuple((p.x, p.y) for p in r.parts if falls(p)) for r in fort.rooms}
        self.part_cells = {}
        for p in fort.parts:
            for i in range(2 if p.kind in TWO_HIGH else 1):
                if p.kind not in ('push', 'raft', 'lift', 'ring', 'start', 'crusher', 'guard') + HOSTS and not falls(p):
                    self.part_cells[p.x, p.y - i] = p
            if p.kind == 'crusher':
                self.part_cells.update({(p.x + i, p.y - j): p for i in (0, 1) for j in (0, 1)})
        self.plates = {r.n: {} for r in fort.rooms}  # Channel: (does it stay on for a while, the cells).
        for p in fort.parts:
            if p.kind == 'plate' and not (without and without.kind == 'plate' and without.room is p.room and without.channel == p.channel):
                self.plates[p.room.n].setdefault(p.channel, (p.a, []))[1].append((p.x, p.y))

    def solid(self, x, y, dyn):
        if y < 0 or y >= self.fort.h or x < 0 or x >= self.fort.w:
            return True
        key = (x, y, dyn[:5])
        if key not in self.cache:
            self.cache[key] = self.solid_now(x, y, dyn)
        return self.cache[key]

    def solid_now(self, x, y, dyn):
        done, here, channels, push, locks = dyn[:5]
        if self.fort.grid[y][x] not in OPEN:
            return True
        room = self.fort.owner[x, y]
        finished = room.n <= done
        if (x, y) in self.blocks(room, dyn):
            return True
        p = self.part_cells.get((x, y))
        if not p or (p.kind in ('cap', 'beat') and self.gone(p)):
            return False
        if p.kind == 'beat' and p.channel:  # A hatch opens in time for whoever bounces under it.
            return False
        if p.kind == 'door' and p.channel == TORCH:
            return not finished and any(q.kind == 'lamp' and q.channel == TORCH and not locks >> q.b & 1 for q in room.parts)
        on = room.n == here and channels >> p.channel & 1 and (p.kind != 'door' or not p.b or channels >> (p.b - 1) & 1)
        if p.kind in ('shy', 'ghost'):
            return bool(p.a) if finished else (room.n == here and self.lit(room, x, y, channels, locks)) == (p.kind == 'ghost')
        return {'switch': True, 'cap': True, 'crusher': True, 'door': not (finished or on), 'block': p.a if finished else on,
                'timed': finished or on, 'beat': True, 'lock': not (finished or locks >> p.b & 1)}.get(p.kind, False)

    def lit(self, room, x, y, channels, locks):
        return any(q.kind == 'lamp' and not self.lacks(q) and (locks >> q.b if q.channel == TORCH else channels >> q.channel) & 1 and (q.x - x) ** 2 + (q.y - y) ** 2 <= LIGHT for q in room.parts)

    def lacks(self, lamp):  # The lamps on one channel count as one part.
        return bool(self.without) and self.without.kind == 'lamp' and self.without.room is lamp.room and self.without.channel == lamp.channel

    def blocks(self, room, dyn):
        if room.n <= dyn[0]:
            return [(p.a, p.b) for p in room.parts if p.kind == 'push']
        if any(p.kind == 'chest' and p.c == 1 for p in room.parts):
            return ()
        return dyn[3] if room.n == dyn[1] else self.start[room.n]

    def water(self, room, dyn):
        """The first row of the room that is under water."""
        if room.water and room.n <= dyn[0]:
            return room.water[3]
        return dyn[6] if room.n == dyn[1] else self.level[room.n]

    def raft(self, x, y, dyn):
        """The cell is a raft: solid from above only."""
        room = self.fort.owner.get((x, y))
        return bool(room) and any(p.kind == 'raft' and 0 <= x - p.x < RAFT and y == min(p.y, self.water(room, dyn)) or
                                  p.kind == 'lift' and (x, y) in self.lift(p, dyn) or
                                  p.kind == 'beat' and p.channel and self.midair and (x, y) == (p.x, p.y) for p in room.parts)  # An expert lands on a hatch.

    def ride(self, x, y, dyn):
        """The cell holds a player: a raft, or the top of a crusher, which comes by at every height of its way."""
        room = self.fort.owner.get((x, y))
        return self.raft(x, y, dyn) or bool(room) and any(self.press(p, x, y) for p in room.parts)

    @staticmethod
    def press(p, x, y):
        return p.kind == 'crusher' and 0 <= x - p.x < 2 and p.y <= y + 1 <= p.b

    def weigh(self, state):
        """Plates follow who and what rests on them. No door shuts on anyone."""
        if state == 'out':
            return state
        x, y, up, across, dyn = state
        if dyn[1] <= dyn[0]:
            return state
        for channel, (stays, cells) in self.plates[dyn[1]].items():
            if (x, y) in cells or any(c in dyn[3] for c in cells):
                dyn = dyn[:2] + (dyn[2] | 1 << channel,) + dyn[3:]
            elif not stays:
                off = dyn[:2] + (dyn[2] & ~(1 << channel),) + dyn[3:]
                dyn = off if self.fits(x, y, off) else dyn
        return x, y, up, across, dyn

    def lift(self, p, dyn):
        """Where a lift can be stood on: anywhere on its way, for it goes there in time; at its first place while its channel is off."""
        if self.gone(p):
            return ()
        run = p.channel == NO_CHANNEL or p.room.n <= dyn[0] or (p.room.n == dyn[1] and dyn[2] >> p.channel & 1)
        if (p, run) not in self.lifts:
            self.lifts[p, run] = {(x + i, y) for x, y in (track(p) if run else [(p.x, p.y)]) for i in range(RAFT)}
        return self.lifts[p, run]

    def lifted(self, x, y, dyn):
        p = self.part_cells.get((x, y))
        room = self.fort.owner.get((x, y))
        return bool(room) and (p and p.kind == 'beat' and room.n > dyn[0] or any(p.kind == 'lift' and (x, y) in self.lift(p, dyn) for p in room.parts))

    def flow(self, state):
        """The water moves one row, or None: it is where it belongs, or someone is in a push block's way."""
        x, y, up, across, dyn = state
        room = self.fort.rooms[dyn[1] - 1]
        if not room.water or room.n <= dyn[0]:
            return None
        goal, level = room.water[2 if dyn[2] >> room.water[0] & 1 else 1], dyn[6]
        if goal == level:
            return None
        level += 1 if goal > level else -1
        new, push = dyn[:6] + (level,), list(dyn[3])
        rides = self.raft(x, y + 1, dyn) or ((x, y + 1) in push and self.raft(x, y + 2, dyn))
        for p in room.parts:
            if p.kind != 'raft':
                continue
            step = min(p.y, level) - min(p.y, dyn[6])
            for i, (px, py) in enumerate(push):
                if step and 0 <= px - p.x < RAFT and py == min(p.y, dyn[6]) - 1:
                    push[i] = px, py + step
                    if self.solid(px, py + step, dyn) or (px == x and not rides and y - self.tall < py + step <= y):
                        return None
            if rides and 0 <= x - p.x < RAFT:
                y += step
        new = dyn[:3] + (tuple(push),) + dyn[4:6] + (level,)
        if not self.fits(x, y, new):
            raise Bad('room %d: the raft crushes its rider at %d,%d' % (room.n, x - room.x, y - room.y))
        return x, y, up, across, new

    def gone(self, p):  # A room's caps count as one part, and so do its beats and its lifts.
        return self.without and p.kind in GROUPS and self.without.kind == p.kind and self.without.room is p.room

    def bounces(self, x, y, dyn):
        """The cell is a cap that is awake: its channel is on, and no push block rests on it."""
        p = self.part_cells.get((x, y))
        if not p or p.kind != 'cap' or self.gone(p):
            return False
        left = x - p.a
        if any(c in self.blocks(p.room, dyn) for c in ((left, y - 1), (left + 1, y - 1))):
            return False
        return not p.b or p.room.n <= dyn[0] or (p.room.n == dyn[1] and dyn[2] >> p.channel & 1)

    def fits(self, x, y, dyn):
        return not any(self.solid(x, y - i, dyn) for i in range(self.tall))

    def settle(self, push, dyn):
        """Push blocks fall until they rest."""
        push, moved = list(push), True
        while moved:
            moved = False
            for i, (x, y) in enumerate(push):
                if not self.solid(x, y + 1, dyn[:3] + (tuple(push),) + dyn[4:]) and not self.raft(x, y + 1, dyn):
                    push[i], moved = (x, y + 1), True
        return tuple(push)

    def free(self, x, y):  # A push block never rests in another part's cell, but for a plate.
        return (x, y) not in self.part_cells or self.part_cells[x, y].kind == 'plate'

    def actions(self, x, y, dyn):
        done, here, channels, push, locks, key, level = dyn
        if here <= done:
            return
        for p in self.fort.rooms[here - 1].parts:
            if p.kind in ('guard',) + HOSTS and p is not self.without and p.a <= x <= p.b and y < p.c and not channels >> p.channel & 1:
                yield done, here, channels | 1 << p.channel, push, locks, key, level
            px, py = push[0] if p.kind == 'chest' and p.c == 1 else (p.x, p.y)
            if p is self.without or abs(px - x) > 1:
                continue
            if p.kind == 'lamp' and p.channel == TORCH:
                if p.y - 1 <= y <= p.y + 1 and not locks >> p.b & 1 and not self.lacks(p):
                    yield done, here, channels, push, locks | 1 << p.b, key, level
            elif p.kind == 'lamp' and p.y - 1 <= y <= p.y + 1 and not channels >> p.channel & 1 and not self.lacks(p) and not held(p.room, p.channel):
                lit = done, here, channels | 1 << p.channel, push, locks, key, level
                yield lit[:3] + (self.settle(push, lit),) + lit[4:]
            if p.kind == 'portrait' and p.a and p.x == x and p.y - 1 <= y <= p.y + 1:
                yield done, here, channels ^ 1 << p.channel, push, locks, key, level
            if p.kind == 'switch' and p.y - 1 <= y <= p.y + 1:
                yield done, here, channels ^ 1 << p.channel, push, locks, key, level
            if py - 1 <= y <= py:
                if p.kind == 'chest' and p.a == CHESTS['key'] and not key and not locks:
                    yield done, here, channels | (1 << p.channel if runs_out(p) else 0), push, locks, 1, level
                if p.kind == 'lock' and key and not locks >> p.b & 1:
                    # A lock whose key runs out finishes its room at once: nothing shuts behind whoever opened it.
                    over = any(runs_out(q) for q in p.room.parts) or p.room.lava and p.room.lava[4] == KEY
                    yield max(done, here) if over else done, here, channels, push, locks | 1 << p.b, 0, level
        for d in (-1, 1):
            if (x + d, y) in self.blocks(self.fort.rooms[here - 1], dyn) and not self.solid(x + 2 * d, y, dyn) and self.free(x + 2 * d, y) and \
                    not self.raft(x + 2 * d, y, dyn):
                if self.without and self.without.kind == 'push' and self.without.room.n == here:
                    continue  # A room's push blocks count as one part.
                i = push.index((x + d, y))
                moved = push[:i] + ((x + 2 * d, y),) + push[i + 1:]
                if self.fort.owner[moved[i]].n == here:
                    yield done, here, channels, self.settle(moved, dyn), locks, key, level

    def doors(self, p, dyn):
        """Where a door that sends players away sends them now."""
        done, here, channels = dyn[:3]
        if p.kind == 'gate' and p.room in self.fort.doors:
            to = begin_of(self.fort.rooms[p.room.n])
            yield to.x, to.y, self.enter(dyn, to.room.n)
        if p.kind == 'hatch' and (p.c or here > done):
            yield p.a, p.b, dyn
        if p.kind == 'order':
            last = next(q for q in p.room.parts if q.kind == 'order' and q.c == 4)
            start = next(q for q in p.room.parts if q.kind == 'start')
            right = channels == (1 << (p.c - 1)) - 1
            if here <= done:
                yield last.a, last.b, dyn
            elif p is not self.without:
                x, y = (p.a, p.b) if right else (start.x, start.y)
                yield x, y, dyn[:2] + ((channels | 1 << (p.c - 1)) if right else 0,) + dyn[3:]

    def enter(self, dyn, room):
        done = max(dyn[0], room - 1) if room == dyn[1] + 1 else dyn[0]
        key = dyn[5] and not any(runs_out(p) for p in self.fort.rooms[dyn[1] - 1].parts)
        return done, room, 0, self.start[room], dyn[4], int(key), self.level[room]

    def moves(self, state):
        x, y, up, across, dyn = state
        flowed = self.flow(state)
        if flowed:
            yield flowed
        for p in self.fort.rooms[dyn[1] - 1].parts:  # A channel on a timer goes off at any moment, but shuts no door on anyone.
            if (p.kind == 'door' and p.a or p.kind == 'lift' and p.c or p.kind == 'lamp' and not held(p.room, p.channel) or p.kind == 'plate' and p.a or runs_out(p)) and dyn[2] >> p.channel & 1 and dyn[1] > dyn[0]:
                shut = dyn[:2] + (dyn[2] & ~(1 << p.channel),) + dyn[3:5] + (0 if runs_out(p) else dyn[5],) + dyn[6:]
                if self.fits(x, y, shut):
                    yield x, y, up, across, shut
        here = self.fort.rooms[dyn[1] - 1]
        runs = here.lava and here.n > dyn[0] and past(here, x, dyn[5])
        if self.burns and (runs or here.lava and here.n > dyn[0] and y >= here.lava[2] and here.span[0] <= x <= here.span[1]):  # Caught by the lava, or it has drained and all starts over.
            new = dyn[:2] + (0, self.start[here.n], dyn[4], 0) + dyn[6:]
            yield begin(here).x, begin(here).y, 0, 0, new
            new = new[:5] + dyn[5:]
            if runs and self.fits(x, y, new):
                yield x, y, up, across, new
        ground = self.solid(x, y + 1, dyn) or self.ride(x, y + 1, dyn)
        swims = y >= self.water(self.fort.owner[x, y], dyn)
        cap = ground and self.bounces(x, y + 1, dyn)
        if ground:
            up, across = self.bounce if cap else (self.up, self.across)
        if swims:
            up, across = self.swim
        if swims or (ground and not cap) or self.midair:
            for new in self.actions(x, y, dyn):
                yield x, y, 0 if ground or swims else up, across, new
        for p in self.fort.owner[x, y].parts:
            if p.x == x and p.y - 1 <= y <= p.y:
                for nx, ny, new in self.doors(p, dyn):
                    if self.fits(nx, ny, new):
                        yield nx, ny, 0, 0, new
        steps = []
        for p in self.fort.owner[x, y].parts:
            if p.kind == 'lift' and p.a == p.x and (x, y + 1) in self.lift(p, dyn):
                steps += [(x, y + d, 0, 0) for d in (-1, 1) if (x, y + 1 + d) in self.lift(p, dyn)]
            if self.press(p, x, y + 1):
                steps += [(x, y + d, 0, 0) for d in (-1, 1) if self.press(p, x, y + 1 + d)]
        if self.lifted(x, y + 1, dyn):  # Lifts leave, and beats end: whoever stays or comes too late falls.
            down = y + 1 + (self.tall if self.solid(x, y + 1, dyn) else 0)
            if all(not self.solid(x, i, dyn) for i in range(y + 2, down)):
                steps.append((x, down, 0, across))
        if ground:
            steps += [(x + d, y, 0, across) for d in (-1, 1)]  # Walking, also off an edge.
        if not ground:
            steps.append((x, y + 1, 0, across))
        if up:
            steps.append((x, y - 1, up - 1, across))
        if across:
            steps += [(x + d, y, up, across - 1) for d in (-1, 1)]
        for nx, ny, nup, nacross in steps:
            if nx < 0:
                yield 'out'
                continue
            if not self.fits(nx, ny, dyn):
                continue
            new, room = dyn, self.fort.owner[nx, ny].n
            if room != dyn[1]:
                new = self.enter(dyn, room)
            if self.solid(nx, ny + 1, new) or self.ride(nx, ny + 1, new) or ny >= self.water(self.fort.owner[nx, ny], new):
                nup, nacross = 0, 0  # Standing states are all alike, and swimming ones.
            yield nx, ny, nup, nacross, new

    def run(self, seeds=None, only=None, last=99):
        """From the entrance, or from `seeds`; not out of the room `only`, nor further than into the one after `last`."""
        seeds = seeds or [(0, self.fort.entry, 0, 0, (self.done, 1, 0, self.start[1], self.burning, 0, self.level[1]))]
        self.back, todo = {s: [] for s in seeds}, list(seeds)
        while todo:
            state = todo.pop()
            if state == 'out' or only and state[4][1] != only or state[4][1] > last:
                continue
            for new in map(self.weigh, self.moves(state)):
                if new not in self.back:
                    self.back[new] = []
                    todo.append(new)
                self.back[new].append(state)
        return self

    def rooms(self):
        return {s[4][1] for s in self.back if s != 'out'}

    def lost(self, goal):
        """The states from which no state with goal(state) can be reached."""
        seen = {s for s in self.back if goal(s)}
        todo = list(seen)
        while todo:
            for old in self.back[todo.pop()]:
                if old not in seen:
                    seen.add(old)
                    todo.append(old)
        return [s for s in self.back if s not in seen]


def turns(rooms):
    """How many runs show every torch."""
    return max([1] + [sum(p.kind == 'lamp' and p.channel == TORCH for p in room.parts) for room in rooms])


def meddled(fort, name, room, torch=0):
    """Wherever a player is and wherever anyone has pushed the blocks, the way on is there without leaving the room."""
    for tall in (2, 1):
        reach = [s for s in Search(fort, tall, 3, 4, False, (7, 3), (3, 3), done=room.n - 1, torch=torch).run(last=room.n).back if s != 'out' and s[4][1] == room.n and s[4][0] < room.n]
        search = Search(fort, tall, 3, 4, False, (7, 3), (3, 3), torch=torch)
        seeds = set()
        for push in {s[4][3] for s in reach}:
            dyn = (room.n - 1, room.n, 0, push, search.burning, 0, search.level[room.n])
            seeds |= {search.weigh((x, y, 0, 0, dyn)) for x, y in {s[:2] for s in reach} if search.fits(x, y, dyn) and search.solid(x, y + 1, dyn)}
        lost = search.run(sorted(seeds), room.n).lost(lambda s: s != 'out' and s[4][1] == room.n + 1)
        lost = [s for s in lost if s != 'out' and s[4][1] == room.n]
        if lost:
            raise Bad('%s: room %d: no way on from %d,%d with blocks at %s' % (name, room.n, lost[0][0] - room.x, lost[0][1] - room.y,
                                                                         [(x - room.x, y - room.y) for x, y in lost[0][4][3]]))


def race(fort, name, room):
    """A careful player who walks gets out ahead of the lava with a quarter of the time to spare, however the beats fall."""
    channel, rate, first, top, start = room.lava
    torches = [p for p in room.parts if p.kind == 'lamp' and p.channel == TORCH]
    search = Search(fort, 2, 3, 4, False, (7, 3), (3, 3), torch=next((i for i, p in enumerate(torches) if past(room, p.x, 0)), 0))
    search.burns = False
    # The longest wait for each thing that moves: a beat, a lift that has just left, a crusher that is about to come down.
    beats = {(p.x, p.y): p.a - p.b for p in room.parts if p.kind == 'beat'}
    lifts = {(x + i, y): 60 + 32 * (len(track(p)) - 1) for p in room.parts if p.kind == 'lift' for x, y in track(p) for i in range(RAFT)}
    under = {(p.x + i, y): 135 + 20 * (p.b - p.y) for p in room.parts if p.kind == 'crusher' for i in (0, 1) for y in range(p.y + 1, p.b + 1)}

    def dry(x, y, t):  # The last 16 frames of every row are the rise.
        return (t * 5 // 4 + 30 if t else 0) < (rate * (first - y) - 16 if y >= top and room.span[0] <= x <= room.span[1] else rate * (first - top) + LAVA_REST)

    s = begin(room)
    todo, best = [(0, 0, (s.x, s.y, 0, 0, (room.n - 1, room.n, 0, search.start[room.n], search.burning, 0, search.level[room.n])))], {}
    while todo:
        t, _, state = heapq.heappop(todo)
        if state in best:
            continue
        best[state] = t
        x, y, dyn = state[0], state[1], state[4]
        if dyn[1] > room.n or dyn[0] >= room.n:
            return t
        for new in map(search.weigh, search.moves(state)):
            if new == 'out' or new in best or new[4][1] < room.n:
                continue
            nx, ny, late = new[0], new[1], t
            if past(room, x, dyn[5]) or past(room, nx, new[4][5]):
                late += 13 * abs(nx - x) + (9 * (y - ny) if ny < y else 5 * (ny - y)) + (0 if (nx, ny) != (x, y) else 8 if new[4][3] != dyn[3] else 20)
                if (nx, ny + 1) in beats and (x, y + 1) not in beats:
                    late += beats[nx, ny + 1]
                rides = (nx, ny + 1) in lifts
                late += lifts[nx, ny + 1] if rides and (x, y + 1) not in lifts else 16 if rides and nx == x and ny != y else 0
                late += under[nx, ny] if (nx, ny) in under and (x, y) not in under else 0
            if dry(nx, ny, late) and (late == t or dry(x, y, late)):
                heapq.heappush(todo, (late, len(best) * 64 + len(todo), new))
    raise Bad('%s: room %d: nobody who walks gets out ahead of the lava' % (name, room.n))


def play(fort, name):
    careful = Search(fort, 2, 3, 4, False, (7, 3), (3, 3)).run()
    walk = fort.rooms if fort.goal.n == len(fort.rooms) or any(p.kind == 'boss' for p in fort.goal.parts) else fort.rooms[:fort.goal.n]
    missing = {r.n for r in walk} - careful.rooms()
    if missing:
        raise Bad('%s: a careful player cannot get into room %d' % (name, min(missing)))
    ways_out = {(p.x, p.y) for p in fort.parts if p.kind in ('exit', 'pipe')}
    for what, goal in (('the boss' if any(p.kind == 'boss' for p in fort.goal.parts) else 'the gate', lambda s: s != 'out' and s[4][1] == fort.goal.n),
                       ('the way out', lambda s: s == 'out' or s[:2] in ways_out)):
        lost = [s for s in careful.lost(goal) if s != 'out']
        if lost:
            raise Bad('%s: room %d: %s cannot be reached any more from %d,%d' % (name, lost[0][4][1], what, *lost[0][:2]))
    for torch in range(1, turns(fort.rooms)):
        first = next(room.n for room in fort.rooms if turns([room]) > 1)
        more = Search(fort, 2, 3, 4, False, (7, 3), (3, 3), done=first - 1, torch=torch).run()
        lost = [s for s in more.lost(lambda s: s != 'out' and s[4][1] == fort.goal.n) if s != 'out']
        if lost:
            raise Bad('%s: room %d: a torch cannot be reached any more from %d,%d' % (name, lost[0][4][1], *lost[0][:2]))
    late = Search(fort, 2, 3, 4, False, (7, 3), (3, 3), done=fort.goal.n - 1).run()
    if fort.goal.n not in late.rooms():
        raise Bad('%s: whoever comes late cannot get past room %d' % (name, max(late.rooms())))
    for room in fort.rooms[:fort.goal.n - 1]:
        if any(p.kind in ('crusher', 'plate') for p in room.parts):
            for torch in range(turns([room])):
                meddled(fort, name, room, torch)
        if room.lava:
            room.time = race(fort, name, room)
    for p in fort.parts:
        if p.kind in ('push', 'cap', 'beat', 'lift') and p is not next(q for q in p.room.parts if q.kind == p.kind):
            continue  # These count as one part.
        if p.kind in ('lamp', 'plate') and p is not next(q for q in p.room.parts if q.kind == p.kind and q.channel == p.channel):
            continue
        if p.spare or p.kind == 'beat' and p.channel:  # A hatch is in the way, and never the way.
            continue
        if p.kind in ('switch', 'push', 'lock', 'cap', 'beat', 'lift', 'lamp', 'plate', 'order', 'guard') + HOSTS or (p.kind == 'portrait' and p.a) or (p.kind == 'chest' and p.a == CHESTS['key']):
            door = max([d.n for d in fort.doors if d.n < p.room.n] + [0])
            passes = True
            for torch in range(turns([p.room])):  # Without what a torch needs, that one stays dark.
                expert, seeds = Search(fort, 1, 5, 9, True, (8, 12), (5, 9), p, torch=torch), None
                if door and not any(q.kind == 'lock' for q in fort.parts):  # Nobody gets there but through the door, and nothing comes along.
                    to = begin_of(fort.rooms[door])
                    seeds = [(to.x, to.y, 0, 0, (p.room.n - 1, door + 1, 0, expert.start[door + 1], expert.burning, 0, expert.level[door + 1]))]
                passes = passes and max(expert.run(seeds, last=p.room.n).rooms()) > p.room.n
            if passes:
                raise Bad('%s: room %d: an expert gets past without the %s at %d,%d' %
                          (name, p.room.n, p.kind, p.x - p.room.x, p.y - p.room.y))
    return len(careful.back)


def check(path):
    name = os.path.basename(path)
    with open(path) as f:
        fort = parse(f.read(), name)
    layout(fort, name)
    openings(fort, name)
    states = play(fort, name)
    print('%s: ok, %d rooms, %d states%s' % (name, len(fort.rooms), states, ''.join(', room %d in %d frames' % (r.n, r.time) for r in fort.rooms if r.lava)))
    return fort


def header(forts):
    out = ['// Generated by assets/forts/build.py from assets/forts/*.txt. Do not edit.']
    for f in forts:
        out.append('static const char *const kFort%dMap[] = {' % f.n)
        out += ['  "%s",' % ''.join(row) for row in f.grid] + ['};']
        out.append('static const OwFortPart kFort%dParts[] = {' % f.n)
        first = 0
        rooms = []
        for r in f.rooms:
            out.append('  // %d: %s.' % (r.n, r.name))
            out += ['  {kFort%s, %d, %d, %d, %d, %d, %d},' % (KINDS[p.kind], p.x, p.y, p.channel, p.a, p.b, p.c) for p in r.parts]
            water = ', %d, %d, %d, %d' % (r.water[0] + 1, *r.water[1:]) if r.water else ', 0, 0, 0, 0'
            if r.lava:  # Dry when it is finished.
                water = ', %d, %d, %d, %d, %d, %d, %d, %d' % (r.lava[0] + 1, r.lava[2], r.lava[3], r.y + r.h, r.lava[1], r.lava[4], *r.span)
            rooms.append('  {%d, %d, %d, %d, %d, %d%s},' % (r.x, r.y, r.w, r.h, first, len(r.parts), water))
            first += len(r.parts)
        out += ['};', 'static const OwFortRoom kFort%dRooms[] = {' % f.n] + rooms + ['};']
    out.append('static const OwFortDef kOwForts[] = {')
    out += ['  {%d, %d, %d, %d, %d, kFort%dMap, kFort%dParts, kFort%dRooms},' %
            (f.n, f.w, f.h, f.entry, len(f.rooms), f.n, f.n, f.n) for f in forts]
    return '\n'.join(out + ['};', ''])


def main(args):
    if args and args[0] != '--check':
        check(args[0])
        return
    forts = [check(p) for p in sorted(glob.glob(os.path.join(HERE, '*.txt')), key=lambda p: int(os.path.basename(p).split('-')[0]))]
    text = header(forts)
    if args:
        with open(HEADER) as f:
            if f.read() != text:
                raise Bad('src/ow_fort_data.h is out of date: run assets/forts/build.py')
    else:
        with open(HEADER, 'w') as f:
            f.write(text)


if __name__ == '__main__':
    try:
        main(sys.argv[1:])
    except Bad as e:
        sys.exit('build.py: %s' % e)
