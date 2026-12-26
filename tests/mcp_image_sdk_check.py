#!/usr/bin/env python3
"""0037 R4 AC2 acceptance with official mcp==2.3.0 in both 2026-07-28 and 2025-11-25 modes."""
import asyncio
import base64
import hashlib
from importlib.metadata import version, PackageNotFoundError
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

PNG_MAGIC = b'\x89PNG\r\n\x1a\n'
JPEG_BYTES = b'\xff\xd8\xff\xe0' + b'yanos-jpeg-data'
WEBP_BYTES = b'RIFF\x14\x00\x00\x00WEBPVP8 ' + b'12345678'
GIF_BYTES = b'GIF89a' + b'yanos-gif-data'


def dump(res):
    return res.model_dump(by_alias=True, exclude_none=True)


def ok_json(res):
    d = dump(res)
    assert d['isError'] is False, d
    assert len(d['content']) == 1 and d['content'][0]['type'] == 'text', d
    val = json.loads(d['content'][0]['text'])
    assert val == d['structuredContent'], d
    return val


def ok_image(res):
    d = dump(res)
    assert d['isError'] is False, d
    assert len(d['content']) == 2 and d['content'][0]['type'] == 'image' and d['content'][1]['type'] == 'text', d
    val = json.loads(d['content'][1]['text'])
    assert val == d['structuredContent'] and 'data' not in val, d
    return d['content'][0], val


def err_code(res, expected):
    d = dump(res)
    assert d['isError'] is True and 'structuredContent' not in d, d
    assert len(d['content']) == 1 and d['content'][0]['type'] == 'text', d
    assert json.loads(d['content'][0]['text']) == {'code': expected}, (expected, d)


