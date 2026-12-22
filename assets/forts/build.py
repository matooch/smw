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
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
HEADER = os.path.join(HERE, '..', '..', 'src', 'ow_fort_data.h')
ENEMIES = {'goomba': 0x0F}  # SMW sprite ids.
CHESTS = {'key': 0, 'supply': 1, 'reward': 2}
TWO_HIGH = {'door', 'lock', 'gate'}
KINDS = {'switch': 'Switch', 'block': 'Block', 'door': 'Door', 'lock': 'Lock', 'push': 'Push', 'timed': 'Timed',
         'chest': 'Chest', 'lantern': 'Lantern', 'exit': 'Exit', 'pipe': 'Pipe', 'gate': 'Gate', 'boss': 'Boss',
         'enemy': 'Enemy'}
LIMITS = {'push': 8, 'lock': 4, 'chest': 2, 'enemy': 6}  # Per room.
APRON_ROWS = 5  # The entrance opens on this many rows of clear air (ow_fort.c).


class Bad(Exception):
    pass


class Part:
    """x, y: sheet cell, the bottom one of a two-high part. a, b: see OwFortPart in ow_fort.h."""
    def __init__(self, kind, room, x, y, channel=0, a=0, b=0):
        self.kind, self.room, self.x, self.y, self.channel, self.a, self.b = kind, room, x, y, channel, a, b


class Room:
    def __init__(self, n, x, y, w, h, name):
        self.n, self.x, self.y, self.w, self.h, self.name = n, x, y, w, h, name
        self.decl, self.map, self.parts = {}, [], []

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
        elif words == ['map'] and room:
            in_map = True
        elif room and len(words) > 1 and len(words[0]) == 1 and words[0] not in '#.' and words[1] in KINDS:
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

    def number(i, top, low=0):
        if i >= len(args) or not args[i].isdigit() or not low <= int(args[i]) <= top:
            raise Bad(where + '%s: argument %d must be %d to %d' % (kind, i + 1, low, top))
        return int(args[i])

    def choice(i, options):
        if i >= len(args) or args[i] not in options:
            raise Bad(where + '%s: argument %d must be one of %s' % (kind, i + 1, ', '.join(options)))
        return args[i]

    if len(args) != {'switch': 1, 'door': 1, 'block': 2, 'timed': 2, 'chest': 1, 'enemy': 1, 'push': len(cells)}.get(kind, 0):
        raise Bad(where + '%s: wrong number of arguments' % kind)
    if kind in TWO_HIGH:
        bottoms = [c for c in cells if (c[0], c[1] - 1) in cells and (c[0], c[1] + 1) not in cells]
        if len(cells) != 2 * len(bottoms):
            raise Bad(where + '%s must be two cells high' % kind)
        cells = bottoms
    for i, (x, y) in enumerate(cells):
        p = Part(kind, room, x, y)
        if kind in ('switch', 'door', 'block', 'timed'):
            p.channel = number(0, 3)
        if kind == 'block':
            p.a = int(choice(1, ('bridge', 'wall')) == 'bridge')
        elif kind == 'timed':
            p.a = number(1, 60, 1)
        elif kind == 'chest':
            p.a = CHESTS[choice(0, CHESTS)]
        elif kind == 'enemy':
            p.a = ENEMIES[choice(0, ENEMIES)]
        elif kind == 'push':
            m = re.fullmatch(r'(\d+),(\d+)', args[i])
            if not m or int(m[1]) >= room.w or int(m[2]) >= room.h:
                raise Bad(where + 'push: every block needs an end cell inside the room')
            p.a, p.b = room.x + int(m[1]), room.y + int(m[2])
        parts.append(p)
    return parts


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
            if c not in '#.' and c not in room.decl:
                raise Bad(where + 'unknown letter "%s" at %d,%d' % (c, x - room.x, y - room.y))
            fort.owner[x, y] = room
            fort.grid[y][x] = '#' if c == '#' else '.'
            if c not in '#.':
                cells.setdefault(c, []).append((x, y))
        for letter in room.decl:
            if letter not in cells:
                raise Bad(where + 'letter "%s" is not on the map' % letter)
            room.parts += build_part(fort, room, letter, cells[letter])
        for kind, most in LIMITS.items():
            if sum(p.kind == kind for p in room.parts) > most:
                raise Bad(where + 'more than %d of %s' % (most, kind))
        for p in room.parts:
            if p.kind == 'push' and fort.grid[p.b][p.a] == '#':
                raise Bad(where + 'a push block ends inside a wall')
            if p.kind in counts:  # A number in the stronghold: its bit in the saved state.
                p.b = counts[p.kind]
                counts[p.kind] += 1
                if counts[p.kind] > 8:
                    raise Bad(where + 'more than 8 of %s in the stronghold' % p.kind)
    if len(fort.owner) != fort.w * fort.h:
        raise Bad(name + ': the rooms leave a gap in the sheet')
    fort.parts = [p for room in fort.rooms for p in room.parts]
    if sum(p.kind == 'boss' for p in fort.parts) != 1 or sum(p.kind == 'lantern' for p in fort.parts) < 1:
        raise Bad(name + ': needs one boss and a lantern')


