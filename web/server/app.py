import argparse, base64, difflib, hashlib, hmac, json, os, secrets, sys, threading, time
from pathlib import Path
from fastapi import Depends, FastAPI, Header, HTTPException, Response
from fastapi.responses import FileResponse
from fastapi.staticfiles import StaticFiles
from .core import INDEX_NAME, YanWebError, _atomic_write, build_knowledge_overview, execute_terminal_command, import_image_asset, read_note_detail, read_verified_image, read_yanfs, save_note_text, valid_name
DEFAULT_POLICY = {"rm": True, "mv": True, "edit_overwrite": True, "write_overwrite": True, "meta_modify": True, "create": False, "cp": False, "image_import": False}
ERR_HTTP = {**{c: 400 for c in ("INVALID", "METADATA", "BLOCK_FORMAT", "BLOCK_AMBIGUOUS", "BLOCK_LIMIT", "GRAPH_FORMAT", "GRAPH_CONFLICT", "GRAPH_UNRESOLVED", "IMAGE_INDEX", "IMAGE_LIMIT", "INVALID_IMAGE", "DEPENDENCY")}, "TOO_LARGE": 413, "NOT_FOUND": 404, "ASSET_MISSING": 404, **{c: 409 for c in ("STALE", "STALE_CONFLICT", "ASSET_CORRUPT", "BUSY", "EXISTS", "DIRECTORY_FULL", "NOSPACE")}, "CORRUPT": 422, "UNSUPPORTED": 422}
def _toks(cmd: str) -> list[str]: return [p for p in cmd.split(" ") if p]
def _udiff(before: dict, after: dict, names: list[str]) -> str:
    lns = lambda d, k: d[k].decode("utf-8", errors="replace").split("\n") if k in d else []
    fmt = lambda d, k: [x + "\n" for x in lns(d, k)[:-1]] + ([lns(d, k)[-1]] if lns(d, k) and lns(d, k)[-1] else [])
    return "".join(s for nm in sorted(set(names)) for s in difflib.unified_diff(fmt(before, nm), fmt(after, nm), fromfile=f"a/{nm}" if nm in before else "/dev/null", tofile=f"b/{nm}" if nm in after else "/dev/null"))
def classify_command(command: str, existing: set[str] | None = None) -> tuple[str | None, list[str]]:
    if not (pts := _toks(command)): return None, []
    if (op := pts[0]) == "edit": raise YanWebError("INVALID", "use inline structured editor / POST /api/notes/{name}")
    if op in ("pending", "approve", "reject", "policy"): return f"builtin:{op}", pts[1:]
    if op in ("rm", "create", "mv", "cp"): return op, pts[1:(3 if op in ("mv", "cp") else 2)]
    if op == "write": return "write_overwrite", pts[1:2]
    return ("meta_modify", pts[2:3]) if op == "meta" and (len(pts) < 2 or pts[1] not in ("show", "list")) else (None, [])
