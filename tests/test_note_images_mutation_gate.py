"""Pure classifier/input controls for 0037 R1/R2 image mutation gate."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from run_note_images_mutation import REQUIRED, UNITY_FILES, copy_inputs
from run_note_metadata_mutation import classify_suites
from run_yanfs_mutation import unity_suite


class ImagesGate(unittest.TestCase):
    @staticmethod
    def run_case(records, rc=None, err=b''):
        failures = sum(row[1] == 'FAIL' for row in records)
        return failures if rc is None else rc, unity_suite(records), err

    def test_exact_suite_owner_assertion(self):
        run = self.run_case([('owner', 'FAIL', 'exact')])
        for suite in ('format', 'service'):
            with self.subTest(suite=suite):
                self.assertEqual('owner-fail', classify_suites({suite: run}, 'owner', 'exact', suite))

    def test_wrong_owner_and_wrong_assertion(self):
        other = self.run_case([('other', 'FAIL', 'exact')])
        wrong = self.run_case([('owner', 'FAIL', 'different')])
        self.assertEqual('wrong-owner', classify_suites({'format': other}, 'owner', 'exact'))
        self.assertEqual('wrong-assertion', classify_suites({'format': wrong}, 'owner', 'exact'))

    def test_harness_signal_and_pass_rejected(self):
        raw = unity_suite([('owner', 'FAIL', 'exact')])
        for run in ((None, b'', b''), (-11, raw, b''), (1, raw, b'AddressSanitizer:'), (0, raw, b'')):
            with self.subTest(run=run):
                self.assertEqual('harness', classify_suites({'format': run}, 'owner', 'exact'))
        self.assertEqual('pass', classify_suites({'format': self.run_case([('owner', 'PASS')])}, 'owner', 'exact'))

    def test_required_inputs_hard_fail_before_skip(self):
        script = Path(__file__).with_name('run_note_images_mutation.py')
        with tempfile.TemporaryDirectory() as raw:
            root = Path(raw)
            for name in REQUIRED:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('placeholder')

            def invoke():
                return subprocess.run([sys.executable, '-B', str(script),
                    '--repo', str(root), '--unity', str(root / 'absent-unity'),
                    '--cc', 'absent-compiler-yanos', '--work', str(root / 'work')],
                    capture_output=True, timeout=20)

            self.assertEqual(77, invoke().returncode)
            for name in ('os/note_images_format.c', 'os/note_images.c', 'os/shell.c', 'tests/test_note_images.c'):
                with self.subTest(missing=name):
                    path = root / name
                    saved = path.read_bytes()
                    path.unlink()
                    result = invoke()
                    path.write_bytes(saved)
                    self.assertEqual(1, result.returncode)
                    self.assertIn(b'missing repository inputs', result.stdout)

    def test_manifest_copy_without_directory_scan(self):
        with tempfile.TemporaryDirectory() as raw:
            root = Path(raw)
            repo = root / 'source'
            dst = root / 'copied'
            for name in REQUIRED:
                p = repo / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text('x')
            with (patch.object(Path, 'glob', side_effect=AssertionError('no glob')),
                  patch.object(Path, 'rglob', side_effect=AssertionError('no rglob')),
                  patch.object(Path, 'iterdir', side_effect=AssertionError('no iterdir')),
                  patch('shutil.copytree', side_effect=AssertionError('no copytree'))):
                copy_inputs(repo, dst, REQUIRED)
            actual = {str(p.relative_to(dst)).replace('\\', '/') for p in dst.rglob('*') if p.is_file()}
            self.assertEqual(set(REQUIRED), actual)

    def test_external_unity_absence_is_77(self):
        script = Path(__file__).with_name('run_note_images_mutation.py')
        with tempfile.TemporaryDirectory() as raw:
            root = Path(raw)
            for name in REQUIRED:
                p = root / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text('placeholder')
            unity = root / 'u'
            for name in UNITY_FILES:
                p = unity / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text('placeholder')
            (unity / 'src/unity.c').unlink()
            res = subprocess.run([sys.executable, '-B', str(script), '--repo', str(root),
                '--unity', str(unity), '--cc', sys.executable, '--work', str(root / 'work')],
                capture_output=True, timeout=20)
            self.assertEqual(77, res.returncode)
            self.assertIn(b'compiler or Unity unavailable', res.stdout)


if __name__ == '__main__':
    unittest.main()
