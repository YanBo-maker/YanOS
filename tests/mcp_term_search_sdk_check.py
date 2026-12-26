#!/usr/bin/env python3
"""0046 R2 AC2 acceptance with official mcp==2.3.0 in 2026-07-28 and legacy modes."""
import asyncio
from importlib.metadata import version, PackageNotFoundError
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from mcp_graph_checks import build_image, logical_hash


def dump(res):
    return res.model_dump(by_alias=True, exclude_none=True)


def ok_json(res):
    d = dump(res)
    assert d['isError'] is False, d
    assert len(d['content']) == 1 and d['content'][0]['type'] == 'text', d
    val = json.loads(d['content'][0]['text'])
    assert val == d['structuredContent'], d
    return val


def err_code(res, expected):
    d = dump(res)
    assert d['isError'] is True and 'structuredContent' not in d, d
    assert len(d['content']) == 1 and d['content'][0]['type'] == 'text', d
    assert json.loads(d['content'][0]['text']) == {'code': expected}, (expected, d)


def parse_guest_search(stdout):
    lines = [ln.rstrip('\r') for ln in stdout.splitlines()]
    ok_idx = next(i for i, ln in enumerate(lines) if ln.startswith('OK search '))
    parts = dict(tok.split('=') for tok in lines[ok_idx].split()[2:])
    rows = []
    for ln in reversed(lines[:ok_idx]):
        if ':' not in ln or ln.startswith('yanfs>'):
            break
        parts2 = ln.split(':', 2)
        if len(parts2) != 3 or not parts2[1].isdigit():
            break
        rows.append((parts2[0], int(parts2[1]), parts2[2]))
    rows.reverse()
    return int(parts['total']), int(parts['shown']), int(parts['skipped']), rows


