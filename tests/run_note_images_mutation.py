"""Actual 0037 R1/R2 defects: exact suite, Unity owner and assertion required."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from run_note_metadata_mutation import classify_suites
from run_yanfs_mutation import HarnessError, classify_run, parse_unity

FORMAT_SOURCES = ('note_images_format.c', 'note_blocks_format.c', 'note_metadata_format.c', 'search_text.c')
SERVICE_SOURCES = FORMAT_SOURCES + ('note_images.c', 'note_blocks.c', 'yanfs.c')
SHELL_SOURCES = SERVICE_SOURCES + ('shell.c', 'note_relations.c', 'note_metadata.c',
    'search.c', 'search_linear.c', 'search_terms.c', 'search_terms_linear.c',
    'search_terms_index.c', 'search_terms_core.c')
GROUPS = {
    'format': ('tests/test_note_images_format.c', FORMAT_SOURCES),
    'service': ('tests/test_note_images.c', SHELL_SOURCES),
}
UNITY_FILES = ('src/unity.c', 'src/unity.h', 'src/unity_internals.h')
STRICT_FLAGS = ('-std=c17', '-Wall', '-Wextra', '-Wpedantic', '-Werror')


def required_inputs(suites):
    inputs = ['tests/run_note_images_mutation.py',
              'tests/run_note_metadata_mutation.py', 'tests/run_yanfs_mutation.py',
              'tests/fs_test_support.h', 'os/memory.h',
              'os/note_metadata_format.h', 'os/note_metadata.h',
              'os/note_metadata_format_internal.h', 'os/note_relations.h',
              'os/note_blocks_format.h', 'os/note_blocks.h',
              'os/note_images_format.h', 'os/note_images.h',
              'os/search_terms.h', 'os/search_terms_core.h',
              'os/search_terms_linear.h', 'os/search_terms_index.h']
    for suite in suites:
        test, sources = GROUPS[suite]
        inputs.append(test)
        for source in sources:
            inputs.extend(('os/' + source, 'os/' + source.replace('.c', '.h')))
            if source in ('yanfs.c', 'note_blocks.c', 'note_metadata.c', 'note_relations.c'):
                inputs.append('os/sort.h')
    return tuple(dict.fromkeys(inputs))


REQUIRED = required_inputs(GROUPS)


def copy_inputs(repo, destination, required):
    for name in required:
        target = destination / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(repo / name, target)


MUTATIONS = (
    ('img-index-allowed', 'format', 'note_images_format.c',
     '!(n == 9u && memcmp(s, YAN_IMAGE_INDEX_NAME, 9u) == 0)', 'true',
     'format_refs_bang_rollback_and_block_coexistence', 'ref_img_index_reserved'),
    ('png-magic-skipped', 'format', 'note_images_format.c',
     'if (!yan_image_magic_valid(k, b, bl)) return YAN_IMAGE_INVALID_IMAGE;',
     'if (false && !yan_image_magic_valid(k, b, bl)) return YAN_IMAGE_INVALID_IMAGE;',
     'format_names_magic_and_sizes', 'magic_mismatch_rejected'),
    ('size-limit-off', 'format', 'note_images_format.c',
     'if (bl > YAN_IMAGE_MAX_BYTES) return YAN_IMAGE_TOO_LARGE;',
     'if (bl > YAN_IMAGE_MAX_BYTES + 1u) return YAN_IMAGE_TOO_LARGE;',
     'format_names_magic_and_sizes', 'blob_too_large_rejected'),
    ('index-dup-allowed', 'format', 'note_images_format.c',
     'if (cmp >= 0) return YAN_IMAGE_INDEX;', 'if (cmp > 0) return YAN_IMAGE_INDEX;',
     'format_index_rules_and_limits', 'index_duplicate_rejected'),
    ('index-order-ignored', 'format', 'note_images_format.c',
     'if (cmp >= 0) return YAN_IMAGE_INDEX;', 'if (cmp == 0) return YAN_IMAGE_INDEX;',
     'format_index_rules_and_limits', 'index_order_rejected'),
    ('index-limit-ignored', 'format', 'note_images_format.c',
     'if (p->count == YAN_IMAGE_INDEX_MAX) return YAN_IMAGE_LIMIT;',
     'if (p->count == YAN_IMAGE_INDEX_MAX + 1u) return YAN_IMAGE_LIMIT;',
     'format_index_rules_and_limits', 'index_1025_limit'),
    ('index-limit-hides-dup', 'format', 'note_images_format.c',
     'if (p->has_prev) {', 'if (p->has_prev && p->count < YAN_IMAGE_INDEX_MAX) {',
     'format_index_rules_and_limits', 'index_1025_dup_is_index'),
    ('ref-bang-rollback-dropped', 'format', 'note_images_format.c',
     "p->state = b == (uint8_t)'!' ? IMG_OPEN1 : IMG_SEEK;",
     "(void)b; p->state = IMG_SEEK;",
     'format_refs_bang_rollback_and_block_coexistence', 'ref_double_bang_count'),
    ('zero-refs-skips-bad-index', 'service', 'note_images.c',
     'if (sr == YAN_FS_OK) {',
     'if (c->total != 0u && sr == YAN_FS_OK) {',
     'service_corrupt_and_limit_index_even_when_zero_refs', 'zero_refs_bad_index'),
    ('shell-top20-total-truncated', 'service', 'shell.c',
     'shell_put_decimal64(shell, sum.total)', 'shell_put_decimal64(shell, sum.shown)',
     'shell_golden_links_invariance_and_top20', 'images_top20_total'),
    ('shell-output-stop-not-fatal', 'service', 'shell.c',
     'if (r == YAN_IMAGE_STOPPED) return YAN_SHELL_FATAL;',
     'if (r == YAN_IMAGE_STOPPED) return YAN_SHELL_OK;',
     'shell_error_priorities_and_output_fatal', 'images_output_fatal'),
    ('shell-line-alias-disabled', 'service', 'shell.c',
     'if (shell->images != NULL && ranges_overlap((uintptr_t)shell->images, sizeof *shell->images, begin, length)) return YAN_SHELL_INVALID;',
     'if (false && shell->images != NULL && ranges_overlap((uintptr_t)shell->images, sizeof *shell->images, begin, length)) return YAN_SHELL_INVALID;',
     'shell_unbound_binding_overlap_and_help', 'images_line_alias_rejected'),
)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--repo', type=Path, required=True)
    parser.add_argument('--unity', type=Path, required=True)
    parser.add_argument('--cc', default='cc')
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--suites', nargs='+', choices=tuple(GROUPS), default=tuple(GROUPS))
    args = parser.parse_args()
    suites = tuple(dict.fromkeys(args.suites))
    required = required_inputs(suites)
    missing = [name for name in required if not (args.repo / name).is_file()]
    if missing:
        print('harness: missing repository inputs:', missing)
        return 1
    if not shutil.which(args.cc) or any(not (args.unity / name).is_file() for name in UNITY_FILES):
        print('SKIP: compiler or Unity unavailable')
        return 77
    started = time.monotonic()
    selected = [entry for entry in MUTATIONS if entry[1] in suites]
    if any(not any(entry[1] == suite for entry in selected) for suite in suites):
        raise HarnessError('selected suite has no declared actual mutants')
    args.work.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix='images-', dir=args.work))
    fixture = root / 'fixture'
    copy_inputs(args.repo, fixture, required)
    unity = root / 'unity.o'
    built = subprocess.run([args.cc, '-std=c17', '-I', str(args.unity / 'src'),
        '-c', str(args.unity / 'src/unity.c'), '-o', str(unity)], capture_output=True, timeout=90)
    (root / 'unity-build.log').write_bytes(built.stdout + built.stderr)
    if built.returncode:
        raise HarnessError('Unity compilation failed')

    def variant(label, suite, changed=None, old=None, new=None):
        test, names = GROUPS[suite]
        sources = []
        if changed is not None and changed not in names:
            raise HarnessError('mutation source is absent from suite: ' + label)
        for name in names:
            source = fixture / 'os' / name
            if name == changed:
                text = source.read_text(encoding='utf-8')
                if text.count(old) != 1:
                    raise HarnessError('replacement is not unique: ' + label)
                source = root / (label + '-' + name)
                source.write_text(text.replace(old, new, 1), encoding='utf-8')
            sources.append(str(source))
        binary = root / label
        b = subprocess.run([args.cc, *STRICT_FLAGS, '-I', str(fixture / 'os'),
            '-I', str(args.unity / 'src'), *sources, str(fixture / test), str(unity),
            '-o', str(binary)], capture_output=True, timeout=90)
        (root / (label + '-build.log')).write_bytes(b.stdout + b.stderr)
        if b.returncode:
            raise HarnessError('compilation failed: ' + label)
        try:
            ran = subprocess.run([str(binary)], capture_output=True, timeout=30)
            result = ran.returncode, ran.stdout, ran.stderr
        except subprocess.TimeoutExpired as error:
            result = None, error.stdout or b'', error.stderr or b''
        (root / (label + '.log')).write_bytes(result[1] + result[2])
        return result

    for suite in suites:
        baseline = variant('baseline-' + suite, suite)
        parsed = parse_unity(baseline[1])
        if classify_run(*baseline, None) != 'pass' or parsed is None or parsed[2]:
            raise HarnessError('baseline must be complete, green, unignored: ' + suite)
        print('BASELINE', suite, 'PASS', flush=True)
    for suite in suites:
        no_effect = variant('no-effect-' + suite, suite, 'note_images_format.c',
            'bl > YAN_IMAGE_MAX_BYTES', '(bl) > YAN_IMAGE_MAX_BYTES')
        if classify_run(*no_effect, 'format_names_magic_and_sizes', 'blob_too_large_rejected') != 'pass':
            raise HarnessError('no-effect control credited: ' + suite)
    for label, suite, changed, old, new, owner, assertion in selected:
        result = variant(label, suite, changed, old, new)
        if classify_suites({suite: result}, owner, assertion, suite) != 'owner-fail':
            raise HarnessError('designated assertion did not detect: ' + label)
        if classify_run(*result, 'absent_owner', assertion) != 'wrong-owner':
            raise HarnessError('wrong-owner control credited: ' + label)
        if classify_run(*result, owner, 'absent_assertion') != 'wrong-assertion':
            raise HarnessError('wrong-assertion control credited: ' + label)
        print('DETECTED', label, suite, owner, assertion, flush=True)
    print('PASS:', len(selected), 'actual image mutations; suites', ','.join(suites),
          ';', round(time.monotonic() - started, 3), 'seconds; logs', root)
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (RuntimeError, subprocess.TimeoutExpired, OSError) as error:
        print('harness:', error)
        sys.exit(1)