async def run_mode(mode, server, mkfs, yan_run, guest_elf):
    from mcp import Client
    from mcp.client.stdio import StdioServerParameters

    with tempfile.TemporaryDirectory(prefix=f'yan-img-sdk-{mode}-') as tmp:
        root = Path(tmp)
        disk = root / 'notes.img'
        imp = root / 'import'; imp.mkdir(mode=0o700)
        p = subprocess.run([str(mkfs), '--image', str(disk), '--blocks', '64', '--files', '63'],
                           capture_output=True, text=True, timeout=30)
        assert p.returncode == 0, p.stderr
        full_png = PNG_MAGIC + bytes(range(256)) * 4095 + bytes(range(248))
        assert len(full_png) == 1048576
        fixtures = [('full.png', full_png, 'image/png'), ('photo.jpg', JPEG_BYTES, 'image/jpeg'),
                    ('pic.webp', WEBP_BYTES, 'image/webp'), ('anim.gif', GIF_BYTES, 'image/gif')]
        for i in range(20):
            fixtures.append((f'p{i:02d}.png', PNG_MAGIC + f'img{i:02d}'.encode(), 'image/png'))
        for name, data, _ in fixtures:
            (imp / name).write_bytes(data)

        args = ['--disk-image', str(disk), '--index', str(root / 'idx'), '--model', str(root / 'mod'),
                '--runner', str(root / 'run'), '--allow-write', '--allow-image',
                '--image-import-dir', str(imp)]
        target = StdioServerParameters(command=str(server), args=args)
        async with Client(target, mode=mode, read_timeout_seconds=30) as client:
            listing = await client.list_tools()
            names = [t.name for t in listing.tools]
            assert names[-3:] == ['yanos_image_list', 'yanos_image_read', 'yanos_image_import'], names
            # 1. Preview & import full 1 MiB PNG, JPEG, WebP, GIF, and 20 extra PNGs (total=24)
            source = None
            for idx, (name, data, mime) in enumerate(fixtures):
                sha = hashlib.sha256(data).hexdigest()
                prev = ok_json(await client.call_tool('yanos_image_import',
                    {'source_name': name, 'name': name, 'dry_run': True}))
                assert prev['operation'] == 'image_import_preview' and prev['bytes'] == len(data)
                assert prev['sha256'] == sha and prev['mime_type'] == mime
                assert prev['diff']['added'] and f'{name} {len(data)} {sha}\n' in prev['text']
                source = prev['source_sha256']
                com = ok_json(await client.call_tool('yanos_image_import',
                    {'source_name': name, 'name': name, 'expected_source': source}))
                assert com['operation'] == 'image_import' and com['previous_source_sha256'] == source
                assert com['source_sha256'] != source
                source = com['source_sha256']
            # 2. Pagination: page 1 (20 entries), page 2 (4 entries)
            p1 = ok_json(await client.call_tool('yanos_image_list', {}))
            assert (p1['total'], p1['offset'], p1['shown'], p1['complete'], p1['next_offset']) == (24, 0, 20, False, 20)
            p2 = ok_json(await client.call_tool('yanos_image_list', {'offset': 20, 'expected_source': source}))
            assert (p2['total'], p2['offset'], p2['shown'], p2['complete'], p2['next_offset']) == (24, 20, 4, True, None)
            listed_names = [it['name'] for it in p1['images'] + p2['images']]
            assert listed_names == sorted(name for name, _, _ in fixtures)
            # 3. Read all 4 raster formats including full 1 MiB PNG
            for name, data, mime in fixtures[:4]:
                img_c, meta = ok_image(await client.call_tool('yanos_image_read', {'name': name, 'expected_source': source}))
                assert img_c['mimeType'] == mime and meta['mime_type'] == mime and meta['bytes'] == len(data)
                assert base64.b64decode(img_c['data'], validate=True) == data
                assert meta['sha256'] == hashlib.sha256(data).hexdigest()
            # 4. Tamper 1 byte -> ASSET_CORRUPT; delete -> ASSET_MISSING; repair -> repaired_asset: true
            img_dir = Path(os.path.realpath(disk) + '.assets') / 'img'
            (img_dir / 'photo.jpg').write_bytes(bytes([JPEG_BYTES[0] ^ 1]) + JPEG_BYTES[1:])
            err_code(await client.call_tool('yanos_image_read', {'name': 'photo.jpg'}), 'ASSET_CORRUPT')
            (img_dir / 'photo.jpg').write_bytes(JPEG_BYTES)
            (img_dir / 'full.png').unlink()
            err_code(await client.call_tool('yanos_image_read', {'name': 'full.png'}), 'ASSET_MISSING')
            rep_prev = ok_json(await client.call_tool('yanos_image_import',
                {'source_name': 'full.png', 'name': 'full.png', 'dry_run': True}))
            assert rep_prev.get('repaired_asset') is True and rep_prev['diff'] == {'start_line': 0, 'removed': [], 'added': []}
            rep_com = ok_json(await client.call_tool('yanos_image_import',
                {'source_name': 'full.png', 'name': 'full.png', 'expected_source': source}))
            assert rep_com.get('repaired_asset') is True and rep_com['source_sha256'] == rep_com['previous_source_sha256'] == source
            img_c, meta = ok_image(await client.call_tool('yanos_image_read', {'name': 'full.png'}))
            assert base64.b64decode(img_c['data'], validate=True) == full_png
            # 5. Write note referencing images, then verify via Guest yanfs_terminal.elf
            note_text = '![[full.png]]\n![[photo.jpg]]\n![[gone.png]]\n'
            nprev = ok_json(await client.call_tool('yanos_note_create',
                {'name': 'note.txt', 'text': note_text, 'dry_run': True}))
            ok_json(await client.call_tool('yanos_note_create',
                {'name': 'note.txt', 'text': note_text, 'expected_source': nprev['source_sha256']}))
        guest = subprocess.run([str(yan_run), '--image', str(guest_elf), '--disk-image', str(disk),
                                '--terminal', '--max-steps', '1000000000'],
                               input='images note.txt\nexit\n', capture_output=True, text=True, timeout=60)
        assert guest.returncode == 0, guest.stderr
        assert f"target=full.png state=OK size={len(full_png)} sha256={hashlib.sha256(full_png).hexdigest()}" in guest.stdout, guest.stdout
        assert f"target=photo.jpg state=OK size={len(JPEG_BYTES)} sha256={hashlib.sha256(JPEG_BYTES).hexdigest()}" in guest.stdout, guest.stdout
        assert 'target=gone.png state=DANGLING' in guest.stdout, guest.stdout
        assert 'OK images total=3 shown=3' in guest.stdout, guest.stdout
        print(f'PASS official mcp==2.3.0 image tools mode={mode}')


def main():
    if len(sys.argv) != 5:
        raise SystemExit('FAIL usage: mcp_image_sdk_check.py YAN_MCP YAN_MKFS YAN_RUN GUEST_ELF')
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
