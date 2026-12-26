#!/usr/bin/env python3
"""0037 R4 stdio integration suite for yanos_image_list/read/import."""
import argparse
import base64
import fcntl
import hashlib
import json
import os
from pathlib import Path
import select
import struct
import subprocess
import sys
import tempfile
import time
import zlib

META = {'io.modelcontextprotocol/protocolVersion': '2026-07-28',
        'io.modelcontextprotocol/clientCapabilities': {}}
TOOLS_0033_SHA256 = '3bbd05c5c7e5adfef17122dbf46a10b2704ee960c8cddf6a163a176c72bab4a2'
BASELINE_TOOLS_SHA256 = {
    (0, 0, 0): TOOLS_0033_SHA256,
    (1, 0, 0): '06064af069202df525140bcde8eeed540b20a70219fbac1cd17aadecef39e53e',
    (0, 1, 0): 'ba3ad734782509b9ab5a276f154e24e0d2172ae7365a59c14f19e074a58b2830',
    (1, 1, 0): 'cff29342bba39087a8cf875c6890866720e21e60ae640c6c4d1eba94899a90fa',
    (0, 0, 1): '49bb0195dffcf0c0f885cbdd6e7c0286ad37f919506e35815ae0aa34c5f5ab5a',
    (1, 0, 1): '301387e0d9a808d0495790507d58648f781168a80e4fb6705b7b404b5ea1dcfc',
    (0, 1, 1): 'ad0d42ac43a8cc7e757aada12d7deecd5b243f06b51c8984536b3685604296a7',
    (1, 1, 1): '938879dd7820f38e6efab3bf3a2d2cbfa493b28abbb6c83e488dc016bcb3c92d',
}
IMAGE_MAX = 1572864
STD_MAX = 1048576
PNG_MAGIC = b'\x89PNG\r\n\x1a\n'


def json_member(raw, key):
    marker = b'"' + key.encode() + b'":'
    start = raw.index(marker) + len(marker)
    depth = 0; quoted = escaped = False
    for i in range(start, len(raw)):
        c = raw[i:i + 1]
        if quoted:
            if escaped: escaped = False
            elif c == b'\\': escaped = True
            elif c == b'"': quoted = False
        elif c == b'"': quoted = True
        elif c in (b'[', b'{'): depth += 1
        elif c in (b']', b'}'):
            depth -= 1
            if depth == 0: return raw[start:i + 1]
    raise AssertionError(('unterminated', key))


class Wire:
    def __init__(self, args, env=None):
        self.p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, env=env)
        self.buf = b''; self.last_length = 0

    def send(self, method, ident=1, params=None):
        obj = {'jsonrpc': '2.0', 'id': ident, 'method': method,
               'params': dict(params or {}, _meta=dict(META))} if ident is not None else {
               'jsonrpc': '2.0', 'method': method, 'params': dict(params or {})}
        self.p.stdin.write(json.dumps(obj, separators=(',', ':')).encode() + b'\n')
        self.p.stdin.flush()

    def read_line(self, max_len=STD_MAX, timeout=20):
        deadline = time.monotonic() + timeout
        while b'\n' not in self.buf:
            left = deadline - time.monotonic()
            if left <= 0 or not select.select([self.p.stdout], [], [], max(0, left))[0]:
                raise RuntimeError('timeout waiting for MCP frame')
            chunk = os.read(self.p.stdout.fileno(), 65536)
            if not chunk:
                raise RuntimeError(('server exited early', self.p.poll(), self.p.stderr.read()))
            self.buf += chunk
        line, self.buf = self.buf.split(b'\n', 1)
        self.last_length = len(line)
        assert len(line) <= max_len, ('output_bound', len(line), max_len)
        return line

    def get(self, max_len=STD_MAX, timeout=20):
        return json.loads(self.read_line(max_len, timeout))

    def close(self, rc=0):
        if not self.p.stdin.closed: self.p.stdin.close()
        self.p.wait(timeout=15)
        extra, err = self.p.stdout.read(), self.p.stderr.read()
        self.p.stdout.close(); self.p.stderr.close()
        assert self.p.returncode == rc, ('exit_code', rc, self.p.returncode, err)
        assert self.buf + extra == b'', ('unexpected_extra', self.buf + extra)


