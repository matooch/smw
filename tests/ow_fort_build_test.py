"""The stronghold checker (ticket 082): the committed header matches the room files, and broken rooms are refused."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
BUILD = os.path.join(ROOT, 'assets', 'forts', 'build.py')
with open(os.path.join(ROOT, 'assets', 'forts', '1-root-fort.txt')) as f:
    GOOD = f.read()
with open(os.path.join(ROOT, 'assets', 'forts', '2-spore-keep.txt')) as f:
    CAPS = f.read()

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


def check(text):
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, 'fort.txt')
        with open(path, 'w') as out:
            out.write(text)
        run = subprocess.run([sys.executable, BUILD, path], capture_output=True, text=True)
        return run.returncode, run.stdout + run.stderr


assert subprocess.run([sys.executable, BUILD, '--check']).returncode == 0
for good, what, old, new, reason in [(GOOD,) + b for b in BROKEN] + [(CAPS,) + b for b in BROKEN_CAPS]:
    assert good.count(old) >= 1, what
    code, said = check(good.replace(old, new, 1))
    assert code and reason in said, '%s: %s' % (what, said)
print('ok (%d broken maps refused)' % len(BROKEN + BROKEN_CAPS))
