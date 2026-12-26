#!/usr/bin/env python3
"""0037-R3-AC3: yan_run lock exclusion and yan_migrate + Guest images checks."""

import fcntl
import hashlib
import os
import subprocess
import sys
import tempfile
import time


def require_file(path: str, label: str, skip_missing: bool = False) -> None:
    if not os.path.isfile(path):
        print(f"missing {label}: {path}", file=sys.stderr)
        sys.exit(77 if skip_missing else 1)


def run_ok(cmd: list[str]) -> str:
    proc = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
    if proc.returncode != 0:
        raise AssertionError(f"command failed ({proc.returncode}): {cmd}\nstdout={proc.stdout}\nstderr={proc.stderr}")
    return proc.stdout.strip()


def main() -> int:
    if len(sys.argv) != 6:
        print("usage: image_assets_integration_checks.py PROBE YAN_RUN YAN_MKFS YAN_MIGRATE GUEST_ELF", file=sys.stderr)
        return 2
    probe, yan_run, yan_mkfs, yan_migrate, guest_elf = sys.argv[1:]
    for p, label in ((probe, "probe"), (yan_run, "yan_run"), (yan_mkfs, "yan_mkfs"), (yan_migrate, "yan_migrate")):
        require_file(p, label, skip_missing=False)
    require_file(guest_elf, "guest_elf", skip_missing=True)

    png_bytes = b"\x89PNG\r\n\x1a\n" + b"yanos-diagram-payload"
    jpg_bytes = b"\xff\xd8\xff\xe0" + b"yanos-photo-payload"
    png_sha = hashlib.sha256(png_bytes).hexdigest()
    jpg_sha = hashlib.sha256(jpg_bytes).hexdigest()

    with tempfile.TemporaryDirectory(prefix="yan-img-int-") as tmp:
        image = os.path.join(tmp, "notes.img")
        migrated = os.path.join(tmp, "notes-v2.img")
        imp_dir = os.path.join(tmp, "import")
        os.mkdir(imp_dir, 0o700)
        with open(os.path.join(imp_dir, "d.png"), "wb") as f:
            f.write(png_bytes)
        with open(os.path.join(imp_dir, "p.jpg"), "wb") as f:
            f.write(jpg_bytes)

        run_ok([yan_mkfs, "--image", image, "--blocks", "32", "--files", "63"])
        digest0 = run_ok([probe, "digest", image])

        # 1. Busy lock exclusion while yan_run --disk-image holds the lock in Guest terminal.
        runner = subprocess.Popen(
            [yan_run, "--image", guest_elf, "--disk-image", image,
             "--terminal", "--max-steps", "1000000000"],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        try:
            lock_path = os.path.realpath(image) + ".lock"
            deadline = time.monotonic() + 10.0
            locked = False
            while time.monotonic() < deadline:
                assert runner.poll() is None, f"yan_run exited early rc={runner.returncode} stderr={runner.stderr.read() if runner.stderr else ''}"
                if os.path.exists(lock_path):
                    with open(lock_path, "a+", encoding="utf-8") as lf:
                        try:
                            fcntl.flock(lf.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
                        except BlockingIOError:
                            locked = True
                            break
                        else:
                            fcntl.flock(lf.fileno(), fcntl.LOCK_UN)
                time.sleep(0.02)
            assert locked, "yan_run never acquired the side lock"
            busy = subprocess.run(
                [probe, "import", image, imp_dir, "d.png", "diagram.png", digest0],
                capture_output=True, text=True, timeout=30,
            )
            assert busy.returncode != 0 and busy.stdout.strip() == "BUSY", (
                f"expected BUSY while yan_run holds lock, got rc={busy.returncode} stdout={busy.stdout!r} stderr={busy.stderr!r}"
            )
            assert runner.stdin is not None
            _, err = runner.communicate(input="exit\n", timeout=30)
            assert runner.returncode == 0, f"yan_run exited with {runner.returncode} stderr={err!r}"
        finally:
            if runner.poll() is None:
                runner.kill()
                runner.wait(timeout=10)

        # 2. Import both images, write note.txt, offline yan_migrate to v2, verify digest + read + Guest images.
        digest1 = run_ok([probe, "import", image, imp_dir, "d.png", "diagram.png", digest0])
        digest2 = run_ok([probe, "import", image, imp_dir, "p.jpg", "photo.jpg", digest1])
        run_ok([probe, "write-note", image, "note.txt", "![[diagram.png]]\n![[photo.jpg]]\n"])
        pre_mig_digest = run_ok([probe, "digest", image])
        assert pre_mig_digest != digest2

        run_ok([yan_migrate, "--from", image, "--to", migrated, "--files", "127", "--blocks", "64"])
        post_mig_digest = run_ok([probe, "digest", migrated])
        assert post_mig_digest == pre_mig_digest, f"digest drift: {pre_mig_digest} != {post_mig_digest}"

        for name, expected_bytes, expected_sha, expected_mime in (
            ("diagram.png", png_bytes, png_sha, "image/png"),
            ("photo.jpg", jpg_bytes, jpg_sha, "image/jpeg"),
        ):
            out_file = os.path.join(tmp, f"read-{name}")
            meta = run_ok([probe, "read", migrated, name, out_file])
            assert meta == f"{expected_mime} {len(expected_bytes)} {expected_sha}", f"unexpected meta: {meta!r}"
            with open(out_file, "rb") as f:
                assert f.read() == expected_bytes, f"bytes mismatch for {name}"

        guest = subprocess.run(
            [yan_run, "--image", guest_elf, "--disk-image", migrated,
             "--terminal", "--max-steps", "1000000000"],
            input="images note.txt\nexit\n", capture_output=True, text=True, timeout=60,
        )
        assert guest.returncode == 0, f"guest failed rc={guest.returncode} stderr={guest.stderr}"
        assert f"target=diagram.png state=OK size={len(png_bytes)} sha256={png_sha}" in guest.stdout, guest.stdout
        assert f"target=photo.jpg state=OK size={len(jpg_bytes)} sha256={jpg_sha}" in guest.stdout, guest.stdout
        assert "OK images total=2 shown=2" in guest.stdout, guest.stdout

    return 0


if __name__ == "__main__":
    sys.exit(main())
