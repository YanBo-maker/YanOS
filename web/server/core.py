from contextlib import contextmanager, nullcontext
import datetime, errno, fcntl, hashlib, json, os, re, shutil, struct, subprocess, tempfile, time, zlib
from pathlib import Path
MAGIC, BLOCK, INDEX_NAME = b"YANFS01\x00", 4096, "img.index"
NAME_RE, ID_RE = re.compile(r"^[A-Za-z0-9._-]{1,31}$"), re.compile(r"^[A-Za-z0-9_-]{1,31}$")
WIKI_RE = re.compile(r"(?<!!)\[\[([A-Za-z0-9._-]{1,31})(?:#([A-Za-z0-9_-]{1,31}))?\]\]|!\[\[([A-Za-z0-9._-]{1,31})#([A-Za-z0-9_-]{1,31})\]\]")
IMG_RE, MIMES = re.compile(r"!\[\[([A-Za-z0-9._-]{1,31})\]\]"), {".png": "image/png", ".jpg": "image/jpeg", ".jpeg": "image/jpeg", ".webp": "image/webp", ".gif": "image/gif"}
class YanWebError(Exception):
    def __init__(self, code: str, message: str = ""):
        super().__init__(message or code)
        self.code = code
class BusyError(YanWebError):
    def __init__(self, message: str = "BUSY"): super().__init__("BUSY", message)
def _fail(code: str, msg: str = ""): raise YanWebError(code, msg)
def _open_read(path: str, limit: int, dir_fd: int | None = None) -> tuple[os.stat_result, bytes]:
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=dir_fd)
    try: return os.fstat(fd), os.read(fd, limit)
    finally: os.close(fd)
def _atomic_write(target: str, data: bytes, mode: int | None = None):
    fd, tmp = tempfile.mkstemp(prefix=".yanweb_w_", dir=os.path.dirname(target))
    try:
        if mode is not None: os.fchmod(fd, mode)
        os.write(fd, data)
        os.fsync(fd)
    finally: os.close(fd)
    os.replace(tmp, target)
def valid_name(name: str) -> bool: return bool(NAME_RE.match(name)) and name not in (".", "..")
def image_mime(name: str) -> str | None: return MIMES.get(name[i:]) if valid_name(name) and name != INDEX_NAME and (i := name.rfind(".")) > 0 else None
def valid_text_bytes(raw: bytes) -> str | None:
    try: txt = None if (b"\r" in raw and b"\r" in raw.replace(b"\r\n", b"")) else raw.decode("utf-8")
    except UnicodeDecodeError: return None
    return None if txt is None or any((ord(c) < 0x20 and c not in "\t\r\n") or (0x7F <= ord(c) <= 0x9F) for c in txt) else txt
def _valid_date(v: str) -> bool:
    try: return len(v) == 10 and v.isascii() and bool(datetime.date.fromisoformat(v))
    except ValueError: return False
def _valid_magic(m: str, b: bytes) -> bool: return (m == "image/png" and b.startswith(b"\x89PNG\r\n\x1a\n")) or (m == "image/jpeg" and b.startswith(b"\xff\xd8\xff")) or (m == "image/webp" and len(b) >= 12 and b[:4] == b"RIFF" and b[8:12] == b"WEBP") or (m == "image/gif" and b[:6] in (b"GIF87a", b"GIF89a"))
@contextmanager
def image_lock(image_path: str, exclusive: bool = True):
    fd = os.open((real := os.path.realpath(image_path)) + ".lock", os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW | os.O_CLOEXEC, 0o644)
    try:
        fcntl.flock(fd, (fcntl.LOCK_EX if exclusive else fcntl.LOCK_SH) | fcntl.LOCK_NB)
        yield real
    except BlockingIOError as exc: raise BusyError() from exc
    finally: os.close(fd)