class WebTerminalState:
    def __init__(self, disk_image: str, yan_run: str, guest_elf: str, owner_token: str, collaborator_token: str, yan_graph: str | None = None, image_import_dir: str | None = None):
        if not owner_token or not collaborator_token or hmac.compare_digest(owner_token, collaborator_token): raise ValueError("owner_token and collaborator_token must be non-empty and distinct")
        self.disk_image, self.real_image, self.yan_run, self.guest_elf, self.yan_graph, self.image_import_dir = disk_image, os.path.realpath(disk_image), yan_run, guest_elf, yan_graph, image_import_dir
        self.owner_token, self.collaborator_token, self.secret, self.state_file = owner_token, collaborator_token, secrets.token_bytes(32), os.path.realpath(disk_image) + ".web-state.json"
        self.mu, self.last_pulse_ms, self.policy, self.approvals, self.next_seq = threading.RLock(), 0.0, dict(DEFAULT_POLICY), [], 1
        if os.path.exists(self.state_file):
            data = json.loads(Path(self.state_file).read_text(encoding="utf-8"))
            self.policy, self.approvals, self.next_seq = {k: bool(data.get("policy", {}).get(k, v)) for k, v in DEFAULT_POLICY.items()}, list(data.get("approvals", [])), int(data.get("next_seq", 1))
    def _save(self): _atomic_write(self.state_file, json.dumps({"policy": self.policy, "approvals": self.approvals, "next_seq": self.next_seq}, ensure_ascii=False).encode("utf-8"), 0o600)
    def sign_session(self, role: str, nickname: str) -> str:
        body = base64.urlsafe_b64encode(json.dumps({"role": role, "nickname": nickname, "iat": int(time.time())}).encode()).decode()
        return f"{body}.{hmac.new(self.secret, body.encode(), hashlib.sha256).hexdigest()}"
    def verify_session(self, auth: str | None) -> dict:
        if not auth or not auth.startswith("Bearer ") or "." not in (tok := auth[7:].strip(" ")): raise HTTPException(status_code=401, detail="UNAUTHORIZED")
        body, sig = tok.rsplit(".", 1)
        if not hmac.compare_digest(sig, hmac.new(self.secret, body.encode(), hashlib.sha256).hexdigest()): raise HTTPException(status_code=401, detail="UNAUTHORIZED")
        return json.loads(base64.urlsafe_b64decode(body.encode()).decode())
    def is_gated(self, u: dict, act: str | None) -> bool:
        with self.mu: return bool(u["role"] == "collaborator" and act and self.policy.get(act, False))
    def enqueue(self, author: str, action: str, summary: str, base_sha: str, before: dict, after: dict, targets: list[str], payload: dict) -> dict:
        with self.mu:
            aid, self.next_seq = f"P-{self.next_seq:04d}", self.next_seq + 1
            changed = sorted({k for k in set(before) | set(after) if before.get(k) != after.get(k)} | {t for t in targets if valid_name(t)})
            pre = {k: (hashlib.sha256(b).hexdigest() if (b := before.get(k)) is not None else None) for k in changed}
            rec = {"id": aid, "status": "PENDING", "author": author, "created_at": int(time.time()), "action_type": action, "summary": summary, "base_source_sha256": base_sha, "pre_files": pre, "diff": _udiff(before, after, changed), "payload": payload, "result_source_sha256": None}
            self.approvals.append(rec)
            self._save()
            return rec
    def decide(self, aid: str, approve: bool) -> dict:
        with self.mu:
            if not (rec := next((a for a in self.approvals if a["id"] == aid), None)) or rec["status"] != "PENDING": raise YanWebError("NOT_FOUND" if not rec else "INVALID")
            if not approve:
                rec["status"] = "REJECTED"
                self._save()
                return rec
            try:
                pl = rec["payload"]
                if pl["kind"] == "command":
                    if not (res := execute_terminal_command(self.disk_image, self.yan_run, self.guest_elf, pl["command"], commit=True, expected_files=rec["pre_files"]))["ok"]: raise YanWebError("STALE_CONFLICT", res["output"])
                    self.last_pulse_ms, new_sha = res["pulse_ms"], res["source_sha256"]
                elif pl["kind"] == "image_import": new_sha = import_image_asset(self.disk_image, self.image_import_dir, pl["name"], commit=True, expected_files=rec["pre_files"])["source_sha256"]
                else: new_sha = save_note_text(self.disk_image, pl["name"], pl["text"], commit=True, expected_files=rec["pre_files"])["source_sha256"]
            except YanWebError as exc:
                if exc.code == "STALE_CONFLICT":
                    rec["status"] = "CONFLICT"
                    self._save()
                raise
            rec["status"], rec["result_source_sha256"] = "APPROVED", new_sha
            self._save()
            return rec
