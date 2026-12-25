"""0037 R1/R2 real production Guest images command acceptance and zero-write check."""
import argparse
from pathlib import Path
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run_note_relations as relation

base = relation.base
HASH_A = '0123456789abcdef' * 4
HASH_B = 'fedcba9876543210' * 4
INPUTS = tuple(dict.fromkeys((*relation.INPUTS, 'tests/guest/run_note_images.py',
    'os/note_images.c', 'os/note_images.h', 'os/note_images_format.c', 'os/note_images_format.h')))


def basic_blocks_header_and_links_unchanged(args, work):
    note = (b'@yan-note 1\ntitle: ![[hdr.png]]\nlink: target\n@end\n'
            b'![[a.png]]\n@block b1\r\n![[miss.png]] ![[a.png]]\n@block b2\n'
            b'!![[c.png]]\n![![[d.png]]\n![[x.png![[e.png]]\n![[y.png]![[f.png]]\n')
    idx = ('a.png 123 %s\nc.png 456 %s\n' % (HASH_A, HASH_B)).encode('ascii')
    files = [('target', b'ok'), ('n', note), ('zero', b'no images'), ('img.index', idx)]
    expected_n = (
        ('IMAGE source=n block=NONE line=5 bytes=50:60 target=a.png state=OK size=123 sha256=%s\r\n'
         'IMAGE source=n block=#b1 line=7 bytes=72:85 target=miss.png state=DANGLING\r\n'
         'IMAGE source=n block=#b1 line=7 bytes=86:96 target=a.png state=OK size=123 sha256=%s\r\n'
         'IMAGE source=n block=#b2 line=9 bytes=108:118 target=c.png state=OK size=456 sha256=%s\r\n'
         'IMAGE source=n block=#b2 line=10 bytes=121:131 target=d.png state=DANGLING\r\n'
         'IMAGE source=n block=#b2 line=11 bytes=140:150 target=e.png state=DANGLING\r\n'
         'IMAGE source=n block=#b2 line=12 bytes=160:170 target=f.png state=DANGLING\r\n'
         'OK images total=7 shown=7\r\n') % (HASH_A, HASH_A, HASH_B)).encode('ascii')
    relation.run(args, work, 'basic', files, [
        (b'images n', expected_n),
        (b'images zero', b'OK images total=0 shown=0\r\n'),
        (b'links n', b'LINK target OK\r\nOK links shown=1\r\n'),
        (b'images', b'ERROR USAGE\r\n'),
        (b'images ..', b'ERROR USAGE\r\n')])


def absent_empty_corrupt_and_limit_index(args, work):
    relation.run(args, work, 'absent', [('n', b'![[a.png]]\n')], [
        (b'images n', b'IMAGE source=n block=NONE line=1 bytes=0:10 target=a.png state=DANGLING\r\nOK images total=1 shown=1\r\n')])
    relation.run(args, work, 'empty-index', [('n', b'![[a.png]]\n'), ('img.index', b'')], [
        (b'images n', b'IMAGE source=n block=NONE line=1 bytes=0:10 target=a.png state=DANGLING\r\nOK images total=1 shown=1\r\n')])
    relation.run(args, work, 'corrupt-index', [('zero', b'clean'), ('n', b'![[a.png]]\n'),
        ('badmeta', b'@yan-note 9\n@block\n'), ('badblk', b'@block ![[a.png]]\n'),
        ('bin', b'@yan-note 9\n' + b'x' * 5000 + b'\x00'), ('img.index', b'b.png 1 ' + HASH_A.encode() + b'\na.png 1 ' + HASH_A.encode() + b'\n')], [
        (b'images zero', b'ERROR IMAGE_INDEX\r\n'),
        (b'images n', b'ERROR IMAGE_INDEX\r\n'),
        (b'images bin', b'ERROR INVALID_TEXT\r\n'),
        (b'images badmeta', b'ERROR METADATA\r\n'),
        (b'images badblk', b'ERROR BLOCK_FORMAT\r\n')])
    big_idx = ''.join('i%04d.png %d %s\n' % (i, i + 1, HASH_A) for i in range(1025)).encode('ascii')
    relation.run(args, work, 'limit-index', [('zero', b'clean'), ('img.index', big_idx)], [
        (b'images zero', b'ERROR IMAGE_LIMIT\r\n')])


def top20_and_4096_boundary(args, work):
    cross = b'x' * 4092 + b'![[cross.png]]\n'
    many = b'![[a.png]]' * 25
    files = [('cross', cross), ('many', many)]
    expected_cross = (b'IMAGE source=cross block=NONE line=1 bytes=4092:4106 target=cross.png state=DANGLING\r\n'
                      b'OK images total=1 shown=1\r\n')
    expected_many = (b''.join(('IMAGE source=many block=NONE line=1 bytes=%d:%d target=a.png state=DANGLING\r\n' %
                               (i * 10, i * 10 + 10)).encode('ascii') for i in range(20)) +
                     b'OK images total=25 shown=20\r\n')
    relation.run(args, work, 'boundary', files, [
        (b'images cross', expected_cross),
        (b'images many', expected_many)])


def help_advertises_images(args, work):
    disk = work / 'help.img'
    relation.seed(disk, [])
    result = base.run_guest(args.run, args.guest, disk, b'help\nexit\n', work, 'help')
    relation.terms.literal.require_rc(result, 0, 'help')
    needle = b"block backlinks NAME#ID: find exact body references\r\nimages NAME: list a note's referenced images and registry state\r\n"
    if needle not in result.stdout:
        raise AssertionError('help missing images line after block help')


CASES = (basic_blocks_header_and_links_unchanged, absent_empty_corrupt_and_limit_index,
         top20_and_4096_boundary, help_advertises_images)


def main():
    parser = argparse.ArgumentParser()
    for name in ('source', 'work', 'run', 'mkfs', 'guest'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    missing = [args.source / name for name in INPUTS if not (args.source / name).is_file()]
    missing += [path for path in (args.run, args.mkfs, args.guest) if not path.is_file()]
    if missing:
        print(':FAIL: missing required input:', ', '.join(map(str, missing)))
        return 1
    started = time.monotonic()
    failed = harness = 0
    for case in CASES:
        work = args.work / case.__name__; work.mkdir(parents=True, exist_ok=True)
        try:
            case(args, work); print('PASS', case.__name__, flush=True)
        except AssertionError as error:
            failed += 1; print(':FAIL:', case.__name__, error, flush=True)
        except (base.HarnessError, OSError, subprocess.TimeoutExpired) as error:
            harness += 1; print(':HARNESS-ERROR:', case.__name__, error, flush=True)
    print('images Guest: %d passed, %d failed, %d harness errors; %.3fs' %
          (len(CASES) - failed - harness, failed, harness, time.monotonic() - started))
    return 2 if harness else 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