def read_yanfs(image_path: str) -> dict:
    raw = Path(real := os.path.realpath(image_path)).read_bytes()
    if len(raw) < BLOCK or len(raw) % BLOCK: _fail("CORRUPT")
    cap, (ver, bsz, hblk, ecap) = len(raw) // BLOCK, struct.unpack_from("<IIII", raw, 8)
    if raw[:8] != MAGIC or bsz != BLOCK or hblk != cap or ver not in (1, 2): _fail("UNSUPPORTED" if raw[:8] == MAGIC and ver not in (1, 2) else "CORRUPT")
    d = 1 if ver == 1 else struct.unpack_from("<I", raw, 24)[0]
    crc = zlib.crc32(raw[:60] + b"\x00\x00\x00\x00" + raw[64:d * BLOCK]) & 0xFFFFFFFF
    if (any(raw[24:60]) if ver == 1 else (not (1 <= d <= 64 and cap > d) or any(raw[28:60]))) or ecap != d * 64 - 1 or len(raw) < d * BLOCK or struct.unpack_from("<I", raw, 60)[0] != crc: _fail("CORRUPT")
    entries, extents, seen = [], [], set()
    for slot in range(ecap):
        if (ent := raw[64 + slot * 64:128 + slot * 64])[0] == 0 and not any(ent): continue
        nul, (sz, st, cnt) = ent.find(0, 0, 32), struct.unpack_from("<III", ent, 32)
        nm = ent[:nul].decode("ascii", errors="surrogateescape") if nul > 0 else ""
        if ent[0] == 0 or nul <= 0 or any(ent[nul:32]) or any(ent[44:64]) or not valid_name(nm) or nm in seen or cnt != ((sz + BLOCK - 1) // BLOCK if sz else 0) or (sz == 0 and st != 0) or (sz and (st < d or st + cnt > cap)): _fail("CORRUPT")
        seen.add(nm)
        if sz: extents.append((st, st + cnt))
        entries.append((nm, slot, sz, raw[st * BLOCK:st * BLOCK + sz] if sz else b""))
    extents.sort()
    if any(b[0] < a[1] for a, b in zip(extents, extents[1:])): _fail("CORRUPT")
    h = hashlib.sha256()
    for nm, slot, sz, data in sorted(entries): h.update(struct.pack("<II", slot, len(nb := nm.encode("ascii"))) + nb + struct.pack("<I", sz) + data)
    return {"real_path": real, "dir_blocks": d, "capacity_blocks": cap, "file_capacity": ecap, "files": {nm: data for nm, _, _, data in sorted(entries)}, "source_sha256": h.hexdigest()}
def _parse_img_index(files: dict) -> dict:
    if not (raw := files.get(INDEX_NAME)): return {}
    if (txt := valid_text_bytes(raw)) is None or "\r" in txt or not txt.endswith("\n") or len(rows := txt[:-1].split("\n")) > 1024: _fail("IMAGE_LIMIT" if (txt := valid_text_bytes(raw)) and "\r" not in txt and txt.endswith("\n") else "IMAGE_INDEX")
    out, prev = {}, ""
    for p in (line.split(" ") for line in rows):
        if len(p) != 3 or not image_mime(p[0]) or p[0] <= prev or not p[1].isdigit() or p[1].startswith("0") or not (1 <= int(p[1]) <= 1048576) or len(p[2]) != 64 or any(c not in "0123456789abcdef" for c in p[2]): _fail("IMAGE_INDEX")
        out[p[0]], prev = {"bytes": int(p[1]), "sha256": p[2]}, p[0]
    return out
def _check_sidecar(real_image: str, name: str, reg: dict | None) -> tuple[str, bytes | None]:
    if not reg: return "UNREGISTERED", None
    for p in (real_image + ".assets", os.path.join(real_image + ".assets", "img")):
        if not os.path.exists(p) or os.path.islink(p) or not os.path.isdir(p): return ("ASSET_MISSING" if not os.path.exists(p) else "ASSET_CORRUPT"), None
    try: st, data = _open_read(target := os.path.join(real_image + ".assets", "img", name), reg["bytes"] + 1)
    except OSError as exc: return ("ASSET_MISSING" if exc.errno == errno.ENOENT else ("ASSET_CORRUPT" if exc.errno == errno.ELOOP else "IO")), None
    return ("OK", data) if os.path.samestat(st, os.lstat(target)) and (st.st_mode & 0o170000) == 0o100000 and len(data) == reg["bytes"] and hashlib.sha256(data).hexdigest() == reg["sha256"] else ("ASSET_CORRUPT", None)
def read_verified_image(image_path: str, img_name: str) -> tuple[bytes, str]:
    if not (mime := image_mime(img_name)) or not (reg := _parse_img_index((snap := read_yanfs(image_path))["files"]).get(img_name)) or (res := _check_sidecar(snap["real_path"], img_name, reg))[0] != "OK" or res[1] is None:
        _fail("INVALID" if not image_mime(img_name) else ("NOT_FOUND" if not reg else res[0]))
    return res[1], mime
def _close_blk(b: dict | None, end_ln: int):
    if b: b["last_line"], b["first_line"] = (end_ln, b["first_line"]) if end_ln >= b["first_line"] else (0, 0)
def _parse_note(name: str, raw: bytes, real_image: str, idx_map: dict) -> dict:
    if (txt := valid_text_bytes(raw)) is None: return {"name": name, "eligible_text": False, "raw_text": None, "meta": None, "blocks": [], "wikilinks": [], "images": [], "kg": []}
    meta, body_off, body_line = {"has_header": False, "title": None, "created": None, "modified": None, "tags": [], "links": []}, 0, 1
    if raw.startswith(b"@yan-note"):
        pos, end_ok, body_line = (12, False, 2) if raw.startswith(b"@yan-note 1\n") else (4097, False, 1)
        while pos < min(len(raw), 4096) and (nl := raw.find(b"\n", pos, 4096)) >= 0:
            line, pos, body_line = raw[pos:nl].decode("utf-8"), nl + 1, body_line + 1
            if "\r" in line or "\ufeff" in line: _fail("METADATA")
            if line == "@end":
                end_ok, body_off, meta["has_header"] = True, pos, True
                break
            k, sep, v = line.partition(": ")
            if k == "title" and sep and meta["title"] is None and "\t" not in v and 1 <= len(v.encode("utf-8")) <= 256: meta["title"] = v
            elif k in ("created", "modified") and sep and meta[k] is None and _valid_date(v): meta[k] = v
            elif k == "tag" and sep and 1 <= len(v.encode("utf-8")) <= 63 and not any(c.isspace() for c in v) and len(meta["tags"]) < 16 and v not in meta["tags"]: meta["tags"].append(v)
            elif k == "link" and sep and valid_name(v) and len(meta["links"]) < 16 and v not in meta["links"]: meta["links"].append(v)
            else: _fail("METADATA")
        if not end_ok: _fail("METADATA")
    btxt = raw[body_off:].decode("utf-8")
    lines = [r.removesuffix("\r") for r in (btxt[:-1].split("\n") if btxt.endswith("\n") else (btxt.split("\n") if btxt else []))]
    blocks, wikilinks, images, kg, cur = [], [], [], [], None
    for i, ln in enumerate(lines):
        ln_no = body_line + i
        if ln.startswith("@block") and (len(ln) == 6 or ln[6] in " \t"):
            if not ID_RE.match(bid := (ln[7:] if ln.startswith("@block ") else "")) or any(b["id"] == bid for b in blocks) or len(blocks) >= 64:
                _fail("BLOCK_FORMAT" if not ID_RE.match(bid) else ("BLOCK_AMBIGUOUS" if any(b["id"] == bid for b in blocks) else "BLOCK_LIMIT"))
            _close_blk(cur, ln_no - 1)
            blocks.append(cur := {"id": bid, "marker_line": ln_no, "first_line": ln_no + 1, "last_line": 0})
            continue
        if ln.startswith("@kg") and (len(ln) == 3 or ln[3] in " \t"):
            if not cur or not ln.startswith("@kg "): _fail("GRAPH_FORMAT")
            kind, _, tail = ln[4:].partition(" ")
            cid, _, label = tail.partition(" ")
            if kind in ("concept", "alias") and ID_RE.match(cid) and label and label == label.strip(" \t") and "\t" not in label and 1 <= len(label.encode("utf-8")) <= 256: kg.append({"kind": kind, "id": cid, "label": label, "block_id": cur["id"], "line": ln_no})
            elif kind == "relation" and len(pts := tail.split(" ")) == 3 and all(ID_RE.match(x) for x in pts): kg.append({"kind": "relation", "type": pts[0], "subject": pts[1], "object": pts[2], "block_id": cur["id"], "line": ln_no})
            else: _fail("GRAPH_FORMAT")
        wikilinks.extend({"target": tgt, "block_id": m.group(2) or m.group(4), "line": ln_no, "source_block": cur["id"] if cur else None} for m in WIKI_RE.finditer(ln) if valid_name(tgt := (m.group(1) or m.group(3))))
        images.extend({"name": iname, "line": ln_no, "status": _check_sidecar(real_image, iname, idx_map.get(iname))[0], "mime_type": image_mime(iname), "bytes": idx_map[iname]["bytes"] if iname in idx_map else None} for m in IMG_RE.finditer(ln) if valid_name(iname := m.group(1)) and iname != INDEX_NAME)
    _close_blk(cur, body_line + len(lines) - 1)
    return {"name": name, "eligible_text": True, "raw_text": txt, "meta": meta, "blocks": blocks, "wikilinks": wikilinks, "images": images, "kg": kg}
def read_note_detail(image_path: str, name: str) -> dict:
    if not valid_name(name) or name not in (snap := read_yanfs(image_path))["files"]: _fail("INVALID" if not valid_name(name) else "NOT_FOUND")
    return {**_parse_note(name, snap["files"][name], snap["real_path"], _parse_img_index(snap["files"])), "source_sha256": snap["source_sha256"]}
def build_knowledge_overview(image_path: str, yan_graph_bin: str | None = None) -> dict:
    snap, notes, tag_map, edges, deg, concepts, aliases = read_yanfs(image_path), [], {}, [], {}, {}, {}
    idx_map = _parse_img_index(snap["files"])
    if yan_graph_bin:
        p = subprocess.run([yan_graph_bin, "--disk-image", snap["real_path"], "list"], capture_output=True, text=True, timeout=15)
        if p.returncode != 0 or json.loads(p.stdout).get("source_sha256") != snap["source_sha256"]: _fail(f"GRAPH_{(p.stderr.strip().split() or ['ERROR'])[-1]}" if p.returncode != 0 else "STALE", p.stderr.strip())
    for name, raw in snap["files"].items():
        if name == INDEX_NAME or not (n := _parse_note(name, raw, snap["real_path"], idx_map))["eligible_text"]: continue
        deg.setdefault(name, 0)
        notes.append({"name": name, "size": len(raw), "title": n["meta"]["title"], "tags": n["meta"]["tags"], "block_count": len(n["blocks"]), "image_count": len(n["images"])})
        for t in n["meta"]["tags"]: tag_map.setdefault(t, []).append(name)
        for w in ([{"kind": "meta_link", "target": d, "block_id": None, "line": 1} for d in n["meta"]["links"]] + [{"kind": "wikilink", **x} for x in n["wikilinks"]]):
            edges.append({"source": name, **w})
            deg[name], deg[w["target"]] = deg.get(name, 0) + 1, deg.get(w["target"], 0) + 1
        for k in n["kg"]:
            deg[name] = deg.get(name, 0) + 1
            if k["kind"] == "concept":
                if (c := concepts.setdefault(k["id"], {"id": k["id"], "name": k["label"], "aliases": [], "declarations": []}))["name"] != k["label"]: _fail("GRAPH_CONFLICT")
                c["declarations"].append({"file": name, "block_id": k["block_id"], "line": k["line"]})
            elif k["kind"] == "alias": aliases.setdefault(k["id"], []).append(k["label"])
            else: edges.append({"kind": "kg_relation", "type": k["type"], "source": k["subject"], "target": k["object"], "file": name, "block_id": k["block_id"], "line": k["line"]})
    if any(cid not in concepts for cid in aliases) or any(e["kind"] == "kg_relation" and (e["source"] not in concepts or e["target"] not in concepts) for e in edges): _fail("GRAPH_UNRESOLVED")
    for cid, al in aliases.items(): concepts[cid]["aliases"] = sorted(set(al))
    return {"source_sha256": snap["source_sha256"], "file_capacity": snap["file_capacity"], "notes": notes, "tags": [{"tag": t, "count": len(ns), "notes": sorted(ns)} for t, ns in sorted(tag_map.items())], "concepts": [concepts[k] for k in sorted(concepts)], "edges": edges, "orphans": sorted(n["name"] for n in notes if deg.get(n["name"], 0) == 0)}
@contextmanager
def _tx_image(image_path: str, commit: bool, expected_files: dict[str, str | None] | None = None):
    real = os.path.realpath(image_path)
    with (image_lock(real, True) if commit else nullcontext()):
        with (nullcontext() if commit else image_lock(real, False)):
            if expected_files and any((hashlib.sha256(b).hexdigest() if (b := read_yanfs(real)["files"].get(k)) is not None else None) != exp for k, exp in expected_files.items()): _fail("STALE_CONFLICT")
            fd, tmp = tempfile.mkstemp(prefix=".yanweb_tx_", suffix=".img", dir=os.path.dirname(real))
            os.close(fd)
            shutil.copyfile(real, tmp)
        os.chmod(tmp, os.stat(real).st_mode & 0o7777)
        try: yield real, tmp
        finally:
            for p in (tmp, tmp + ".lock"):
                if os.path.exists(p): os.unlink(p)
def _write_yanfs_raw(tmp: str, before: dict, name: str, raw_bytes: bytes) -> dict:
    raw, d, cap, ecap, tslot, fslot, used = bytearray(Path(tmp).read_bytes()), before["dir_blocks"], before["capacity_blocks"], before["file_capacity"], None, None, []
    for s in range(ecap):
        ent = raw[64 + s * 64:128 + s * 64]
        if ent[0] == 0: fslot = s if fslot is None else fslot
        elif ent[:ent.find(0, 0, 32)].decode("ascii") == name: tslot = s
        elif (sz_st := struct.unpack_from("<III", ent, 32))[0]: used.append((sz_st[1], sz_st[1] + sz_st[2]))
    if (slot := tslot if tslot is not None else fslot) is None: _fail("DIRECTORY_FULL")
    need, start, cand = ((len(raw_bytes) + BLOCK - 1) // BLOCK if raw_bytes else 0), 0, d
    if need:
        for st, end in sorted(used):
            if st - cand >= need: break
            cand = max(cand, end)
        if cand + need > cap: _fail("NOSPACE")
        start, raw[cand * BLOCK:(cand + need) * BLOCK] = cand, raw_bytes + b"\x00" * (need * BLOCK - len(raw_bytes))
    nb, at = name.encode("ascii"), 64 + slot * 64
    raw[at:at + 64] = nb + b"\x00" * (32 - len(nb)) + struct.pack("<III", len(raw_bytes), start, need) + b"\x00" * 20
    struct.pack_into("<I", raw, 60, zlib.crc32(raw[:60] + b"\x00\x00\x00\x00" + raw[64:d * BLOCK]) & 0xFFFFFFFF)
    _atomic_write(tmp, bytes(raw), os.stat(tmp).st_mode & 0o7777)
    if (after := read_yanfs(tmp))["files"][name] != raw_bytes: _fail("IO")
    return after
def execute_terminal_command(image_path: str, yan_run_bin: str, guest_elf: str, command: str, commit: bool = True, expected_files: dict[str, str | None] | None = None) -> dict:
    if not isinstance(command, str) or any(ord(c) < 0x20 or 0x7F <= ord(c) <= 0x9F for c in command) or not (pts := [p for p in command.split(" ") if p]) or len(command.encode("utf-8")) > 1023 or pts[0] in ("exit", "edit"): _fail("INVALID")
    with _tx_image(image_path, commit, expected_files) as (real, tmp):
        before_bytes, t0 = Path(tmp).read_bytes(), time.perf_counter()
        proc = subprocess.run([yan_run_bin, "--image", guest_elf, "--terminal", "--disk-image", tmp, "--max-steps", "1000000000"], input=f"{command}\nexit\n", capture_output=True, text=True, timeout=30)
        pulse_ms, lines = round((time.perf_counter() - t0) * 1000.0, 2), [ln.rstrip("\r") for ln in proc.stdout.split("\n")]
        lines = lines[(1 if lines[:1] == ["yanfs terminal"] else 0):]
        if lines and lines[0].startswith("yanfs> "): lines[0] = lines[0][7:]
        if lines[:1] == [command]: lines.pop(0)
        while lines and (not lines[-1] or lines[-1] in ("yanfs: exit", "yanfs> OK exit", "yanfs> exit", "OK exit")): lines.pop()
        changed = (ok := proc.returncode == 0 and bool(lines) and lines[-1].startswith("OK ")) and (Path(tmp).read_bytes() != before_bytes)
        if commit and changed:
            with open(tmp, "r+b") as f: os.fsync(f.fileno())
            os.replace(tmp, real)
        snap = read_yanfs(real if (commit and changed) else tmp)
        return {"ok": ok, "output": "\n".join(lines), "pulse_ms": pulse_ms, "changed": changed, "source_sha256": snap["source_sha256"], "files": snap["files"]}
def save_note_text(image_path: str, name: str, text: str, expected_source: str | None = None, commit: bool = True, expected_files: dict[str, str | None] | None = None) -> dict:
    if not valid_name(name) or name == INDEX_NAME or not isinstance(text, str) or len(raw_bytes := text.encode("utf-8")) > 16384 or valid_text_bytes(raw_bytes) is None: _fail("INVALID")
    with _tx_image(image_path, commit, expected_files) as (real, tmp):
        if (before := read_yanfs(tmp)) and expected_source and before["source_sha256"] != expected_source: _fail("STALE")
        after = _write_yanfs_raw(tmp, before, name, raw_bytes)
        if commit: os.replace(tmp, real)
        return {"created": name not in before["files"], "old_bytes": before["files"].get(name), "new_bytes": raw_bytes, "source_sha256": after["source_sha256"], "files": after["files"]}
def import_image_asset(image_path: str, import_dir: str | None, name: str, commit: bool = True, expected_files: dict[str, str | None] | None = None) -> dict:
    if not (mime := image_mime(name)) or not import_dir: _fail("INVALID" if not image_mime(name) else "DEPENDENCY")
    try:
        dfd = os.open(import_dir, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
        try: st, blob = _open_read(name, 1048577, dfd)
        finally: os.close(dfd)
    except OSError as exc: _fail("NOT_FOUND" if exc.errno == errno.ENOENT else "IO")
    if (st.st_mode & 0o170000) != 0o100000 or not (1 <= len(blob) <= 1048576) or not _valid_magic(mime, blob): _fail("IO" if (st.st_mode & 0o170000) != 0o100000 else ("TOO_LARGE" if len(blob) > 1048576 else "INVALID_IMAGE"))
    sha = hashlib.sha256(blob).hexdigest()
    with _tx_image(image_path, commit, expected_files) as (real, tmp):
        idx = _parse_img_index((before := read_yanfs(tmp))["files"])
        if name in idx and (idx[name]["bytes"] != len(blob) or idx[name]["sha256"] != sha or (sc := _check_sidecar(real, name, idx[name])[0]) != "ASSET_MISSING"): _fail("EXISTS" if idx[name]["bytes"] != len(blob) or idx[name]["sha256"] != sha or sc == "OK" else sc)
        if name not in idx and len(idx) >= 1024: _fail("IMAGE_LIMIT")
        idx[name] = {"bytes": len(blob), "sha256": sha}
        after = _write_yanfs_raw(tmp, before, INDEX_NAME, "".join(f"{k} {v['bytes']} {v['sha256']}\n" for k, v in sorted(idx.items())).encode("ascii"))
        if commit:
            os.makedirs(adir := os.path.join(real + ".assets", "img"), mode=0o700, exist_ok=True)
            if os.path.islink(real + ".assets") or os.path.islink(adir): _fail("IO")
            _atomic_write(os.path.join(adir, name), blob, 0o600)
            os.replace(tmp, real)
        return {"name": name, "bytes": len(blob), "sha256": sha, "mime_type": mime, "source_sha256": after["source_sha256"], "files": after["files"]}