def openings(fort, name):
    grid = fort.grid
    for (x, y), room in fort.owner.items():
        for dx, dy in ((1, 0), (0, 1)):
            other = fort.owner.get((x + dx, y + dy))
            if other and other is not room and grid[y][x] != grid[y + dy][x + dx]:
                raise Bad('%s: the openings of rooms %d and %d do not line up at %d,%d' % (name, room.n, other.n, x, y))
        edge = x in (0, fort.w - 1) or y in (0, fort.h - 1)
        if edge and grid[y][x] != '#' and (x or room.n != 1):
            raise Bad('%s: room %d is open to the outside at %d,%d' % (name, room.n, x, y))
    door = [y for y in range(fort.h) if grid[y][0] != '#']
    if len(door) < 2 or door != list(range(door[0], door[-1] + 1)) or len(door) > APRON_ROWS:
        raise Bad(name + ': the entrance must be one opening, 2 to %d high, in the left edge of room 1' % APRON_ROWS)
    fort.entry = door[-1]


class Search:
    """Every state one player can get into. A state is (x, y, up, across, dyn): the cell of the feet, what is left of the
    jump, and dyn = (finished rooms, room, channels, push cells, open locks, has key). Rooms start over when left."""
    def __init__(self, fort, tall, up, across, midair, without=None):
        self.fort, self.tall, self.up, self.across, self.midair, self.without = fort, tall, up, across, midair, without
        self.cache = {}
        self.start = {r.n: tuple((p.x, p.y) for p in r.parts if p.kind == 'push') for r in fort.rooms}
        self.part_cells = {}
        for p in fort.parts:
            for i in range(2 if p.kind in TWO_HIGH else 1):
                if p.kind != 'push':
                    self.part_cells[p.x, p.y - i] = p

    def solid(self, x, y, dyn):
        if y < 0 or y >= self.fort.h or x < 0 or x >= self.fort.w:
            return True
        key = (x, y, dyn[:5])
        if key not in self.cache:
            self.cache[key] = self.solid_now(x, y, dyn)
        return self.cache[key]

    def solid_now(self, x, y, dyn):
        done, here, channels, push, locks = dyn[:5]
        if self.fort.grid[y][x] == '#':
            return True
        room = self.fort.owner[x, y]
        finished = room.n <= done
        blocks = [(p.a, p.b) for p in room.parts if p.kind == 'push'] if finished else \
            push if room.n == here else self.start[room.n]
        if (x, y) in blocks:
            return True
        p = self.part_cells.get((x, y))
        if not p:
            return False
        on = room.n == here and channels >> p.channel & 1
        return {'switch': True, 'door': not (finished or on), 'block': p.a if finished else on,
                'timed': finished or on, 'lock': not (finished or locks >> p.b & 1)}.get(p.kind, False)

    def fits(self, x, y, dyn):
        return not any(self.solid(x, y - i, dyn) for i in range(self.tall))

    def settle(self, push, dyn):
        """Push blocks fall until they rest."""
        push, moved = list(push), True
        while moved:
            moved = False
            for i, (x, y) in enumerate(push):
                if not self.solid(x, y + 1, dyn[:3] + (tuple(push),) + dyn[4:]):
                    push[i], moved = (x, y + 1), True
        return tuple(push)

    def actions(self, x, y, dyn):
        done, here, channels, push, locks, key = dyn
        if here <= done:
            return
        for p in self.fort.rooms[here - 1].parts:
            if p is self.without or abs(p.x - x) > 1:
                continue
            if p.kind == 'switch' and p.y - 1 <= y <= p.y + 1:
                yield done, here, channels ^ 1 << p.channel, push, locks, key
            if p.y - 1 <= y <= p.y:
                if p.kind == 'chest' and p.a == CHESTS['key'] and not key and not locks:
                    yield done, here, channels, push, locks, 1
                if p.kind == 'lock' and key and not locks >> p.b & 1:
                    yield done, here, channels, push, locks | 1 << p.b, 0
        for d in (-1, 1):
            if (x + d, y) in push and not self.solid(x + 2 * d, y, dyn) and (x + 2 * d, y) not in self.part_cells:
                if self.without and self.without.kind == 'push' and self.without.room.n == here:
                    continue  # A room's push blocks count as one part.
                i = push.index((x + d, y))
                moved = push[:i] + ((x + 2 * d, y),) + push[i + 1:]
                if self.fort.owner[moved[i]].n == here:
                    yield done, here, channels, self.settle(moved, dyn), locks, key

    def moves(self, state):
        x, y, up, across, dyn = state
        ground = self.solid(x, y + 1, dyn)
        if ground:
            up, across = self.up, self.across
        if ground or self.midair:
            for new in self.actions(x, y, dyn):
                yield x, y, 0 if ground else up, across, new
        steps = []
        if ground:
            steps += [(x + d, y, 0, across) for d in (-1, 1)]  # Walking, also off an edge.
        else:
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
                done = max(dyn[0], room - 1) if room == dyn[1] + 1 else dyn[0]
                new = (done, room, 0, self.start[room], dyn[4], dyn[5])
            if self.solid(nx, ny + 1, new):
                nup, nacross = 0, 0  # Standing states are all alike.
            yield nx, ny, nup, nacross, new

    def run(self):
        first = (0, self.fort.entry, 0, 0, (0, 1, 0, self.start[1], 0, 0))
        self.back, todo = {first: []}, [first]
        while todo:
            state = todo.pop()
            if state == 'out':
                continue
            for new in self.moves(state):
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


