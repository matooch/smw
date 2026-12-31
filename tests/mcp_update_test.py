"""The update tools of tools/smw_mcp.py, with a folder in place of the host: python3 tests/mcp_update_test.py"""
import json
import os
import pathlib
import subprocess
import sys
import tempfile

TOOL = pathlib.Path(__file__).parent.parent / 'tools/smw_mcp.py'


def run(folder, *calls):
    env = {k: v for k, v in os.environ.items() if k != 'SMW_UPDATE_DIR'}
    if folder:
        env['SMW_UPDATE_DIR'] = str(folder)
    rows = [{'jsonrpc': '2.0', 'id': 0, 'method': 'tools/list'}] + [
        {'jsonrpc': '2.0', 'id': i + 1, 'method': 'tools/call', 'params': {'name': n, 'arguments': a}} for i, (n, a) in enumerate(calls)]
    out = subprocess.run([sys.executable, TOOL], env=env, text=True, capture_output=True, timeout=30, check=True,
                         input='\n'.join(map(json.dumps, rows)) + '\n').stdout
    listed, *answers = map(json.loads, out.splitlines())
    return ({t['name'] for t in listed['result']['tools']},
            [(a['result']['isError'], a['result']['content'][0]['text']) if 'result' in a else a['error']['code'] for a in answers])


names, answers = run(None, ('update_server', {}))
assert 'update_server' not in names and answers == [-32602], (names, answers)
with tempfile.TemporaryDirectory() as t:
    folder = pathlib.Path(t)
    request, status = folder / 'request', folder / 'status'
    request.mkdir()
    status.mkdir()
    names, answers = run(folder, ('update_status', {}), ('update_server', {'force': 'yes'}), ('update_server', {'when': 1}))
    assert {'update_server', 'update_status', 'players'} <= names
    assert answers[0] == (False, 'No update has run yet') and answers[1][0] and answers[2][0], answers
    assert not os.listdir(request)
    (status / 'status').write_text('UPDATED\nold\n')
    _, answers = run(folder, ('update_server', {}), ('update_server', {}), ('update_status', {}))
    assert os.listdir(request) == ['update'] and 'already waiting' in answers[1][1], answers
    assert answers[2][1].startswith('WAITING'), answers  # Not the old result.
    (request / 'update').unlink()
    _, answers = run(folder, ('update_status', {}), ('update_server', {'force': True}))
    assert answers[0] == (False, 'UPDATED\nold') and os.listdir(request) == ['force'], answers
    (request / 'force').unlink()
    request.rmdir()
    assert run(folder, ('update_server', {}))[1][0][0]  # No folder: an error, not a crash.
print('mcp update ok')
