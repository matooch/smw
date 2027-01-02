#!/usr/bin/env python3
"""Ticket 311, for the release builds: does the packed launcher PROGRAM start, run the game's ROM tool, and open its window?
Usage: python3 tests/launcher_smoke.py PROGRAM"""
import json
import os
import subprocess
import sys
import tempfile
import time
import urllib.request

program = os.path.abspath(sys.argv[1])
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as home:
    env = dict(os.environ, SMW_LAUNCHER_HOME=home, SMW_LAUNCHER_PORT='47995')

    log = os.path.join(home, 'log')
    r = subprocess.run([program, '--restool', log, os.path.join(root, 'assets', 'restool.py'), '-r', 'none.sfc'], env=env, timeout=60, cwd=home)
    with open(log) as f:
        text = f.read()
    assert r.returncode == 1 and 'No ROM found' in text, (r.returncode, text)  # So all its imports were there.
    print('ok: the ROM tool runs')

    p = subprocess.Popen([program], env=dict(env, SMW_LAUNCHER_QUIET='1'))
    for _ in range(120):
        if os.path.exists(os.path.join(home, 'address')):
            break
        time.sleep(.5)
    with open(os.path.join(home, 'address')) as f:
        url, secret = f.read().split('#')

    def ask(name):
        return json.load(urllib.request.urlopen(urllib.request.Request(url + 'api/' + name, b'{}', {'X-Launcher': secret}), timeout=30))

    assert ask('state')['ready'] is False
    assert b'<title>' in urllib.request.urlopen(url, timeout=30).read()
    ask('quit')
    assert p.wait(30) == 0
    print('ok: the page and its questions')

    if sys.platform != 'linux':  # There the page opens in the browser.
        assert subprocess.run([program], env=dict(env, SMW_LAUNCHER_SMOKE='1'), timeout=90).returncode == 0, 'the window did not load its page'
        print('ok: the window')
