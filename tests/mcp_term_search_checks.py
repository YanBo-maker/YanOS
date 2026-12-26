#!/usr/bin/env python3
"""0046 R1/R2 stdio integration suite for yanos_term_search."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
import unittest
import zlib
from mcp_fault_checks import Records, format_records, owner_assertion_failed
from mcp_graph_checks import Wire, tool_value, tools_member, listing, build_image, logical_hash

BASE16_SHA256 = (
    '3bbd05c5c7e5adfef17122dbf46a10b2704ee960c8cddf6a163a176c72bab4a2',
    '06064af069202df525140bcde8eeed540b20a70219fbac1cd17aadecef39e53e',
    'ba3ad734782509b9ab5a276f154e24e0d2172ae7365a59c14f19e074a58b2830',
    'cff29342bba39087a8cf875c6890866720e21e60ae640c6c4d1eba94899a90fa',
    '49bb0195dffcf0c0f885cbdd6e7c0286ad37f919506e35815ae0aa34c5f5ab5a',
    '301387e0d9a808d0495790507d58648f781168a80e4fb6705b7b404b5ea1dcfc',
    'ad0d42ac43a8cc7e757aada12d7deecd5b243f06b51c8984536b3685604296a7',
    '938879dd7820f38e6efab3bf3a2d2cbfa493b28abbb6c83e488dc016bcb3c92d',
    '36a00dd1fe8ba45fcd31b4a351f34f93250e00a81192024c8c24b5d866b14346',
    '39b1132a1e92fbcc47b3929d010722bc9f8d428c8d8ea8dfda6f9f98fcee998a',
    '78b0f9057672b78c61b9c3d1f7ce5ce8f16a5edfcbf8f33aa7b4c432ce293882',
    'b40731194db81ff6b830cc29025cb3d7dad890d07cf486d67eed828d0bc1d7a0',
    '6c229178887a9ab99629292dd63ecc138a19b4d4c79ac91deeefb8c60ea3d7c4',
    'ebeae638cb2814264586b07ab16ba079698efc0382b46af52c48af4bd3c8e98f',
    '0d074d88c1f46551bc08d1ec618f0c0e68a5de03811e1577f7355fe1fe5e804d',
    'f737a77fa60d0e6ad920a4df61c9d4f523bf734d35d540b1cc097c6ae2dda06b',
)
SERVER = FAULT = GUEST = RUN = None


class TermSearchChecks(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='yan-mcp-ts-')
        self.root = Path(self.tmp.name)
        self.disk = self.root / 'notes.img'
        self.bad = self.root / 'bad.img'
        self.v99 = self.root / 'v99.img'
        self.corrupt = self.root / 'corrupt.img'
        self.n1 = b'@yan-note 1\ntag: os\ntag: riscv\n@end\nirq timer irq\nother\n'
        self.n2 = b'@yan-note 1\ntag: os\n@end\nirq single\n'
        self.nbad = b'@yan-note 9\n@end\nirq broken\n'
        self.nbin = b'irq\x00bin'
        raw = build_image([('n1', self.n1), ('n2', self.n2), ('bin', self.nbin)])
        self.disk.write_bytes(raw)
        self.sha = logical_hash(raw)
        self.bad.write_bytes(build_image([('n1', self.n1), ('nbad', self.nbad), ('bin', self.nbin)]))
        v99 = bytearray(build_image([('n1', self.n1)]))
        struct.pack_into('<I', v99, 8, 99)
        struct.pack_into('<I', v99, 60, zlib.crc32(v99[:60] + b'\x00\x00\x00\x00' + v99[64:4096]) & 0xFFFFFFFF)
        self.v99.write_bytes(v99)
        self.corrupt.write_bytes(b'CORRUPT')

    def tearDown(self):
        self.tmp.cleanup()

    def args(self, disk=None, *extra):
        return [str(SERVER), '--disk-image', str(disk or self.disk),
                '--index', str(self.root / 'absent-idx'),
                '--model', str(self.root / 'absent-mod'),
                '--runner', str(self.root / 'absent-run'), *extra]

    def test_cli_usage_flags(self):
        for bad in (('--allow-term-search', '--allow-term-search'), ('--allow-term-search=1',), ('--allow-term-search', 'yes')):
            p = subprocess.run(self.args(self.disk, *bad), capture_output=True, text=True, timeout=15)
            self.assertEqual(2, p.returncode, bad)
            self.assertEqual('ERROR USAGE\n', p.stderr, bad)

    def test_32_flag_combinations_and_gating(self):
        off_bytes = {}
        flags = ('--allow-meta', '--allow-write', '--allow-graph', '--allow-image')
        for mask in range(16):
            extra = [f for bit, f in enumerate(flags) if mask & (1 << bit)]
            w = Wire(self.args(self.disk, *extra), dict(os.environ))
            try:
                raw, doc = listing(w)
                tbytes = tools_member(raw)
                self.assertEqual(BASE16_SHA256[mask], hashlib.sha256(tbytes).hexdigest(), mask)
                self.assertEqual('0035', doc['result']['_meta']['io.modelcontextprotocol/serverInfo']['version'])
                off_bytes[mask] = tbytes
                w.send('tools/call', ident=2, params={'name': 'yanos_term_search', 'arguments': {'query': 'irq'}})
                rep = w.get()
                self.assertEqual(-32602, rep['error']['code'], mask)
            finally:
                w.close()
        for mask in range(16):
            extra = [f for bit, f in enumerate(flags) if mask & (1 << bit)] + ['--allow-term-search']
            w = Wire(self.args(self.disk, *extra), dict(os.environ))
            try:
                raw, doc = listing(w)
                tbytes = tools_member(raw)
                self.assertEqual(off_bytes[mask][:-1] + b',', tbytes[:len(off_bytes[mask])], mask)
                self.assertEqual('yanos_term_search', doc['result']['tools'][-1]['name'], mask)
            finally:
                w.close()

    def test_search_and_error_tokens_without_model(self):
        w = Wire(self.args(self.disk, '--allow-term-search'), dict(os.environ))
        try:
            w.send('tools/call', ident=1, params={'name': 'yanos_term_search',
                   'arguments': {'query': 'tag:os irq', 'tags': ['riscv', 'os'], 'expected_source': self.sha}})
            v = tool_value(w.get(), 1)
            self.assertEqual(1, v['schema_version'])
            self.assertEqual('term_search', v['operation'])
            self.assertEqual(self.sha, v['source_sha256'])
            self.assertEqual(['riscv', 'os'], v['tags'])
            self.assertEqual((1, 1, 1), (v['total'], v['shown'], v['skipped']))
            self.assertEqual('n1', v['results'][0]['file'])
            self.assertEqual(5, v['results'][0]['line'])
            self.assertEqual(2, v['results'][0]['score'])
            self.assertEqual('irq timer irq', v['results'][0]['snippet'])
            w.send('tools/call', ident=2, params={'name': 'yanos_term_search', 'arguments': {'query': 'tag:os'}})
            tool_value(w.get(), 2, 'INVALID')
            w.send('tools/call', ident=3, params={'name': 'yanos_term_search',
                   'arguments': {'query': 'irq', 'expected_source': '0' * 64}})
            tool_value(w.get(), 3, 'STALE')
        finally:
            w.close()
        for idx, (path, query, expected) in enumerate((
                (self.bad, 'irq', None), (self.bad, 'tag:riscv irq', 'METADATA'),
                (self.root / 'missing.img', 'irq', 'NOT_FOUND'),
                (self.v99, 'irq', 'UNSUPPORTED'), (self.corrupt, 'irq', 'CORRUPT')), 10):
            w = Wire(self.args(path, '--allow-term-search'), dict(os.environ))
            try:
                w.send('tools/call', ident=idx, params={'name': 'yanos_term_search', 'arguments': {'query': query}})
                v = tool_value(w.get(), idx, expected)
                if expected is None:
                    self.assertEqual(2, v['total'])
                    self.assertEqual(1, v['skipped'])
            finally:
                w.close()

    def test_fault_probe_busy_and_cancel_reap(self):
        obs = self.root / 'obs'; hold = self.root / 'hold'
        env = dict(os.environ, YAN_MCP_TEST_BLOCK_OBSERVER=str(obs), YAN_MCP_TEST_TERM_HOLD=str(hold))
        args = [str(FAULT), '--disk-image', str(self.disk), '--index', str(self.root / 'i'),
                '--model', str(self.root / 'm'), '--runner', str(self.root / 'r'), '--allow-term-search']
        w = Wire(args, env)
        try:
            w.send('tools/call', ident=1, params={'name': 'yanos_term_search', 'arguments': {'query': 'irq'}})
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline and not (obs.exists() and 'term-hold ' in obs.read_text()):
                time.sleep(0.01)
            self.assertTrue(obs.exists() and 'term-hold ' in obs.read_text())
            w.send('tools/call', ident=2, params={'name': 'yanos_term_search', 'arguments': {'query': 'irq'}})
            tool_value(w.get(), 2, 'BUSY')
            w.send('notifications/cancelled', ident=None, params={'requestId': 1})
            w.send('tools/list', ident=3)
            self.assertEqual(3, w.get()['id'])
        finally:
            hold.write_text('go')
            w.close()
        self.assertNotIn('parent-open', obs.read_text())

    def test_guest_parity_if_configured(self):
        if GUEST is None:
            return
        w = Wire(self.args(self.disk, '--allow-term-search'), dict(os.environ))
        try:
            w.send('tools/call', ident=1, params={'name': 'yanos_term_search', 'arguments': {'query': 'tag:os tag:riscv irq'}})
            v = tool_value(w.get(), 1)
        finally:
            w.close()
        g = subprocess.run([str(RUN), '--image', str(GUEST), '--disk-image', str(self.disk),
                            '--terminal', '--max-steps', '1000000000'],
                           input='search tag:os tag:riscv irq\nexit\n',
                           capture_output=True, encoding='utf-8', timeout=60)
        self.assertEqual(0, g.returncode, g.stderr)
        r = v['results'][0]
        self.assertIn(f"{r['file']}:{r['line']}:{r['snippet']}", g.stdout)
        self.assertIn(f"OK search total={v['total']} shown={v['shown']} skipped={v['skipped']}", g.stdout)


def main():
    global SERVER, FAULT, GUEST, RUN
    p = argparse.ArgumentParser()
    p.add_argument('--server', type=Path, required=True)
    p.add_argument('--fault', type=Path, required=True)
    p.add_argument('--guest', type=Path)
    p.add_argument('--run', type=Path)
    args = p.parse_args()
    SERVER, FAULT = args.server.resolve(), args.fault.resolve()
    for path in (SERVER, FAULT):
        if not path.is_file():
            print('FAIL missing binary:', path); return 1
    if args.guest is not None or args.run is not None:
        if args.guest is None or args.run is None:
            print('FAIL --guest and --run must be supplied together'); return 1
        GUEST, RUN = args.guest.resolve(), args.run.resolve()
        for path in (GUEST, RUN):
            if not path.is_file():
                print('FAIL missing guest binary:', path); return 1
    res = Records()
    unittest.defaultTestLoader.loadTestsFromTestCase(TermSearchChecks).run(res)
    sys.stdout.write(format_records(res))
    return 1 if res.harness or not res.wasSuccessful() else 0


if __name__ == '__main__':
    raise SystemExit(main())