def tool_val(reply, ident=1, code=None, image=False):
    assert reply['id'] == ident and reply['result']['resultType'] == 'complete'
    r = reply['result']
    assert r['isError'] is (code is not None), r
    if code is not None:
        assert 'structuredContent' not in r and len(r['content']) == 1
        val = json.loads(r['content'][0]['text'])
        assert val == {'code': code}, (code, val)
        return val
    if image:
        assert len(r['content']) == 2
        assert r['content'][0]['type'] == 'image'
        assert r['content'][1]['type'] == 'text'
        val = json.loads(r['content'][1]['text'])
        assert val == r['structuredContent'] and 'data' not in val
        return r['content'][0], val
    assert len(r['content']) == 1 and r['content'][0]['type'] == 'text'
    val = json.loads(r['content'][0]['text'])
    assert val == r['structuredContent']
    return val


def build_image(files, capacity=63, min_blocks=0):
    block = 4096; dir_blocks = (capacity + 1) // 64
    blocks = max(min_blocks, dir_blocks + 1, dir_blocks + sum((len(d) + block - 1) // block if d else 0 for _, d in files))
    raw = bytearray(blocks * block); raw[0:8] = b'YANFS01\x00'
    struct.pack_into('<IIII', raw, 8, 1, block, blocks, capacity)
    lba = dir_blocks
    for slot, (name, data) in enumerate(files):
        enc = name.encode('ascii'); at = 64 + slot * 64
        raw[at:at + len(enc)] = enc
        cnt = (len(data) + block - 1) // block if data else 0
        struct.pack_into('<III', raw, at + 32, len(data), lba if cnt else 0, cnt)
        if data: raw[lba * block:lba * block + len(data)] = data
        lba += cnt
    crc = zlib.crc32(raw[:60] + b'\x00\x00\x00\x00' + raw[64:dir_blocks * block])
    struct.pack_into('<I', raw, 60, crc & 0xFFFFFFFF)
    return bytes(raw)


def main():
    p = argparse.ArgumentParser()
    for k in ('server', 'fault', 'mkfs', 'run'):
        p.add_argument('--' + k, required=True)
    p.add_argument('--guest', default='')
    args = p.parse_args()
    server, fault, mkfs, runner = [Path(x).resolve() for x in (args.server, args.fault, args.mkfs, args.run)]
    for path in (server, fault, mkfs, runner):
        if not path.is_file():
            sys.exit(f'FAIL missing binary: {path}')
    with tempfile.TemporaryDirectory(prefix='yan-mcp-img-') as tmp:
        root = Path(tmp)
        disk = root / 'notes.img'
        imp = root / 'import'; imp.mkdir(mode=0o700)
        base = ['--disk-image', str(disk), '--index', str(root / 'idx'),
                '--model', str(root / 'mod'), '--runner', str(root / 'run')]
        # 1. CLI option validation errors (exit 2, ERROR USAGE)
        for bad in (['--allow-image', '--allow-image'], ['--allow-image=1'],
                    ['--allow-image', 'x'], ['--image-import-dir'],
                    ['--image-import-dir', ''],
                    ['--image-import-dir', str(imp), '--image-import-dir', str(imp)]):
            pr = subprocess.run([str(server), *base, *bad], capture_output=True, timeout=5)
            assert (pr.returncode, pr.stdout, pr.stderr) == (2, b'', b'ERROR USAGE\n'), (bad, pr.returncode, pr.stderr)
        # 2. Byte-identical 8 combinations without --allow-image, append order with --allow-image
        disk.write_bytes(build_image([('blocks', b'@block a\nhello\n')], min_blocks=16))
        combos = [(m, w, g) for m in (0, 1) for w in (0, 1) for g in (0, 1)]
        baselines = {}
        for m, w, g in combos:
            flags = (['--allow-meta'] if m else []) + (['--allow-write'] if w else []) + (['--allow-graph'] if g else [])
            wire = Wire([str(server), *base, *flags])
            try:
                wire.send('tools/list')
                raw = wire.read_line()
                rep = json.loads(raw)
                assert rep['result']['_meta']['io.modelcontextprotocol/serverInfo']['version'] == '0035'
                tbytes = json_member(raw, 'tools')
                baselines[(m, w, g)] = tbytes
                assert hashlib.sha256(tbytes).hexdigest() == BASELINE_TOOLS_SHA256[(m, w, g)], (m, w, g)
                for idx, name in enumerate(('yanos_image_list', 'yanos_image_read', 'yanos_image_import')):
                    wire.send('tools/call', ident=10 + idx, params={'name': name, 'arguments': {}})
                    assert wire.get()['error']['code'] == -32602
            finally:
                wire.close()
        for m, w, g in combos:
            flags = (['--allow-meta'] if m else []) + (['--allow-write'] if w else []) + (['--allow-graph'] if g else []) + ['--allow-image']
            wire = Wire([str(server), *base, *flags])
            try:
                wire.send('tools/list')
                raw = wire.read_line()
                rep = json.loads(raw)
                assert rep['result']['_meta']['io.modelcontextprotocol/serverInfo']['version'] == '0035'
                tbytes = json_member(raw, 'tools')
                assert tbytes.startswith(baselines[(m, w, g)][:-1] + b','), (m, w, g)
                tools = rep['result']['tools']
                base_tools = json.loads(baselines[(m, w, g)])
                assert tools[:len(base_tools)] == base_tools
                tail = [t['name'] for t in tools[len(base_tools):]]
                assert tail == (['yanos_image_list', 'yanos_image_read', 'yanos_image_import'] if w else ['yanos_image_list', 'yanos_image_read'])
                if not w:
                    wire.send('tools/call', ident=20, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'a.png', 'name': 'a.png', 'dry_run': True}})
                    assert wire.get()['error']['code'] == -32602
            finally:
                wire.close()
        # 3. Missing/nonexistent --image-import-dir starts cleanly; error order INVALID < DEPENDENCY / NOT_FOUND
        wire = Wire([str(server), '--disk-image', str(root / 'no-such.img'), *base[2:], '--allow-image', '--allow-write'])
        try:
            for idx, (tool, ta) in enumerate((
                ('yanos_image_list', {'offset': 1}),
                ('yanos_image_list', {'offset': 1025, 'expected_source': '0' * 64}),
                ('yanos_image_read', {'name': 'bad.svg'}),
                ('yanos_image_import', {'source_name': '../bad.png', 'name': 'a.png', 'dry_run': True}),
                ('yanos_image_import', {'source_name': 'a.png', 'name': 'a.png'}))):
                wire.send('tools/call', ident=1 + idx, params={'name': tool, 'arguments': ta})
                tool_val(wire.get(), ident=1 + idx, code='INVALID')
        finally:
            wire.close()
        wire = Wire([str(server), *base, '--allow-image', '--allow-write'])
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_image_import', 'arguments': {'source_name': '../bad.png', 'name': 'a.png', 'dry_run': True}})
            tool_val(wire.get(), code='INVALID')
            wire.send('tools/call', ident=2, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'a.png', 'name': 'a.png', 'dry_run': True}})
            tool_val(wire.get(timeout=10), ident=2, code='DEPENDENCY')
        finally:
            wire.close()
        wire = Wire([str(server), *base, '--allow-image', '--allow-write', '--image-import-dir', str(root / 'absent-dir')])
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'a.png', 'name': 'a.png', 'dry_run': True}})
            tool_val(wire.get(), code='NOT_FOUND')
        finally:
            wire.close()
        # 4. Full 1 MiB PNG + error tokens (TOO_LARGE, INVALID_IMAGE, STALE, EXISTS, ASSET_CORRUPT, ASSET_MISSING, IMAGE_INDEX)
        full_png = PNG_MAGIC + bytes(range(256)) * 4095 + bytes(range(248))
        assert len(full_png) == 1048576
        full_sha = hashlib.sha256(full_png).hexdigest()
        (imp / 'full.png').write_bytes(full_png)
        (imp / 'big.png').write_bytes(full_png + b'\x00')
        (imp / 'fake.png').write_bytes(b'<html>not a png</html>')
        (imp / 'other.png').write_bytes(PNG_MAGIC + b'different')
        wire = Wire([str(server), *base, '--allow-image', '--allow-write', '--image-import-dir', str(imp)])
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'big.png', 'name': 'big.png', 'dry_run': True}})
            tool_val(wire.get(), ident=1, code='TOO_LARGE')
            wire.send('tools/call', ident=2, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'fake.png', 'name': 'fake.png', 'dry_run': True}})
            tool_val(wire.get(), ident=2, code='INVALID_IMAGE')
            wire.send('tools/call', ident=3, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'full.png', 'name': 'full.png', 'dry_run': True}})
            prev = tool_val(wire.get(), ident=3)
            assert prev['operation'] == 'image_import_preview' and prev['bytes'] == 1048576 and prev['sha256'] == full_sha
            src = prev['source_sha256']
            wire.send('tools/call', ident=4, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'full.png', 'name': 'full.png', 'expected_source': '0' * 64}})
            tool_val(wire.get(), ident=4, code='STALE')
            wire.send('tools/call', ident=5, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'full.png', 'name': 'full.png', 'expected_source': src}})
            com = tool_val(wire.get(), ident=5)
            assert com['operation'] == 'image_import' and com['previous_source_sha256'] == src
            src2 = com['source_sha256']
            wire.send('tools/call', ident=6, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'other.png', 'name': 'full.png', 'expected_source': src2}})
            tool_val(wire.get(), ident=6, code='EXISTS')
            wire.send('tools/call', ident=7, params={'name': 'yanos_image_read', 'arguments': {'name': 'full.png', 'expected_source': src2}})
            img_c, meta = tool_val(wire.get(max_len=IMAGE_MAX), ident=7, image=True)
            assert STD_MAX < wire.last_length <= IMAGE_MAX
            assert base64.b64decode(img_c['data'], validate=True) == full_png
            assert img_c['mimeType'] == 'image/png' and meta['sha256'] == full_sha and meta['bytes'] == 1048576
            sidecar = Path(os.path.realpath(disk) + '.assets') / 'img' / 'full.png'
            sidecar.write_bytes(b'\x00' + full_png[1:])
            wire.send('tools/call', ident=8, params={'name': 'yanos_image_read', 'arguments': {'name': 'full.png'}})
            tool_val(wire.get(), ident=8, code='ASSET_CORRUPT')
            sidecar.unlink()
            wire.send('tools/call', ident=9, params={'name': 'yanos_image_read', 'arguments': {'name': 'full.png'}})
            tool_val(wire.get(), ident=9, code='ASSET_MISSING')
        finally:
            wire.close()
        # 5. DIRECTORY_FULL, IMAGE_INDEX, IMAGE_LIMIT
        full_dir_disk = root / 'full-dir.img'
        full_dir_disk.write_bytes(build_image([(f'f{i:02d}', b'x') for i in range(63)], capacity=63))
        wire = Wire([str(server), '--disk-image', str(full_dir_disk), *base[2:], '--allow-image', '--allow-write', '--image-import-dir', str(imp)])
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'other.png', 'name': 'new.png', 'dry_run': True}})
            tool_val(wire.get(), code='DIRECTORY_FULL')
        finally:
            wire.close()
        bad_idx_disk = root / 'bad-idx.img'
        bad_idx_disk.write_bytes(build_image([('img.index', b'BAD LINE\n')]))
        wire = Wire([str(server), '--disk-image', str(bad_idx_disk), *base[2:], '--allow-image'])
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_image_list', 'arguments': {}})
            tool_val(wire.get(), code='IMAGE_INDEX')
        finally:
            wire.close()
        lim_sha = hashlib.sha256(PNG_MAGIC + b'x').hexdigest()
        lim_index = ''.join(f'i{i:04d}.png 9 {lim_sha}\n' for i in range(1024)).encode()
        lim_disk = root / 'limit.img'
        lim_disk.write_bytes(build_image([('img.index', lim_index)]))
        wire = Wire([str(server), '--disk-image', str(lim_disk), *base[2:], '--allow-image', '--allow-write', '--image-import-dir', str(imp)])
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'other.png', 'name': 'z9999.png', 'dry_run': True}})
            tool_val(wire.get(), code='IMAGE_LIMIT')
        finally:
            wire.close()
        # 6. Active worker BUSY, bad-domain frame IO, cancel & reuse
        hold = root / 'hold'; obs = root / 'obs'
        env = dict(os.environ, YAN_MCP_TEST_BLOCK_HOLD=str(hold), YAN_MCP_TEST_BLOCK_OBSERVER=str(obs))
        wire = Wire([str(fault), *base, '--allow-image', '--allow-write', '--image-import-dir', str(imp)], env)
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_block_list', 'arguments': {'name': 'blocks'}})
            deadline = time.monotonic() + 8
            while not obs.exists() or 'hold ' not in obs.read_text():
                if time.monotonic() >= deadline: raise RuntimeError('hold did not start')
                time.sleep(0.01)
            wire.send('tools/call', ident=2, params={'name': 'yanos_image_list', 'arguments': {}})
            tool_val(wire.get(), ident=2, code='BUSY')
            wire.send('tools/call', ident=3, params={'name': 'yanos_image_read', 'arguments': {'name': 'full.png'}})
            tool_val(wire.get(), ident=3, code='BUSY')
            wire.send('tools/call', ident=4, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'other.png', 'name': 'other.png', 'dry_run': True}})
            tool_val(wire.get(), ident=4, code='BUSY')
            wire.send('notifications/cancelled', ident=None, params={'requestId': 1})
            hold.write_text('go')
            children = Path('/proc', str(wire.p.pid), 'task', str(wire.p.pid), 'children')
            deadline = time.monotonic() + 8
            while children.read_text().strip():
                if time.monotonic() >= deadline: raise RuntimeError('worker not reaped')
                time.sleep(0.01)
            wire.send('tools/call', ident=5, params={'name': 'yanos_image_list', 'arguments': {}})
            assert tool_val(wire.get(), ident=5)['total'] == 1
        finally:
            if not hold.exists(): hold.write_text('go')
            wire.close()
        wire = Wire([str(fault), *base, '--allow-image'], dict(os.environ, YAN_MCP_TEST_WORKER_FRAME='bad-domain'))
        try:
            wire.send('tools/call', ident=1, params={'name': 'yanos_image_list', 'arguments': {}})
            tool_val(wire.get(), code='IO')
        finally:
            wire.close()
        # 7. yan_run --disk-image lock contention -> BUSY
        if args.guest:
            if not Path(args.guest).is_file():
                sys.exit(f'FAIL missing guest binary: {args.guest}')
            grun = subprocess.Popen([str(runner), '--image', args.guest, '--disk-image', str(disk),
                                     '--terminal', '--max-steps', '1000000000'],
                                    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            try:
                lock_path = os.path.realpath(disk) + '.lock'
                deadline = time.monotonic() + 10
                locked = False
                while time.monotonic() < deadline:
                    assert grun.poll() is None
                    if os.path.exists(lock_path):
                        with open(lock_path, 'a+') as lf:
                            try: fcntl.flock(lf.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
                            except BlockingIOError: locked = True; break
                            else: fcntl.flock(lf.fileno(), fcntl.LOCK_UN)
                    time.sleep(0.02)
                assert locked, 'yan_run did not hold side lock'
                wire = Wire([str(server), *base, '--allow-image', '--allow-write', '--image-import-dir', str(imp)])
                try:
                    wire.send('tools/call', ident=1, params={'name': 'yanos_image_import', 'arguments': {'source_name': 'other.png', 'name': 'other.png', 'dry_run': True}})
                    tool_val(wire.get(), code='BUSY')
                finally:
                    wire.close()
                grun.communicate(input='exit\n', timeout=30)
                assert grun.returncode == 0
            finally:
                if grun.poll() is None:
                    grun.kill(); grun.wait(timeout=10)
        print('PASS mcp_image stdio integration')
    return 0


if __name__ == '__main__':
    sys.exit(main())