async def run_mode(mode, server, mkfs, yan_run, guest_elf):
    from mcp import Client
    from mcp.client.stdio import StdioServerParameters

    with tempfile.TemporaryDirectory(prefix=f'yan-ts-sdk-{mode}-') as tmp:
        root = Path(tmp)
        disk = root / 'notes.img'
        bad_disk = root / 'bad.img'
        long_mid = ('前' * 70) + ' 中断 处理 ' + ('后' * 150)
        n1 = ('@yan-note 1\ntitle: 中断笔记\ntag: os\ntag: riscv\n@end\n'
              '@block irq\n中断 timer 中断\n' + long_mid + '\n').encode('utf-8')
        many = '\n'.join(f'中断 line{i}' + (' 中断' if i % 5 == 0 else '') for i in range(25)) + '\n'
        n2 = ('@yan-note 1\ntag: os\n@end\n' + many).encode('utf-8')
        nbin = '中断\x00binary'.encode('utf-8')
        raw = build_image([('n1', n1), ('n2', n2), ('bin', nbin)])
        disk.write_bytes(raw)
        sha = logical_hash(raw)
        bad_disk.write_bytes(build_image([('n1', n1), ('nbad', '@yan-note 9\n@end\n中断\n'.encode('utf-8'))]))
        args = ['--disk-image', str(disk), '--index', str(root / 'no.index'),
                '--model', str(root / 'no.gguf'), '--runner', str(root / 'no-runner'),
                '--allow-meta', '--allow-term-search']
        target = StdioServerParameters(command=str(server), args=args)
        async with Client(target, mode=mode, read_timeout_seconds=30) as client:
            tools = await client.list_tools()
            assert tools.tools[-1].name == 'yanos_term_search', [t.name for t in tools.tools]
            # 1. Untagged top-20 ranking + truncation + skipped non-text file
            r_all = ok_json(await client.call_tool('yanos_term_search', {'query': '中断'}))
            assert r_all['source_sha256'] == sha and r_all['skipped'] == 1
            assert r_all['total'] == 28 and r_all['shown'] == 20 and len(r_all['results']) == 20, r_all
            # 2. Mixed tag: operator + tags array AND dedup + left/right UTF-8 truncation
            r_tag = ok_json(await client.call_tool('yanos_term_search',
                {'query': 'tag:os 中断', 'tags': ['riscv', 'os'], 'expected_source': sha}))
            assert r_tag['tags'] == ['riscv', 'os'] and r_tag['total'] == 3 and r_tag['shown'] == 3, r_tag
            trunc = next(it for it in r_tag['results'] if it['left_truncated'] and it['right_truncated'])
            assert '中断 处理' in trunc['snippet']
            # 3. Outer-quoted query does not parse tag: operator
            err_code(await client.call_tool('yanos_term_search', {'query': 'tag:os'}), 'INVALID')
            r_q = ok_json(await client.call_tool('yanos_term_search', {'query': '"tag:os 中断"', 'tags': ['os']}))
            assert r_q['tags'] == ['os'] and r_q['total'] == 0
            # 4. Chain source_sha256 + file into block_list / block_read / note_meta
            hit0 = r_tag['results'][0]
            bl = ok_json(await client.call_tool('yanos_block_list',
                {'name': hit0['file'], 'expected_source': r_tag['source_sha256']}))
            br = ok_json(await client.call_tool('yanos_block_read',
                {'name': hit0['file'], 'block_id': bl['blocks'][0]['id'], 'expected_source': r_tag['source_sha256']}))
            nm = ok_json(await client.call_tool('yanos_note_meta',
                {'name': hit0['file'], 'expected_source': r_tag['source_sha256']}))
            assert hit0['snippet'] in br['text'] and nm['tags'] == ['os', 'riscv']
        # 5. Guest parity for plain and tag: AND search
        for cmd, res in (('search 中断', r_all), ('search tag:os tag:riscv 中断', r_tag)):
            g = subprocess.run([str(yan_run), '--image', str(guest_elf), '--disk-image', str(disk),
                                '--terminal', '--max-steps', '1000000000'],
                               input=cmd + '\nexit\n', capture_output=True, encoding='utf-8', timeout=60)
            assert g.returncode == 0, g.stderr
            gt, gs, gsk, grows = parse_guest_search(g.stdout)
            assert (gt, gs, gsk) == (res['total'], res['shown'], res['skipped']), (cmd, gt, gs, gsk, res)
            expected_rows = [(it['file'], it['line'],
                              ('...' if it['left_truncated'] else '') + it['snippet'] +
                              ('...' if it['right_truncated'] else '')) for it in res['results']]
            assert grows == expected_rows, (cmd, grows, expected_rows)
        # 6. Bad header: untagged OK, tagged METADATA
        bad_args = ['--disk-image', str(bad_disk), '--index', str(root / 'no.index'),
                    '--model', str(root / 'no.gguf'), '--runner', str(root / 'no-runner'),
                    '--allow-term-search']
        async with Client(StdioServerParameters(command=str(server), args=bad_args),
                          mode=mode, read_timeout_seconds=30) as client:
            ok_bad = ok_json(await client.call_tool('yanos_term_search', {'query': '中断'}))
            assert ok_bad['total'] == 4, ok_bad
            err_code(await client.call_tool('yanos_term_search', {'query': 'tag:os 中断'}), 'METADATA')
        print(f'PASS official mcp==2.3.0 term search mode={mode}')


def main():
    if len(sys.argv) != 5:
        raise SystemExit('FAIL usage: mcp_term_search_sdk_check.py YAN_MCP YAN_MKFS YAN_RUN GUEST_ELF')
    server, mkfs, yan_run, guest_elf = [Path(x).resolve() for x in sys.argv[1:]]
    for path in (server, mkfs, yan_run, guest_elf):
        if not path.is_file():
            raise SystemExit('FAIL missing binary: ' + str(path))
    try:
        found = version('mcp')
    except PackageNotFoundError:
        raise SystemExit('FAIL pinned official mcp==2.3.0 SDK is required')
    if found != '2.3.0':
        raise SystemExit('FAIL expected pinned mcp==2.3.0, found ' + found)
    for mode in ('2026-07-28', 'legacy'):
        asyncio.run(run_mode(mode, server, mkfs, yan_run, guest_elf))
    return 0


if __name__ == '__main__':
    sys.exit(main())
