#!/usr/bin/env python3
"""0047 R1 & R2 end-to-end acceptance suite for the online terminal service."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

try:
    import fastapi  # noqa: F401
    from fastapi.testclient import TestClient
except ImportError:
    sys.exit(77)

REPO_ROOT = Path(__file__).resolve().parents[1]
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from web.server.app import create_app, main as app_main
from web.server.core import (
    BusyError,
    YanWebError,
    build_knowledge_overview,
    execute_terminal_command,
    read_note_detail,
    read_verified_image,
    read_yanfs,
    save_note_text,
)

PNG_1X1 = (
    b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR\x00\x00\x00\x01\x00\x00\x00\x01"
    b"\x08\x06\x00\x00\x00\x1f\x15\xc4\x89\x00\x00\x00\nIDATx\x9cc\x00\x01"
    b"\x00\x00\x05\x00\x01\r\n-\xb4\x00\x00\x00\x00IEND\xaeB`\x82"
)


def logical_hash_oracle(raw: bytes) -> str:
    ver = struct.unpack_from("<I", raw, 8)[0]
    ecap = struct.unpack_from("<I", raw, 20)[0]
    assert ver in (1, 2)
    items = []
    for slot in range(ecap):
        ent = raw[64 + slot * 64:128 + slot * 64]
        if ent[0] == 0:
            continue
        nm = ent[:32].split(b"\x00", 1)[0]
        sz, st, _ = struct.unpack_from("<III", ent, 32)
        items.append((nm, slot, sz, raw[st * 4096:st * 4096 + sz]))
    items.sort(key=lambda x: x[0])
    h = hashlib.sha256()
    for nm, slot, sz, data in items:
        h.update(struct.pack("<II", slot, len(nm)) + nm + struct.pack("<I", sz) + data)
    return h.hexdigest()


def run_yan_graph_sha(yan_graph: str, img_path: Path) -> str:
    proc = subprocess.run(
        [yan_graph, "--disk-image", str(img_path), "list"],
        capture_output=True,
        text=True,
        timeout=15,
    )
    assert proc.returncode == 0, proc.stderr
    return json.loads(proc.stdout)["source_sha256"]


def test_r1_core(mkfs: str, yan_run: str, guest_elf: str, yan_graph: str) -> None:
    # 1. Test both YanFS v1 (--files 63) and v2 (--files 255)
    with tempfile.TemporaryDirectory(prefix="yan-web-r1-") as tmp:
        root = Path(tmp)
        v1_img = root / "v1.img"
        subprocess.run([mkfs, "--image", str(v1_img), "--blocks", "32", "--files", "63"], check=True)
        save_note_text(str(v1_img), "hello", "@yan-note 1\ntitle: V1 Note\ntag: v1\n@end\nbody\n")
        s1 = read_yanfs(str(v1_img))
        assert s1["file_capacity"] == 63
        assert s1["source_sha256"] == logical_hash_oracle(v1_img.read_bytes())
        assert s1["source_sha256"] == run_yan_graph_sha(yan_graph, v1_img)

        # Corrupt CRC detection
        bad_img = root / "corrupt.img"
        bad_bytes = bytearray(v1_img.read_bytes())
        bad_bytes[70] ^= 0xFF
        bad_img.write_bytes(bad_bytes)
        try:
            read_yanfs(str(bad_img))
            raise AssertionError("expected CORRUPT on bad CRC")
        except YanWebError as e:
            assert e.code == "CORRUPT", e.code

        # YanFS v2 corpus with @yan-note, @block, [[NAME#ID]], ![[IMG]], @kg, orphan, binary & broken images
        img = root / "notes.img"
        subprocess.run([mkfs, "--image", str(img), "--blocks", "128", "--files", "255"], check=True)

        assets = Path(os.path.realpath(img) + ".assets") / "img"
        assets.mkdir(parents=True)
        (assets / "arch.png").write_bytes(PNG_1X1)
        (assets / "corrupt.png").write_bytes(PNG_1X1[:-4] + b"XXXX")
        (assets / "outside.png").write_bytes(PNG_1X1)
        os.symlink(assets / "outside.png", assets / "sym.png")

        sha_png = hashlib.sha256(PNG_1X1).hexdigest()
        idx_content = (
            f"arch.png {len(PNG_1X1)} {sha_png}\n"
            f"corrupt.png {len(PNG_1X1)} {sha_png}\n"
            f"missing.png {len(PNG_1X1)} {sha_png}\n"
            f"sym.png {len(PNG_1X1)} {sha_png}\n"
        ).encode("ascii")

        # Write img.index into image using _write via save or raw reseal
        raw = bytearray(img.read_bytes())
        d = struct.unpack_from("<I", raw, 24)[0]
        raw[64:64 + 9] = b"img.index"
        struct.pack_into("<III", raw, 96, len(idx_content), d, 1)
        raw[d * 4096:d * 4096 + len(idx_content)] = idx_content
        # Also add a binary file with invalid UTF-8 and NUL bytes to ensure skipped / non-eligible handling
        bdata = b"\xff\xfe\x00\x89binary_payload"
        raw[128:128 + 7] = b"bin.dat"
        struct.pack_into("<III", raw, 160, len(bdata), d + 1, 1)
        raw[(d + 1) * 4096:(d + 1) * 4096 + len(bdata)] = bdata
        crc = zlib.crc32(raw[:60] + b"\x00\x00\x00\x00" + raw[64:d * 4096]) & 0xFFFFFFFF
        struct.pack_into("<I", raw, 60, crc)
        img.write_bytes(raw)

        n_arch = (
            "@yan-note 1\n"
            "title: 系统架构\n"
            "created: 2026-12-26\n"
            "tag: os\n"
            "tag: riscv\n"
            "link: trap\n"
            "@end\n"
            "@block intro\n"
            "See [[trap#handler]] and [[trap]] and ![[trap#handler]] plus ![[arch.png]]\n"
            "Unicode\u2028sep stays on one line\n"
            "@kg concept c-rv32 RV32IM Core\n"
            "@kg alias c-rv32 YanCPU\n"
            "@block media\n"
            "Broken refs: ![[unreg.png]] ![[missing.png]] ![[corrupt.png]] ![[sym.png]]\n"
            "@kg concept c-plic PLIC Interrupt\n"
            "@kg relation routes_to c-plic c-rv32\n"
        )
        n_trap = (
            "@yan-note 1\n"
            "title: Trap Entry\n"
            "tag: riscv\n"
            "@end\n"
            "@block handler\n"
            "Trap saves context.\n"
        )
        n_orphan = (
            "@yan-note 1\n"
            "title: 孤立随笔\n"
            "tag: diary\n"
            "@end\n"
            "No links and no kg.\n"
        )
        save_note_text(str(img), "arch", n_arch)
        save_note_text(str(img), "trap", n_trap)
        # 16 KiB boundary note test (save & guest cat check)
        big_body = "孤立随笔 " + ("A" * 15000) + "\n"
        save_note_text(str(img), "orphan", "@yan-note 1\ntitle: 孤立随笔\ntag: diary\n@end\n" + big_body)

        snap = read_yanfs(str(img))
        assert snap["source_sha256"] == logical_hash_oracle(img.read_bytes())
        assert snap["source_sha256"] == run_yan_graph_sha(yan_graph, img)

        detail = read_note_detail(str(img), "arch")
        assert detail["eligible_text"] is True
        assert detail["meta"]["title"] == "系统架构"
        assert detail["meta"]["tags"] == ["os", "riscv"]
        assert detail["meta"]["links"] == ["trap"]
        assert [(b["id"], b["first_line"], b["last_line"]) for b in detail["blocks"]] == [
            ("intro", 9, 12),
            ("media", 14, 16),
        ], detail["blocks"]
        assert [(w["target"], w["block_id"], w["source_block"]) for w in detail["wikilinks"]] == [
            ("trap", "handler", "intro"),
            ("trap", None, "intro"),
            ("trap", "handler", "intro"),
        ], detail["wikilinks"]
        img_statuses = {im["name"]: im["status"] for im in detail["images"]}
        assert img_statuses == {
            "arch.png": "OK",
            "unreg.png": "UNREGISTERED",
            "missing.png": "ASSET_MISSING",
            "corrupt.png": "ASSET_CORRUPT",
            "sym.png": "ASSET_CORRUPT",
        }, img_statuses

        # Verified image byte read & negative security checks
        data, mime = read_verified_image(str(img), "arch.png")
        assert data == PNG_1X1 and mime == "image/png"
        for bad_name, exp_code in (
            ("../arch.png", "INVALID"),
            ("arch.txt", "INVALID"),
            ("unreg.png", "NOT_FOUND"),
            ("missing.png", "ASSET_MISSING"),
            ("corrupt.png", "ASSET_CORRUPT"),
            ("sym.png", "ASSET_CORRUPT"),
        ):
            try:
                read_verified_image(str(img), bad_name)
                raise AssertionError(f"expected {exp_code} for {bad_name}")
            except YanWebError as e:
                assert e.code == exp_code, (bad_name, e.code, exp_code)

        # Verify FastAPI /api/images/{name} endpoint directly for valid and invalid cases
        img_app = create_app(str(img), yan_run, guest_elf, "o-tok", "c-tok", yan_graph)
        img_client = TestClient(img_app)
        tok = img_client.post("/api/auth/login", json={"token": "c-tok"}).json()["session_token"]
        ih = {"Authorization": f"Bearer {tok}"}
        r_img_ok = img_client.get("/api/images/arch.png", headers=ih)
        assert r_img_ok.status_code == 200 and r_img_ok.content == PNG_1X1 and r_img_ok.headers["content-type"] == "image/png"
        assert img_client.get("/api/images/unreg.png", headers=ih).status_code == 404
        assert img_client.get("/api/images/missing.png", headers=ih).status_code == 404
        assert img_client.get("/api/images/corrupt.png", headers=ih).status_code == 409
        assert img_client.get("/api/images/arch.txt", headers=ih).status_code == 400
        assert img_client.get("/api/images/..%2Farch.png", headers=ih).status_code == 400

        # Knowledge overview & yan_graph parity
        ov = build_knowledge_overview(str(img), yan_graph)
        assert ov["source_sha256"] == snap["source_sha256"]
        assert [n["name"] for n in ov["notes"]] == ["arch", "orphan", "trap"]
        assert ov["orphans"] == ["orphan"], ov["orphans"]
        tag_dict = {t["tag"]: t["notes"] for t in ov["tags"]}
        assert tag_dict == {"diary": ["orphan"], "os": ["arch"], "riscv": ["arch", "trap"]}, tag_dict
        c_dict = {c["id"]: (c["name"], c["aliases"]) for c in ov["concepts"]}
        assert c_dict == {"c-plic": ("PLIC Interrupt", []), "c-rv32": ("RV32IM Core", ["YanCPU"])}, c_dict
        kg_edges = [e for e in ov["edges"] if e["kind"] == "kg_relation"]
        assert len(kg_edges) == 1 and kg_edges[0]["type"] == "routes_to"

        # 0037 img.index 1 MiB (1048576) & 1024 entry limit checks
        lim_img = root / "idx_lim.img"
        subprocess.run([mkfs, "--image", str(lim_img), "--blocks", "64", "--files", "63"], check=True)
        raw_lim = bytearray(lim_img.read_bytes())
        bad_sz_idx = f"a.png 1048577 {sha_png}\n".encode("ascii")
        raw_lim[64:64 + 9] = b"img.index"
        struct.pack_into("<III", raw_lim, 96, len(bad_sz_idx), 1, 1)
        raw_lim[4096:4096 + len(bad_sz_idx)] = bad_sz_idx
        struct.pack_into("<I", raw_lim, 60, zlib.crc32(raw_lim[:60] + b"\x00\x00\x00\x00" + raw_lim[64:4096]) & 0xFFFFFFFF)
        lim_img.write_bytes(raw_lim)
        try:
            read_verified_image(str(lim_img), "a.png")
            raise AssertionError("expected IMAGE_INDEX for >1 MiB entry")
        except YanWebError as e:
            assert e.code == "IMAGE_INDEX", e.code

        many_rows = "".join(f"i{i:04d}.png 10 {sha_png}\n" for i in range(1025)).encode("ascii")
        nb_need = (len(many_rows) + 4095) // 4096
        struct.pack_into("<III", raw_lim, 96, len(many_rows), 1, nb_need)
        raw_lim[4096:4096 + nb_need * 4096] = many_rows + b"\x00" * (nb_need * 4096 - len(many_rows))
        struct.pack_into("<I", raw_lim, 60, zlib.crc32(raw_lim[:60] + b"\x00\x00\x00\x00" + raw_lim[64:4096]) & 0xFFFFFFFF)
        lim_img.write_bytes(raw_lim)
        try:
            read_verified_image(str(lim_img), "i0000.png")
            raise AssertionError("expected IMAGE_LIMIT for >1024 entries")
        except YanWebError as e:
            assert e.code == "IMAGE_LIMIT", e.code

        # yan_graph error propagation & @kg CONFLICT / UNRESOLVED detection
        kg_img = root / "kg_err.img"
        subprocess.run([mkfs, "--image", str(kg_img), "--blocks", "32", "--files", "63"], check=True)
        save_note_text(str(kg_img), "n1", "@block b1\n@kg concept c1 First Label\n@kg concept c1 Second Label\n")
        for gbin in (yan_graph, None):
            try:
                build_knowledge_overview(str(kg_img), gbin)
                raise AssertionError("expected GRAPH_CONFLICT")
            except YanWebError as e:
                assert e.code == "GRAPH_CONFLICT", e.code
        save_note_text(str(kg_img), "n1", "@block b1\n@kg concept c1 First\n@kg relation rel c1 c_missing\n")
        for gbin in (yan_graph, None):
            try:
                build_knowledge_overview(str(kg_img), gbin)
                raise AssertionError("expected GRAPH_UNRESOLVED")
            except YanWebError as e:
                assert e.code == "GRAPH_UNRESOLVED", e.code

        # B3 strict C17 header, block & @kg rules
        b3_img = root / "b3_rules.img"
        subprocess.run([mkfs, "--image", str(b3_img), "--blocks", "32", "--files", "63"], check=True)
        for bad_txt, exp_code in (
            ("@yan-note 1\r\ntitle: crlf\r\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\ntitle: tab\there\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\ntitle: " + ("t" * 257) + "\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\ncreated: 2026-02-30\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\ncreated: 2026-2-3\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\ntag: has space\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\ntag: has\u3000ideographic\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\ntag: " + ("x" * 64) + "\n@end\nbody\n", "METADATA"),
            ("@yan-note 1\n" + "".join(f"tag: t{i}\n" for i in range(17)) + "@end\nbody\n", "METADATA"),
            ("@block dup\na\n@block dup\nb\n", "BLOCK_AMBIGUOUS"),
            ("".join(f"@block b{i}\nx\n" for i in range(65)), "BLOCK_LIMIT"),
            ("@block b1\n@kg concept c1 bad\tlabel\n", "GRAPH_FORMAT"),
            ("@block b1\n@kg concept c1 " + ("L" * 257) + "\n", "GRAPH_FORMAT"),
        ):
            save_note_text(str(b3_img), "probe", bad_txt)
            try:
                read_note_detail(str(b3_img), "probe")
                raise AssertionError(f"expected {exp_code} for {bad_txt[:32]!r}")
            except YanWebError as e:
                assert e.code == exp_code, (bad_txt[:32], e.code, exp_code)

        # AC1.2: Real yan_run execution + <realpath(image)>.lock BUSY protection
        save_note_text(str(img), "errline", "first line\nERROR USAGE sample text")
        for ok_cmd in ("cat errline", "grep ERROR"):
            res_err = execute_terminal_command(str(img), yan_run, guest_elf, ok_cmd, commit=False)
            assert res_err["ok"] is True and "ERROR USAGE sample text" in res_err["output"], res_err
        r_ls = execute_terminal_command(str(img), yan_run, guest_elf, "ls", commit=False)
        assert r_ls["ok"] is True and "OK ls" in r_ls["output"] and "arch" in r_ls["output"]
        assert r_ls["pulse_ms"] > 0

        r_wr = execute_terminal_command(str(img), yan_run, guest_elf, "create cmdnote from_guest", commit=True)
        assert r_wr["ok"] is True and r_wr["changed"] is True
        assert read_note_detail(str(img), "cmdnote")["raw_text"] == "from_guest"
        assert read_yanfs(str(img))["source_sha256"] == run_yan_graph_sha(yan_graph, img)

        # Command injection / control bytes / exit / single-line edit rejection
        for bad_cmd in ("", "   ", "exit", "edit arch", "rm\tarch", "ls\nrm arch", "ls\rrm arch", "a" * 1024):
            try:
                execute_terminal_command(str(img), yan_run, guest_elf, bad_cmd, commit=False)
                raise AssertionError(f"expected INVALID for {bad_cmd!r}")
            except YanWebError as e:
                assert e.code == "INVALID"

        # External flock holder triggers BUSY and leaves image 0-byte changed
        before_raw = img.read_bytes()
        lock_file = os.path.realpath(img) + ".lock"
        with open(lock_file, "a+b") as lf:
            fcntl.flock(lf.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            try:
                execute_terminal_command(str(img), yan_run, guest_elf, "ls", commit=False)
                raise AssertionError("expected BusyError on read-only command when external LOCK_EX is held")
            except BusyError as e:
                assert e.code == "BUSY"
            try:
                execute_terminal_command(str(img), yan_run, guest_elf, "rm cmdnote", commit=True)
                raise AssertionError("expected BusyError when external lock is held")
            except BusyError as e:
                assert e.code == "BUSY"
            try:
                save_note_text(str(img), "locked", "nope", commit=True)
                raise AssertionError("expected BusyError on save_note_text")
            except BusyError as e:
                assert e.code == "BUSY"
        assert os.path.exists(lock_file), ".lock file must never be unlinked"
        assert img.read_bytes() == before_raw


def test_r2_api_and_approvals(mkfs: str, yan_run: str, guest_elf: str, yan_graph: str) -> None:
    with tempfile.TemporaryDirectory(prefix="yan-web-r2-") as tmp:
        root = Path(tmp)
        img = root / "collab.img"
        subprocess.run([mkfs, "--image", str(img), "--blocks", "64", "--files", "63"], check=True)
        save_note_text(str(img), "seed", "@yan-note 1\ntitle: Seed\ntag: core\n@end\nline1\nline2\n")

        # AC2.1: Empty or identical owner/collaborator tokens must fail startup
        for ot, ct in (("", "collab"), ("owner", ""), ("same-secret", "same-secret")):
            try:
                create_app(str(img), yan_run, guest_elf, ot, ct, yan_graph)
                raise AssertionError("expected ValueError for bad token config")
            except ValueError:
                pass
        assert app_main(["--disk-image", str(img), "--yan-run", yan_run, "--guest-elf", guest_elf,
                         "--owner-token", "dup", "--collaborator-token", "dup"]) == 2

        # Create mock UI dist to verify single-port static hosting alongside /api/*
        ui_dist = root / "dist"
        (ui_dist / "assets").mkdir(parents=True)
        (ui_dist / "index.html").write_text("<!doctype html><title>YanOS Obsidian</title>", encoding="utf-8")
        (ui_dist / "assets" / "app.js").write_text("console.log('yanos');", encoding="utf-8")

        app = create_app(str(img), yan_run, guest_elf, "owner-secret-01", "collab-secret-02", yan_graph, str(ui_dist))
        client = TestClient(app)

        assert client.get("/api/health").json() == {"ok": True}
        assert client.get("/api/auth/config").status_code == 200
        assert client.get("/api/auth/Config").json()["image_import_enabled"] is False
        assert "YanOS Obsidian" in client.get("/").text
        assert client.get("/assets/app.js").status_code == 200

        # Unauthenticated requests rejected with 401
        for ep in ("/api/status", "/api/knowledge", "/api/notes/seed", "/api/policy", "/api/approvals"):
            assert client.get(ep).status_code == 401, ep
        assert client.post("/api/terminal/exec", json={"command": "ls"}).status_code == 401

        # Wrong token rejected with 401; control chars or >24 chars nickname rejected with 400
        assert client.post("/api/auth/login", json={"token": "wrong"}).status_code == 401
        for bad_nick in ("bad\nnick", "bad\x1bnick", "A" * 25):
            assert client.post("/api/auth/login", json={"token": "collab-secret-02", "nickname": bad_nick}).status_code == 400

        # Login Owner & Collaborator
        o_login = client.post("/api/auth/login", json={"token": "owner-secret-01", "nickname": "YanBo"}).json()
        c_login = client.post("/api/auth/login", json={"token": "collab-secret-02", "nickname": "Alice"}).json()
        assert o_login["role"] == "owner" and o_login["nickname"] == "YanBo"
        assert c_login["role"] == "collaborator" and c_login["nickname"] == "Alice"
        oh = {"Authorization": f"Bearer {o_login['session_token']}"}
        ch = {"Authorization": f"Bearer {c_login['session_token']}"}

        assert client.get("/api/auth/me", headers=oh).json()["role"] == "owner"
        assert client.get("/api/auth/me", headers=ch).json()["role"] == "collaborator"

        # Collaborator forbidden from owner-only endpoints (403)
        assert client.put("/api/policy", headers=ch, json={"create": True}).status_code == 403
        assert client.post("/api/approvals/P-0001/approve", headers=ch).status_code == 403
        assert client.post("/api/approvals/P-0001/reject", headers=ch).status_code == 403
        assert client.post("/api/terminal/exec", headers=ch, json={"command": "approve P-0001"}).status_code == 403

        # AC2.2: Default policy allows collaborator to create new notes directly
        r_create = client.post("/api/terminal/exec", headers=ch, json={"command": "create alice_note hello_alice"}).json()
        assert r_create["status"] == "OK", r_create
        assert client.get("/api/notes/alice_note", headers=ch).json()["raw_text"] == "hello_alice"

        r_new_edit = client.post("/api/notes/alice_doc", headers=ch, json={"text": "lineA\nlineB\n"}).json()
        assert r_new_edit["status"] == "OK" and r_new_edit["created"] is True

        # Failed privileged preflight (e.g. rm nonexistent, write nonexistent, mv to existing) returns error & NEVER enters queue
        sha_before_fail = read_yanfs(str(img))["source_sha256"]
        r_bad_rm = client.post("/api/terminal/exec", headers=ch, json={"command": "rm no_such_file"}).json()
        assert r_bad_rm["status"] == "ERROR" and "NOT_FOUND" in r_bad_rm["output"]
        r_bad_wr = client.post("/api/terminal/exec", headers=ch, json={"command": "write no_such_file hi"}).json()
        assert r_bad_wr["status"] == "ERROR" and "NOT_FOUND" in r_bad_wr["output"]
        r_bad_mv = client.post("/api/terminal/exec", headers=ch, json={"command": "mv seed alice_note"}).json()
        assert r_bad_mv["status"] == "ERROR" and "EXISTS" in r_bad_mv["output"]
        # Tab control byte & single-line `edit` rejected with 400 INVALID; NBSP (\u00a0) is NOT treated as separator
        assert client.post("/api/terminal/exec", headers=ch, json={"command": "rm\talice_note"}).status_code == 400
        assert client.post("/api/terminal/exec", headers=oh, json={"command": "edit seed"}).status_code == 400
        r_nbsp = client.post("/api/terminal/exec", headers=ch, json={"command": "rm\u00a0alice_note"}).json()
        assert r_nbsp["status"] == "ERROR" and client.get("/api/notes/alice_note", headers=ch).status_code == 200
        assert client.get("/api/approvals", headers=oh).json()["approvals"] == []
        assert read_yanfs(str(img))["source_sha256"] == sha_before_fail

        # Collaborator triggers privileged actions: edit_overwrite, meta set, rm, mv -> PENDING, 0-byte disk change
        disk_snapshot = img.read_bytes()
        sha_locked = read_yanfs(str(img))["source_sha256"]

        p1 = client.post("/api/notes/seed", headers=ch, json={"text": "@yan-note 1\ntitle: Seed v2\ntag: core\n@end\nline1\nline2_mod\n"}).json()
        assert p1["status"] == "PENDING_APPROVAL" and p1["approval"]["id"] == "P-0001"
        assert "-line2" in p1["approval"]["diff"] and "+line2_mod" in p1["approval"]["diff"]

        p2 = client.post("/api/terminal/exec", headers=ch, json={"command": "meta tag alice_doc add draft"}).json()
        assert p2["status"] == "PENDING_APPROVAL" and p2["approval"]["id"] == "P-0002"

        p3 = client.post("/api/terminal/exec", headers=ch, json={"command": "rm alice_note"}).json()
        assert p3["status"] == "PENDING_APPROVAL" and p3["approval"]["id"] == "P-0003"
        assert "-hello_alice" in p3["approval"]["diff"]

        p_wr = client.post("/api/terminal/exec", headers=ch, json={"command": "write alice_note hijacked"}).json()
        assert p_wr["status"] == "PENDING_APPROVAL" and p_wr["approval"]["action_type"] == "write_overwrite"

        # Verify 0-byte change on real disk image while 4 items are PENDING!
        assert img.read_bytes() == disk_snapshot
        assert read_yanfs(str(img))["source_sha256"] == sha_locked
        st_resp = client.get("/api/status", headers=oh).json()
        assert st_resp["pending_count"] == 4

        # Builtin `pending` command lists them
        pend_out = client.post("/api/terminal/exec", headers=oh, json={"command": "pending"}).json()["output"]
        assert "P-0001" in pend_out and "P-0002" in pend_out and "P-0003" in pend_out

        # AC2.3: Owner approves P-0001 via REST, rejects P-0003 via terminal `reject P-0003`
        ap1 = client.post("/api/approvals/P-0001/approve", headers=oh).json()["approval"]
        assert ap1["status"] == "APPROVED" and ap1["result_source_sha256"] != sha_locked
        assert "line2_mod" in client.get("/api/notes/seed", headers=oh).json()["raw_text"]

        rj3 = client.post("/api/terminal/exec", headers=oh, json={"command": "reject P-0003"}).json()
        assert rj3["status"] == "OK" and rj3["approval"]["status"] == "REJECTED"
        assert client.get("/api/notes/alice_note", headers=oh).status_code == 200

        # Concurrent modification conflict detection (`STALE_CONFLICT`):
        # P-0002 targets `alice_doc`. Owner modifies `alice_doc` directly before approving P-0002!
        o_direct = client.post("/api/notes/alice_doc", headers=oh, json={"text": "owner_override\n"}).json()
        assert o_direct["status"] == "OK"
        conflict_resp = client.post("/api/approvals/P-0002/approve", headers=oh)
        assert conflict_resp.status_code == 409
        assert conflict_resp.json()["detail"]["code"] == "STALE_CONFLICT"
        assert client.get("/api/notes/alice_doc", headers=oh).json()["raw_text"] == "owner_override\n"

        # Owner dynamically toggles `create` into privileged policy -> collaborator `create` now enters PENDING
        pol_upd = client.put("/api/policy", headers=oh, json={"create": True}).json()
        assert pol_upd["policy"]["create"] is True
        p4 = client.post("/api/terminal/exec", headers=ch, json={"command": "create gated_new hi"}).json()
        assert p4["status"] == "PENDING_APPROVAL" and p4["approval"]["action_type"] == "create"
        assert client.get("/api/notes/gated_new", headers=oh).status_code == 404
        # Owner approves P-0004 via terminal `approve P-0004`
        ap4 = client.post("/api/terminal/exec", headers=oh, json={"command": f"approve {p4['approval']['id']}"}).json()
        assert ap4["status"] == "OK" and client.get("/api/notes/gated_new", headers=oh).json()["raw_text"] == "hi"

        # External lock held -> REST API returns 409 BUSY (including approve, proving pre_files check & commit run under image_lock!)
        p5 = client.post("/api/notes/gated_new", headers=ch, json={"text": "hi_v2"}).json()
        assert p5["status"] == "PENDING_APPROVAL"
        lock_file = os.path.realpath(img) + ".lock"
        with open(lock_file, "a+b") as lf:
            fcntl.flock(lf.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            busy_ro = client.post("/api/terminal/exec", headers=ch, json={"command": "ls"})
            assert busy_ro.status_code == 409 and busy_ro.json()["detail"]["code"] == "BUSY"
            busy_res = client.post("/api/terminal/exec", headers=oh, json={"command": "create fail_busy 1"})
            assert busy_res.status_code == 409 and busy_res.json()["detail"]["code"] == "BUSY"
            busy_ap = client.post(f"/api/approvals/{p5['approval']['id']}/approve", headers=oh)
            assert busy_ap.status_code == 409 and busy_ap.json()["detail"]["code"] == "BUSY"
        # After lock release, P-0005 is still PENDING and can now be approved cleanly
        ap5 = client.post(f"/api/approvals/{p5['approval']['id']}/approve", headers=oh)
        assert ap5.status_code == 200 and client.get("/api/notes/gated_new", headers=oh).json()["raw_text"] == "hi_v2"
        # Verify .web-state.json permissions are strictly 0o600
        st_mode = os.stat(os.path.realpath(img) + ".web-state.json").st_mode & 0o777
        assert st_mode == 0o600, oct(st_mode)

        # B4: image_import policy closed-loop (default False -> direct collaborator import; True -> PENDING -> approve)
        imp_dir = root / "imports"
        imp_dir.mkdir()
        (imp_dir / "diagram.png").write_bytes(PNG_1X1)
        (imp_dir / "gated.png").write_bytes(PNG_1X1)
        (imp_dir / "bad.png").write_bytes(b"NOT_A_PNG")
        app2 = create_app(str(img), yan_run, guest_elf, "owner-secret-01", "collab-secret-02", yan_graph, str(ui_dist), str(imp_dir))
        c2 = TestClient(app2)
        assert c2.get("/api/auth/Config").json()["image_import_enabled"] is True
        oh2 = {"Authorization": f"Bearer {c2.post('/api/auth/login', json={'token': 'owner-secret-01'}).json()['session_token']}"}
        ch2 = {"Authorization": f"Bearer {c2.post('/api/auth/login', json={'token': 'collab-secret-02', 'nickname': 'Bob'}).json()['session_token']}"}
        # Revert policy image_import=False first, verify direct import & bad magic 400
        c2.put("/api/policy", headers=oh2, json={"image_import": False})
        assert c2.post("/api/images/import", headers=ch2, json={"name": "bad.png"}).status_code == 400
        r_imp1 = c2.post("/api/images/import", headers=ch2, json={"name": "diagram.png"})
        assert r_imp1.status_code == 200 and r_imp1.json()["status"] == "OK"
        assert c2.post("/api/images/import", headers=ch2, json={"name": "diagram.png"}).status_code == 409
        assert c2.get("/api/images/diagram.png", headers=ch2).content == PNG_1X1
        # Enable image_import=True -> collaborator import enters PENDING with 0 changes to disk & .assets/img/
        c2.put("/api/policy", headers=oh2, json={"image_import": True})
        assert c2.post("/api/images/import", headers=ch2, json={"name": "bad.png"}).status_code == 400
        snap_pre_imp = img.read_bytes()
        assets_gated = Path(os.path.realpath(img) + ".assets") / "img" / "gated.png"
        r_imp2 = c2.post("/api/images/import", headers=ch2, json={"name": "gated.png"}).json()
        assert r_imp2["status"] == "PENDING_APPROVAL" and "+gated.png " in r_imp2["approval"]["diff"]
        assert img.read_bytes() == snap_pre_imp and not assets_gated.exists()
        # Owner approves image import -> sidecar asset + img.index committed atomically
        ap_imp = c2.post(f"/api/approvals/{r_imp2['approval']['id']}/approve", headers=oh2)
        assert ap_imp.status_code == 200 and assets_gated.exists()
        assert c2.get("/api/images/gated.png", headers=ch2).content == PNG_1X1

        # Final image integrity verified by production yan_graph
        final_sha = read_yanfs(str(img))["source_sha256"]
        assert final_sha == run_yan_graph_sha(yan_graph, img)


def main() -> int:
    if len(sys.argv) != 5:
        print("usage: test_web_terminal_service.py YAN_MKFS YAN_RUN GUEST_ELF YAN_GRAPH", file=sys.stderr)
        return 2
    mkfs, yan_run, guest_elf, yan_graph = sys.argv[1:]
    test_r1_core(mkfs, yan_run, guest_elf, yan_graph)
    test_r2_api_and_approvals(mkfs, yan_run, guest_elf, yan_graph)
    print("PASS web_terminal_service (0047 R1 & R2)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
