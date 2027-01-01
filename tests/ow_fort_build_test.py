"""The stronghold checker (ticket 082): the committed header matches the room files, and broken rooms are refused."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
BUILD = os.path.join(ROOT, 'assets', 'forts', 'build.py')
with open(os.path.join(ROOT, 'assets', 'forts', '1-root-fort.txt')) as f:
    GOOD = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '15-lookout.txt')) as f:
    LOOKOUT = f.read()
BROKEN_LOOKOUT = [
    ('captain no longer guards the door', 'V captain 0', 'V captain 1', 'cannot get into room 6'),
    ('wall across the runway', 'A.......................', 'A..........#............', 'clear 24-wide runway'),
]
with open(os.path.join(ROOT, 'assets', 'forts', '16-cloud-nest.txt')) as f:
    NEST = f.read()
BROKEN_NEST = [
    ('unguarded nest', 'G cloudguy 0', 'G cloudguy 1', 'cannot get into room 6'),
    ('cloud cut short', '#..####....####....####..#', '#...###....####....####..#', 'five clouds'),
]
with open(os.path.join(ROOT, 'assets', 'forts', '17-wreck.txt')) as f:
    WRECK = f.read()
BROKEN_WRECK = [
    ('unguarded wreck', 'G swarm 0', 'G swarm 1', 'cannot get into room 6'),
    ('low water in the hold', 'water 1 4 4 off', 'water 1 5 5 off', 'flooded hold'),
    ('broken pillar', '#.......##......##.......#', '#...............##.......#', 'two pillars'),
]
with open(os.path.join(ROOT, 'assets', 'forts', '2-spore-keep.txt')) as f:
    CAPS = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '3-sunken-fort.txt')) as f:
    WATER = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '4-cloud-tower.txt')) as f:
    CLOUDS = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '5-haunted-manor.txt')) as f:
    MANOR = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '6-ruined-fortress.txt')) as f:
    RUINS = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '7-magma-citadel.txt')) as f:
    CITADEL = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '8-bowsers-castle.txt')) as f:
    CASTLE = f.read()

# (what is wrong, text to replace, its replacement, the reason the checker must give)
BROKEN = [
    ('a short line', '#......a......######\n', '#......a......#####\n', 'the map is not 20x10'),
    ('an unknown letter', '#....L.g...g.A..K..#', '#....L.g.q.g.A..K..#', 'unknown letter "q"'),
    ('a gap in the sheet', 'room 9 at 50,20 10x10', 'room 9 at 50,20 9x10', 'not 9x10'),
    ('openings that do not meet', '####.............a..\n', '####.............a.#\n', 'do not line up'),
    ('a step out of reach', '#........BB.....####', '#...............####', 'cannot get into room 3'),
    ('a ledge an expert reaches', '#...............####\n#............BB.####\n', '#...............####\n#..........##BB.####\n',
     'an expert gets past without the switch'),
    ('steps that vanish for good', '  B block 0 bridge\n', '  B block 0 wall\n', 'the boss cannot be reached any more'),
]
BROKEN_CAPS = [
    ('half a cap', '.....^^...^^..######', '.....^^...^...######', 'cap must be two cells wide'),
    ('a height without its cap', '.....^^...^^..######', '.....^^.......######', 'cannot get into room 2'),
    ('a cap nobody needs', '#.........o...######', '#..........##.######', 'an expert gets past without the cap'),
    ('a cap that never wakes', '  a switch 0               # wakes the cap and shuts itself in\n', '  a switch 1\n', 'cannot get into room 4'),
    ('no gate', '  Z gate ', '  Z door 0 ', 'needs a boss, or a gate'),
    ('a vault without a way out', '  H pipe', '  H lantern', 'a vault with a chest and a pipe'),
]
DOORS = CASTLE[CASTLE.index('#........Z.........#'):CASTLE.index('room 9 at')]
BROKEN_CASTLE = [
    ('a section off the sheet', 'room 16 at 164,0', 'room 16 at 165,0', 'overlaps another room or leaves the sheet'),
    ('a welcome whose switch does nothing', '  a switch 0\nmap', '  a switch 1\nmap', 'cannot get into room 4'),
    ('hatches that never open long enough', 'beat 240 120 0 ', 'beat 240 239 0 ', 'must be 30 to 210'),
    ('a shaft without its upper caps', '#.^^...####', '#......####', 'hatches and other beats do not mix'),
    ('a valve that opens nothing', '  v valve 0\n', '  v valve 1\n', 'cannot get into room 6'),
    ('one notch too few', '######.#...#.####', '######.#...######', 'a push block ends inside a wall'),
    ('a guard post nobody leaves', '  a switch 0               # away', '  a switch 1               # away', 'cannot get into room 7'),
    ('a ceiling over the step', '####..########', '#..###########', 'cannot get into room 7'),
    ('a hole beside a great door', DOORS, DOORS.replace('Z.........#', 'Z..........', 1).replace('\n###########..', '\n.##########..', 1), 'open past the great door'),
    ('an enemy under the crushers', '#######..#U.......U#pUC', '#######..#U..m....U#pUC', 'enemies that can walk under them'),
    ('a crusher over a lift', '#...#XX##...............#YY#....##\n#...#XX##', '#...###XX...............#YY#....##\n#...###XX', 'comes down on a lift'),
    ('works without lifts', '#########LLL............#####MMM##', '#########LLL#################MMM##', 'crush its rider'),
    ('a gallery that stays dark', '  O push 14,6              # its trench has the plate at both ends, so that no push can be a wrong one\n  p plate 0', '  O push 14,6\n  p plate 1', 'cannot get into room 10'),
    ('a gallery with nothing but paint', '  R passage 22,12', '  R false 1,3', 'cannot get into room 10'),
    ('a dark wall of air', '  W shy wall', '  W ghost wall', 'no way on from'),
    ('a shut door that keeps someone in', '  V passage 21,12', '  V false 9,12', 'no way on from'),
    ('teams that only wait', '  q plate 1\n  r plate 2', '  q plate 2\n  r plate 1', 'an expert gets past without the plate'),
    ('a bridge with a hole', '.A##############s.', '.A######.#######s.', 'the bridge is not whole, or its lava runs out'),
    ('a bridge nobody needs', '  A door 0                 # opens', '  A door 1                 # opens', 'cannot get into room 12'),
    ('a lantern in his room', '  A door 0                 # opens', '  A lantern                # opens', 'nothing else but doors'),
    ('a start on the bridge', '.A#............#..\n.A##############s.', '.A#.....s......#..\n.A##############..', 'nothing stands on a bridge that falls'),
    ('a wheel out of reach', '  R guard 0 3 14 13 ', '  R guard 0 3 14 12 ', 'a guard needs a bridge of 12 tiles'),
    ('a section without its last door', '  Z gate                   # to section III', '  Z exit                   # to section III', 'cannot get into room 13'),
    ('a torch nobody gets to', '  y passage 1,5 5\n', '  y passage 1,5 4\n', 'every torch needs a passage to it'),
    ('two torches in one', '  q torch 5\n', '  q torch 4\n', 'every torch needs a passage to it'),
    ('torches that open nothing', '  r torch 7\n  A door torches\n', '  r torch 7\n  A door 0\n', 'every torch needs a passage to it'),
    ('lava stairs without the lift', '  L lift 11,10\n', '  L lift 11,10 1\n', 'cannot get into room 14'),
    ('lava too fast for the stairs', '  lava 0 90 25 11 2 ', '  lava 0 40 25 11 2 ', 'ahead of the lava'),
    ('a stretch that leads into another', '  U passage 2,9            # back', '  U passage 2,13           # back', 'cannot get into room 15'),
    ('the second switch on the first door', '  b switch 3\n', '  b switch 0\n', 'cannot get into room 16'),
    ('a valve for other water', '  water 1 15 10 off ', '  water 2 15 10 off ', 'a torch cannot be reached'),
    ('no cap', '  c cap                    # like the spore', '  c exit                   # like the spore', 'a torch cannot be reached'),
]
HOUSES = {}
for name in ('10-crooked-house', '11-whisper-hall', '12-hollow-manor'):
    with open(os.path.join(ROOT, 'assets', 'forts', name + '.txt')) as f:
        HOUSES[name] = f.read()
# Ghost houses (ticket 088a): every puzzle room needs its parts, and Big Boo a bare hall with a door that he alone opens.
BROKEN_HOUSES = {'10-crooked-house': [
    ('a hall with two false doors', '  R passage 11,7\n', '  R false 1,7\n', 'cannot get into room 2'),
    ('a wall of light', '  W shy wall\n', '  W ghost wall\n', 'an expert gets past without the lamp'),
    ('a pit for good', '  D false 1,4 ', '  D passage 15,7 ', 'expected a cell of the room to stand in'),
    ('stairs that stay', '  G ghost bridge\n', '  G shy bridge\n', 'an expert gets past without the lamp'),
    ('a hall that opens by itself', '  A door 0\nmap', '  A exit\nmap', 'has the room before the last one to himself'),
    ('a door on another channel', '  A door 0\nmap', '  A door 1\nmap', 'cannot get into room 5'),
    ('a pillar in the hall', '#........V.......#', '#....#...V.......#', 'needs a bare hall'),
    ('no lantern before him', '  P lantern\n', '  P exit\n', 'needs one boss and a lantern'),
    ('a vault without a way out', '  H pipe\n', '  H lantern\n', 'a vault with a chest and a pipe'),
], '11-whisper-hall': [
    ('nothing but paint', '  q portrait 1\n', '  q portrait\n', 'cannot get into room 2'),
    ('a door for one lamp', '  B door 0&1 ', '  B door 0 ', 'an expert gets past without the lamp'),
    ('a ring out of step', '  r ring 3 3 420\n', '  r ring 3 3 421\n', 'the period must divide'),
    ('a wall that is only there in the light', '  W shy wall\n', '  W ghost wall\n', 'an expert gets past without the lamp'),
], '12-hollow-manor': [
    ('five doors in a row', '  Q order 4 13,7\n', '  Q order 3 13,7\n', 'order needs doors 1 to 4'),
    ('a last door that leads nowhere', '  Q order 4 13,7\n', '  Q order 4 8,7\n', 'cannot get into room 2'),
    ('a key that hangs for good', '  S shy bridge\n', '  S ghost bridge\n', 'cannot get into room 4'),
    ('a lock without a key', '  K chest key falls\n', '  K chest supply falls\n', 'cannot get into room 4'),
]}
BROKEN_WATER = [
    ('water that leaves its room', '  water 0 15 7 off\n', '  water 0 14 7 off\n', 'the water runs out at 17,14'),
    ('a gate room whose lantern is off its floor', '#Z......\n#ZP.C.e.\n', '#ZP.....\n#Z#.C.e.\n', 'must be its floor'),
    ('a coin under water', '#####.........RRR###', '#####..o......RRR###', 'a coin under water at 7,12'),
    ('a raft under a ledge', '#####............###\n######...........###', '#####............###\n######.......#...###', 'would crush its rider'),
    ('a raft too short', '#####.........RRR###', '#####.........RR.###', 'raft must be 3 cells wide'),
    ('a valve nobody needs', '  water 0 12 6 on\n  v valve 0\n  R raft', '  water 0 7 6 on\n  v valve 0\n  R raft', 'gets past without the switch'),
    ('no way back to low water', '  v valve 0                # at the bottom, reached at both levels\n', '  v switch 2\n', 'cannot get into room 4'),
]

BROKEN_CLOUDS = [
    ('a beat out of step with the clock', '  A beat 180 120 0\n', '  A beat 190 120 0\n', 'the period must divide'),
    ('a beat too far away', '####..AAAA........CCCC.......#', '####..AAAA..................C#', 'cannot get into room 2'),
    ('a beat nobody needs', '#..................BBBBCCCC###', '#.................#BBBBCCCC###', 'an expert gets past without the beat'),
    ('a lift too short', '#.............LLL###.........#', '#..............LL###.........#', 'lift must be 3 cells wide'),
    ('a lift askew', '  L lift 2,4 ', '  L lift 2,5 ', 'straight across or straight up'),
    ('a lift under a ledge', '##.oo........................#', '##.oo...#....................#', 'would crush its rider'),
    ('a lift nobody calls', '  L lift 12,3 0\n', '  L lift 12,3 1\n', 'cannot get into room 5'),
    ('a lift nobody needs', '#...............####.........#', '#..........##...####.........#', 'an expert gets past without the'),
    ('two paces on one channel', '  L lift 7,6\n  M lift 10,5 ', '  L lift 7,6 0\n  M lift 3,5 0 ', 'must go equally far'),
    ('a lift out of step with the clock', '  M lift 10,5 ', '  M lift 11,5 ', 'go 5, 6, 12 or 19 cells'),
]

BROKEN_MANOR = [
    ('a door into the wall', '  R passage 14,8\n', '  R passage 12,8\n', 'expected a cell of the room to stand in'),
    ('only false doors', '  R passage 14,8\n', '  R false 1,8\n', 'cannot get into room 2'),
    ('nothing to be shy of', '  W shy wall\n', '  W ghost wall\n', 'an expert gets past without the lamp'),
    ('no stairs', '  G ghost bridge\n', '  G shy bridge\n', 'an expert gets past without the lamp'),
    ('a door that waits for no lamp', '  c lamp 1 12\n', '  c lamp 2 12\n', 'cannot get into room 6'),
    ('the wrong portrait', '  A door 1\n  P', '  A door 2\n  P', 'cannot get into room 5'),
    ('a turn left out', '  Q order 4 3,8\n', '  Q passage 3,8\n', 'order needs doors 1 to 4'),
    ('a key without the way back', '  U passage 13,8 ', '  U false 27,8 ', 'the gate cannot be reached any more'),
    ('lamps that disagree', '  a lamp 0 8 spare ', '  R lamp 0 9\n  a lamp 0 8 spare ', 'twice'),
    ('a circle that does not close', 'ring 4 3 420', 'ring 4 3 428', 'the period must divide'),
]

BROKEN_RUINS = [
    ('a crusher cut in half', '###.XX...YY...ZZ####\n###.XX', '###.XX...YY...ZZ####\n###..X', 'crusher must be two cells wide'),
    ('a crusher out of step with the clock', '  X crusher 240 0\n  Y crusher 240 180\n', '  X crusher 230 0\n  Y crusher 240 180\n', 'the period must divide'),
    ('a crusher that hardly rests', '  X crusher 180 0\n', '  X crusher 120 0\n', 'leave 60 frames to pass'),
    ('a door without a weight', '  p plate 0\n  O push 13,8\n', '  p plate 1\n  O push 13,8\n', 'cannot get into room 3'),
    ('a plate the block never gets to', '#####p...O...p######', '#####p...O...#######', 'push'),
    ('a door that shuts before anyone gets there', '  q plate 1 5\n', '  q plate 1\n', 'cannot get into room 4'),
    ('a key that opens no doors', '  K chest key 0 30 ', '  K chest key 1 30 ', 'cannot get into room 7'),
]

BROKEN_CITADEL = [
    ('lava too fast to walk ahead of', '  lava 0 80 13 6 6 ', '  lava 0 60 13 6 6 ', 'ahead of the lava'),
    ('lava in no hurry at all', '  lava 0 60 13 6 key', '  lava 0 250 13 6 key', 'expected one "lava'),
    ('lava on the door\'s channel', '  lava 3 130 13 6 14', '  lava 0 130 13 6 14', 'channel of its own'),
    ('a key room without a key', '  K chest key', '  K chest supply', 'key'),
    ('no pool', '#########..###..####\n#########..###..####\n#########..###..####', '####################\n####################\n####################', 'pool'),
    ('the right way closed', '###..#..##.#oo#..###', '###..#..##.#oo######', 'cannot get into room 3'),
    ('a plate that opens nothing', '  p plate 0\n  D door 0', '  p plate 1\n  D door 0', 'cannot get into room 6'),
]


def check(text):
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, 'fort.txt')
        with open(path, 'w') as out:
            out.write(text)
        run = subprocess.run([sys.executable, BUILD, path], capture_output=True, text=True)
        return run.returncode, run.stdout + run.stderr


assert subprocess.run([sys.executable, BUILD, '--check']).returncode == 0
for good, what, old, new, reason in [(GOOD,) + b for b in BROKEN] + [(LOOKOUT,) + b for b in BROKEN_LOOKOUT] + \
        [(NEST,) + b for b in BROKEN_NEST] + [(WRECK,) + b for b in BROKEN_WRECK] + \
        [(CAPS,) + b for b in BROKEN_CAPS] + [(WATER,) + b for b in BROKEN_WATER] + \
        [(CLOUDS,) + b for b in BROKEN_CLOUDS] + [(MANOR,) + b for b in BROKEN_MANOR] + \
        [(RUINS,) + b for b in BROKEN_RUINS] + [(CITADEL,) + b for b in BROKEN_CITADEL] + [(CASTLE,) + b for b in BROKEN_CASTLE] + \
        [(HOUSES[h],) + b for h in HOUSES for b in BROKEN_HOUSES[h]]:
    assert good.count(old) >= 1, what
    code, said = check(good.replace(old, new, 1))
    assert code and reason in said, '%s: %s' % (what, said)
print('ok (%d broken maps refused)' % len(BROKEN + BROKEN_LOOKOUT + BROKEN_NEST + BROKEN_WRECK + BROKEN_CAPS + BROKEN_WATER + BROKEN_CLOUDS + BROKEN_MANOR + BROKEN_RUINS + BROKEN_CITADEL + BROKEN_CASTLE + sum(BROKEN_HOUSES.values(), [])))