def create_app(disk_image: str, yan_run: str, guest_elf: str, owner_token: str, collaborator_token: str, yan_graph: str | None = None, ui_dist: str | None = None, image_import_dir: str | None = None) -> FastAPI:
    st, app = WebTerminalState(disk_image, yan_run, guest_elf, owner_token, collaborator_token, yan_graph, image_import_dir), FastAPI(title="YanOS Web Terminal")
    user = lambda authorization=Header(default=None): st.verify_session(authorization)
    def owner(u: dict = Depends(user)) -> dict:
        if u["role"] != "owner": raise HTTPException(status_code=403, detail="FORBIDDEN")
        return u
    def wrap(fn):
        try: return fn()
        except YanWebError as e: raise HTTPException(status_code=ERR_HTTP.get(e.code, 400 if e.code.startswith("GRAPH_") else 500), detail={"code": e.code, "message": str(e)}) from e
    def locked(fn):
        with st.mu: return fn()
    cfg_fn = lambda: {"title": "YanOS Web Terminal", "image_import_enabled": bool(st.image_import_dir)}
    for pth, fn in (("/api/health", lambda: {"ok": True}), ("/api/auth/config", cfg_fn), ("/api/auth/Config", cfg_fn)): app.add_api_route(pth, fn, methods=["GET"])
    for pth, fn in (("/api/auth/me", lambda u=Depends(user): u), ("/api/policy", lambda u=Depends(user): locked(lambda: {"policy": dict(st.policy)})), ("/api/approvals", lambda u=Depends(user): locked(lambda: {"approvals": list(st.approvals)})), ("/api/knowledge", lambda u=Depends(user): wrap(lambda: build_knowledge_overview(st.disk_image, st.yan_graph))), ("/api/notes/{name}", lambda name, u=Depends(user): wrap(lambda: read_note_detail(st.disk_image, name))), ("/api/images/{name:path}", lambda name, u=Depends(user): (lambda b, m: Response(content=b, media_type=m))(*wrap(lambda: read_verified_image(st.disk_image, name))))): app.add_api_route(pth, fn, methods=["GET"])
    for pth, ok_val in (("/api/approvals/{aid}/approve", True), ("/api/approvals/{aid}/reject", False)): app.add_api_route(pth, (lambda v: (lambda aid, u=Depends(owner): wrap(lambda: {"approval": st.decide(aid, v)})))(ok_val), methods=["POST"])
    @app.post("/api/auth/login")
    def login(body: dict):
        tok, raw_nick = str(body.get("token") or ""), body.get("nickname")
        if raw_nick is not None and (not isinstance(raw_nick, str) or any(ord(c) < 0x20 or 0x7F <= ord(c) <= 0x9F for c in raw_nick) or len(raw_nick.strip(" ")) > 24): raise HTTPException(status_code=400, detail="INVALID_NICKNAME")
        if not ((is_o := hmac.compare_digest(tok, st.owner_token)) or hmac.compare_digest(tok, st.collaborator_token)): raise HTTPException(status_code=401, detail="INVALID_TOKEN")
        role, nick = ("owner" if is_o else "collaborator"), ((raw_nick or "").strip(" ") or ("Owner" if is_o else "Collaborator"))
        return {"role": role, "nickname": nick, "session_token": st.sign_session(role, nick)}
    @app.put("/api/policy")
    def put_policy(body: dict, u: dict = Depends(owner)):
        with st.mu:
            for k, v in body.get("policy", body).items():
                if k not in DEFAULT_POLICY or not isinstance(v, bool): raise HTTPException(status_code=400, detail="INVALID_POLICY_KEY")
                st.policy[k] = v
            st._save()
            return {"policy": dict(st.policy)}
    @app.get("/api/status")
    def status(u: dict = Depends(user)):
        pol, pend, pulse = locked(lambda: (dict(st.policy), sum(1 for a in st.approvals if a["status"] == "PENDING"), st.last_pulse_ms))
        return wrap(lambda: (s := read_yanfs(st.disk_image), {"image_name": os.path.basename(st.real_image), "file_capacity": s["file_capacity"], "note_count": sum(1 for k in s["files"] if k != INDEX_NAME), "source_sha256": s["source_sha256"], "role": u["role"], "nickname": u["nickname"], "pending_count": pend, "last_pulse_ms": pulse, "policy": pol})[1])
    @app.post("/api/images/import")
    def post_image_import(body: dict, u: dict = Depends(user)):
        return wrap(lambda: (nm := str(body.get("name") or ""), before := read_yanfs(st.disk_image), gated := st.is_gated(u, "image_import"), res := import_image_asset(st.disk_image, st.image_import_dir, nm, commit=not gated), {"status": "PENDING_APPROVAL", "source_sha256": before["source_sha256"], "approval": st.enqueue(u["nickname"], "image_import", f"image_import {nm}", before["source_sha256"], before["files"], res["files"], [INDEX_NAME], {"kind": "image_import", "name": nm})} if gated else {"status": "OK", **{k: res[k] for k in ("name", "bytes", "sha256", "mime_type", "source_sha256")}})[-1])
    @app.post("/api/notes/{name}")
    def post_note(name: str, body: dict, u: dict = Depends(user)):
        return wrap(lambda: (before := read_yanfs(st.disk_image), act := ("edit_overwrite" if name in before["files"] else "create"), gated := st.is_gated(u, act), res := save_note_text(st.disk_image, name, txt := body.get("text"), expected_source=body.get("expected_source"), commit=not gated), {"status": "PENDING_APPROVAL", "source_sha256": before["source_sha256"], "approval": st.enqueue(u["nickname"], act, f"edit {name}", before["source_sha256"], before["files"], res["files"], [name], {"kind": "note", "name": name, "text": txt})} if gated else {"status": "OK", "created": res["created"], "source_sha256": res["source_sha256"], "note": read_note_detail(st.disk_image, name)})[-1])
    @app.post("/api/terminal/exec")
    def exec_cmd(body: dict, u: dict = Depends(user)):
        def _do():
            cmd, before = str(body.get("command") or ""), read_yanfs(st.disk_image)
            act, args = classify_command(cmd, set(before["files"]))
            if act and act.startswith("builtin:"):
                bop = act.split(":", 1)[1]
                pol_items, pend_rows = locked(lambda: (list(st.policy.items()), [f"{a['id']} [{a['author']}] {a['summary']}" for a in st.approvals if a["status"] == "PENDING"]))
                if bop == "policy": return {"status": "OK", "output": "\n".join(f"{k}={'privileged' if v else 'open'}" for k, v in pol_items), "pulse_ms": 0.0, "source_sha256": before["source_sha256"]}
                if bop == "pending": return {"status": "OK", "output": "\n".join(pend_rows) or "(no pending approvals)", "pulse_ms": 0.0, "source_sha256": before["source_sha256"]}
                if u["role"] != "owner" or len(args) != 1: raise (HTTPException(status_code=403, detail="FORBIDDEN") if u["role"] != "owner" else YanWebError("INVALID"))
                rec = st.decide(args[0], bop == "approve")
                return {"status": "OK", "output": f"OK {bop} {rec['id']} ({rec['status']})", "pulse_ms": st.last_pulse_ms, "source_sha256": read_yanfs(st.disk_image)["source_sha256"], "approval": rec}
            res = execute_terminal_command(st.disk_image, st.yan_run, st.guest_elf, cmd, commit=not (gated := st.is_gated(u, act)) and bool(act))
            st.last_pulse_ms, pts = res["pulse_ms"], _toks(cmd)
            if gated:
                return {"status": "ERROR", "output": res["output"], "pulse_ms": res["pulse_ms"], "source_sha256": before["source_sha256"]} if not res["ok"] else {"status": "PENDING_APPROVAL", "output": f"PENDING {(rec := st.enqueue(u['nickname'], act, cmd.strip(' '), before['source_sha256'], before['files'], res['files'], args, {'kind': 'command', 'command': cmd}))['id']}: awaiting owner approval", "pulse_ms": res["pulse_ms"], "source_sha256": before["source_sha256"], "approval": rec}
            note = read_note_detail(st.disk_image, pts[1]) if res["ok"] and len(pts) == 2 and pts[0] == "cat" and pts[1] != INDEX_NAME else None
            return {"status": "OK" if res["ok"] else "ERROR", "output": res["output"], "pulse_ms": res["pulse_ms"], "source_sha256": res["source_sha256"], "note": note}
        return wrap(_do)
    dist = Path(ui_dist) if ui_dist else Path(__file__).resolve().parents[1] / "ui" / "dist"
    if (dist / "index.html").is_file():
        if (dist / "assets").is_dir(): app.mount("/assets", StaticFiles(directory=str(dist / "assets")), name="assets")
        app.add_api_route("/", lambda: FileResponse(str(dist / "index.html")), methods=["GET"])
    return app