def play(fort, name):
    boss = next(p for p in fort.parts if p.kind == 'boss').room
    careful = Search(fort, 2, 3, 4, False).run()
    missing = {r.n for r in fort.rooms} - careful.rooms()
    if missing:
        raise Bad('%s: a careful player cannot get into room %d' % (name, min(missing)))
    ways_out = {(p.x, p.y) for p in fort.parts if p.kind in ('exit', 'pipe')}
    for what, goal in (('the boss', lambda s: s != 'out' and s[4][1] == boss.n),
                       ('the way out', lambda s: s == 'out' or s[:2] in ways_out)):
        lost = [s for s in careful.lost(goal) if s != 'out']
        if lost:
            raise Bad('%s: room %d: %s cannot be reached any more from %d,%d' % (name, lost[0][4][1], what, *lost[0][:2]))
    for p in fort.parts:
        if p.kind in ('switch', 'push', 'lock') or (p.kind == 'chest' and p.a == CHESTS['key']):
            if max(Search(fort, 1, 5, 9, True, p).run().rooms()) > p.room.n:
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
    print('%s: ok, %d rooms, %d states' % (name, len(fort.rooms), states))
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
            out += ['  {kFort%s, %d, %d, %d, %d, %d},' % (KINDS[p.kind], p.x, p.y, p.channel, p.a, p.b) for p in r.parts]
            rooms.append('  {%d, %d, %d, %d, %d, %d},' % (r.x, r.y, r.w, r.h, first, len(r.parts)))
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
    forts = [check(p) for p in sorted(glob.glob(os.path.join(HERE, '*.txt')))]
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