def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(prog="yanos-web")
    for flag, env, dflt in (("--disk-image", "YAN_WEB_DISK_IMAGE", None), ("--yan-run", "YAN_WEB_RUN", None), ("--guest-elf", "YAN_WEB_GUEST_ELF", None), ("--yan-graph", "YAN_WEB_GRAPH", None), ("--image-import-dir", "YAN_WEB_IMAGE_IMPORT_DIR", None), ("--owner-token", "YAN_WEB_OWNER_TOKEN", ""), ("--collaborator-token", "YAN_WEB_COLLAB_TOKEN", ""), ("--host", "YAN_WEB_HOST", "0.0.0.0"), ("--port", "YAN_WEB_PORT", "8047")):
        p.add_argument(flag, default=os.environ.get(env, dflt))
    if not ((args := p.parse_args(argv)).disk_image and args.yan_run and args.guest_elf): return 2
    try: app = create_app(args.disk_image, args.yan_run, args.guest_elf, args.owner_token, args.collaborator_token, args.yan_graph, image_import_dir=args.image_import_dir)
    except ValueError as exc:
        print(str(exc), file=sys.stderr)
        return 2
    import uvicorn
    uvicorn.run(app, host=args.host, port=int(args.port))
    return 0
if __name__ == "__main__": sys.exit(main())
