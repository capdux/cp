#!/usr/bin/env python3
"""Permanent end-to-end regression suite for `cap deploy` (17 scenarios)."""
import http.server
import json
import os
import shutil
import socketserver
import subprocess
import sys
import threading
from pathlib import Path

RECORDED = []
RETRY_STATE = {"fail_once": False}


class MockCapduxHandler(http.server.BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def _read_body(self):
        length = int(self.headers.get("Content-Length", "0"))
        return self.rfile.read(length) if length > 0 else b""

    def _send_json(self, code, obj):
        raw = json.dumps(obj).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self):
        auth = self.headers.get("Authorization", "")
        RECORDED.append({"method": "GET", "path": self.path, "auth": auth})
        if self.path.endswith("/status"):
            self._send_json(200, {"ok": True, "state": "running", "beam_nodes": 2})
            return
        if self.path.endswith("/logs"):
            self._send_json(200, {"ok": True, "lines": ["[beam] app started on :8080"]})
            return
        if self.path.endswith("/deployments"):
            self._send_json(200, {"ok": True, "deployments": [{"version": "v2"}, {"version": "v1"}]})
            return
        if self.path == "/api/v1/auth/whoami":
            if auth == "Bearer bad_tok":
                self._send_json(401, {"ok": False, "error": "invalid token"})
                return
            self._send_json(200, {"ok": True, "user": "alice", "scopes": ["deploy:run", "deploy:prod"]})
            return
        self._send_json(404, {"ok": False, "error": f"Unknown GET {self.path}"})

    def do_POST(self):
        body = self._read_body()
        auth = self.headers.get("Authorization", "")
        target = self.headers.get("X-Cap-Target", "")
        app = self.headers.get("X-Cap-App", "")
        RECORDED.append({
            "method": "POST",
            "path": self.path,
            "auth": auth,
            "target": target,
            "app": app,
            "body_len": len(body),
            "body_prefix_hex": body[:4].hex(),
            "body_text": body.decode("utf-8", errors="replace") if len(body) < 4096 else "",
        })

        if self.path == "/api/v1/repos/ensure":
            self._send_json(201, {"ok": True, "created": True, "repo": "demo-app"})
            return

        if self.path == "/api/v1/deploy":
            if RETRY_STATE["fail_once"]:
                RETRY_STATE["fail_once"] = False
                self._send_json(503, {"ok": False, "error": "temporary overload"})
                return
            if auth == "Bearer bad_tok":
                self._send_json(401, {"ok": False, "error": "unauthorized"})
                return
            if target == "prod" and auth != "Bearer tok_prod_allowed":
                self._send_json(403, {
                    "ok": False,
                    "failed_gate": "auth_prod_permission",
                    "error": "AI token lacks deploy:prod",
                })
                return
            url = f"https://{app}.capdux.app" if target == "prod" else f"https://{app}.capdux.run"
            self._send_json(200, {
                "ok": True,
                "app": app,
                "target": target,
                "url": url,
                "deployment_id": "dep_001",
                "gates": [{"gate": i, "status": "pass"} for i in range(1, 10)],
            })
            return

        if self.path.endswith("/promote"):
            app_name = self.path.split("/")[4]
            self._send_json(200, {"ok": True, "app": app_name, "action": "promote", "url": f"https://{app_name}.capdux.app"})
            return

        if self.path.endswith("/rollback"):
            app_name = self.path.split("/")[4]
            req = json.loads(body.decode("utf-8")) if body else {}
            self._send_json(200, {
                "ok": True,
                "app": app_name,
                "action": "rollback",
                "target_version": req.get("version", "previous"),
            })
            return

        self._send_json(404, {"ok": False, "error": f"Unknown POST {self.path}"})


def run_cmd(cmd, cwd, env=None):
    merged_env = os.environ.copy()
    merged_env.pop("CAPDUX_TOKEN", None)
    merged_env.pop("CAPDUX_SERVER", None)
    if env:
        merged_env.update(env)
    return subprocess.run(cmd, cwd=cwd, env=merged_env, capture_output=True, text=True)


def main():
    base = Path("/data/dev/cp/temp/test_cap_deploy_suite")
    if base.exists():
        shutil.rmtree(base)
    base.mkdir(parents=True)

    httpd = socketserver.TCPServer(("127.0.0.1", 0), MockCapduxHandler)
    port = httpd.server_address[1]
    server_url = f"http://127.0.0.1:{port}"
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()

    try:
        # 1. --help
        r = run_cmd(["cap", "deploy", "--help"], cwd=base)
        assert r.returncode == 0
        assert "--status" in r.stdout and "--logs" in r.stdout and "--history" in r.stdout and "--no-check" in r.stdout
        print("[PASS]  1. cap deploy --help")

        bare = base / "remote.git"
        proj = base / "demo-app"
        proj.mkdir()
        run_cmd(["git", "init", "--bare", str(bare)], cwd=base)
        run_cmd(["git", "init"], cwd=proj)
        run_cmd(["git", "config", "user.email", "ci@capdux.test"], cwd=proj)
        run_cmd(["git", "config", "user.name", "Capdux CI"], cwd=proj)
        run_cmd(["git", "remote", "add", "origin", str(bare)], cwd=proj)

        (proj / "cap.json").write_text(json.dumps({"name": "demo-app", "version": "0.1.0"}) + "\n")
        (proj / "src").mkdir()
        (proj / "src" / "main.cp").write_text('import { print } from "cap:io";\npub fn main() {\n    print("hello capdux");\n}\n')
        (proj / ".gitignore").write_text(".cap/\nbin/\n")
        (proj / ".capignore").write_text("*.log\ndocs/\n")
        (proj / "debug.log").write_text("ignored log\n")
        (proj / "docs").mkdir()
        (proj / "docs" / "notes.md").write_text("ignored doc\n")
        (proj / ".env.local").write_text("CAPDUX_TOKEN=tok_from_env_local\n")
        # Force-stage .env.local to test git index leak guard!
        run_cmd(["git", "add", "-f", ".env.local"], cwd=proj)

        # 2 & 3 & 4. Dry run (-d -j): auto .gitignore, untracks .env.local from git index, respects .capignore, runs local cpc check
        r = run_cmd(["cap", "deploy", "-d", "-j"], cwd=proj)
        assert r.returncode == 0, f"-d -j failed: {r.stdout}\n{r.stderr}"
        data = json.loads(r.stdout)
        assert data["ok"] is True and data["gitignore_updated"] is True and data["env_untracked"] is True
        assert ".env.local" not in data["files"]
        assert "debug.log" not in data["files"] and "docs/notes.md" not in data["files"]
        assert "src/main.cp" in data["files"]
        assert (proj / data["archive_path"]).read_bytes()[:4] == b"\x28\xb5\x2f\xfd"
        print("[PASS]  2. cap deploy -d -j (auto .gitignore + zstd + .env.local excluded)")
        print("[PASS]  3. .capignore respected (*.log, docs/ excluded)")
        print("[PASS]  4. Already-tracked .env.local auto-untracked from git index")

        # 5. Pre-deploy local cpc check catches syntax error; --no-check bypasses
        (proj / "src" / "main.cp").write_text("pub fn main() { let x: i32 = ; }\n")
        r = run_cmd(["cap", "deploy", "-d", "-j"], cwd=proj)
        assert r.returncode != 0
        err = json.loads(r.stdout)
        assert err["ok"] is False and err["failed_gate"] == "local_cpc_check"
        r2 = run_cmd(["cap", "deploy", "-d", "-j", "--no-check"], cwd=proj)
        assert r2.returncode == 0
        (proj / "src" / "main.cp").write_text('import { print } from "cap:io";\npub fn main() {\n    print("hello capdux");\n}\n')
        print("[PASS]  5. Pre-deploy local cpc check gate (blocks bad CP, --no-check bypasses)")

        # 6. Dirty working tree blocked in default mode
        r = run_cmd(["cap", "deploy", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode != 0
        assert json.loads(r.stdout)["failed_gate"] == "git_clean"
        print("[PASS]  6. Dirty working tree blocked in default mode (failed_gate=git_clean)")

        # 7. -y auto commit + initial push -u origin + repos/ensure + deploy
        RECORDED.clear()
        r = run_cmd(["cap", "deploy", "-y", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode == 0, f"-y failed: {r.stdout}\n{r.stderr}"
        assert json.loads(r.stdout)["url"] == "https://demo-app.capdux.run"
        assert any(req["path"] == "/api/v1/repos/ensure" for req in RECORDED)
        assert any(req["path"] == "/api/v1/deploy" and req["body_prefix_hex"] == "28b52ffd" for req in RECORDED)
        print("[PASS]  7. cap deploy -y (auto git commit+push -u + repos/ensure + zstd upload)")

        # 8. Token priority (-t > .env.local > env) & -n custom-name
        RECORDED.clear()
        r = run_cmd(["cap", "deploy", "-s", server_url, "-t", "tok_cli", "-n", "custom-app", "-j"], cwd=proj, env={"CAPDUX_TOKEN": "tok_env"})
        assert r.returncode == 0
        dep = [req for req in RECORDED if req["path"] == "/api/v1/deploy"][0]
        assert dep["auth"] == "Bearer tok_cli" and dep["app"] == "custom-app"
        print("[PASS]  8. Token priority (-t > .env.local > env) & -n custom-app")

        # 9. Committed-but-unpushed auto-push
        (proj / "src" / "main.cp").write_text('import { print } from "cap:io";\npub fn main() {\n    print("v2");\n}\n')
        run_cmd(["git", "add", "src/main.cp"], cwd=proj)
        run_cmd(["git", "commit", "-m", "v2"], cwd=proj)
        r = run_cmd(["cap", "deploy", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode == 0
        assert "v2" in run_cmd(["git", "log", "--oneline", "-n", "1"], cwd=bare).stdout
        print("[PASS]  9. Committed-but-unpushed branch auto-pushed")

        # 10. Diverged/behind upstream blocked with failed_gate == "git_diverged"
        clone2 = base / "clone2"
        run_cmd(["git", "clone", str(bare), str(clone2)], cwd=base)
        run_cmd(["git", "config", "user.email", "other@capdux.test"], cwd=clone2)
        run_cmd(["git", "config", "user.name", "Other"], cwd=clone2)
        (clone2 / "README.md").write_text("remote commit\n")
        run_cmd(["git", "add", "README.md"], cwd=clone2)
        run_cmd(["git", "commit", "-m", "remote change"], cwd=clone2)
        run_cmd(["git", "push"], cwd=clone2)
        run_cmd(["git", "fetch"], cwd=proj)
        r = run_cmd(["cap", "deploy", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode != 0
        err = json.loads(r.stdout)
        assert err["failed_gate"] == "git_diverged", f"Expected git_diverged, got: {err}"
        run_cmd(["git", "pull", "--rebase"], cwd=proj)
        print("[PASS] 10. Behind/diverged branch intercepted (failed_gate=git_diverged)")

        # 11. -p blocked by HTTP 403
        r = run_cmd(["cap", "deploy", "-p", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode != 0 and json.loads(r.stdout)["failed_gate"] == "auth_prod_permission"
        print("[PASS] 11. cap deploy -p blocked by HTTP 403 for AI token")

        # 12. -p authorized token -> .app
        r = run_cmd(["cap", "deploy", "-p", "-t", "tok_prod_allowed", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode == 0 and json.loads(r.stdout)["url"] == "https://demo-app.capdux.app"
        print("[PASS] 12. cap deploy -p authorized -> https://demo-app.capdux.app")

        # 13. -a promote
        r = run_cmd(["cap", "deploy", "-a", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode == 0 and json.loads(r.stdout)["action"] == "promote"
        print("[PASS] 13. cap deploy -a promote .run -> .app")

        # 14. -b v2 targeted rollback
        r = run_cmd(["cap", "deploy", "-b", "v2", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode == 0 and json.loads(r.stdout)["target_version"] == "v2"
        print("[PASS] 14. cap deploy -b v2 targeted rollback")

        # 15. --status, --logs, --history
        assert json.loads(run_cmd(["cap", "deploy", "--status", "-s", server_url, "-j"], cwd=proj).stdout)["state"] == "running"
        assert "app started" in json.loads(run_cmd(["cap", "deploy", "--logs", "-s", server_url, "-j"], cwd=proj).stdout)["lines"][0]
        assert len(json.loads(run_cmd(["cap", "deploy", "--history", "-s", server_url, "-j"], cwd=proj).stdout)["deployments"]) == 2
        print("[PASS] 15. cap deploy --status / --logs / --history")

        # 16. Transient HTTP 503 auto-retry
        RETRY_STATE["fail_once"] = True
        r = run_cmd(["cap", "deploy", "-s", server_url, "-j"], cwd=proj)
        assert r.returncode == 0 and json.loads(r.stdout)["ok"] is True
        print("[PASS] 16. Transient HTTP 503 auto-retry succeeded")

        # 17. Hardened redline secret scan (AWS AKIA key)
        (proj / "src" / "aws_leak.cp").write_text('const k = "AKIAIOSFODNN7EXAMPLE";\n')
        r = run_cmd(["cap", "deploy", "-d", "-j", "--no-check"], cwd=proj)
        assert r.returncode != 0 and json.loads(r.stdout)["failed_gate"] == "secret_redline"
        print("[PASS] 17. Hardened redline secret scan caught AWS AKIA key")

        # 18. cap login --local (verifies online, writes .env.local, protects .gitignore)
        auth_proj = base / "auth-proj"
        auth_proj.mkdir()
        fake_home = base / "fake_home"
        fake_home.mkdir()
        r = run_cmd(["cap", "login", "--local", "-t", "tok_local_9999", "-s", server_url, "-j"], cwd=auth_proj, env={"HOME": str(fake_home)})
        assert r.returncode == 0, f"login --local failed: {r.stdout}\n{r.stderr}"
        ldata = json.loads(r.stdout)
        assert ldata["ok"] is True and ldata["scope"] == "local" and ldata["verified"] is True
        assert "CAPDUX_TOKEN=tok_local_9999" in (auth_proj / ".env.local").read_text()
        assert ".env.local" in (auth_proj / ".gitignore").read_text()
        print("[PASS] 18. cap login --local (verified + .env.local + .gitignore)")

        # 19. cap login (global ~/.cap/cloud.json with 0600 perms) + rejects invalid token (401)
        r_bad = run_cmd(["cap", "login", "-t", "bad_tok", "-s", server_url, "-j"], cwd=auth_proj, env={"HOME": str(fake_home)})
        assert r_bad.returncode != 0 and json.loads(r_bad.stdout)["failed_gate"] == "auth_invalid_token"
        r_glob = run_cmd(["cap", "login", "-t", "tok_global_8888", "-s", server_url, "-j"], cwd=auth_proj, env={"HOME": str(fake_home)})
        assert r_glob.returncode == 0, f"login global failed: {r_glob.stdout}\n{r_glob.stderr}"
        cloud_file = fake_home / ".cap" / "cloud.json"
        assert cloud_file.exists() and (cloud_file.stat().st_mode & 0o777) == 0o600
        print("[PASS] 19. cap login global (~/.cap/cloud.json mode 0600) + 401 reject")

        # 20. cap whoami (online + offline)
        r_who = run_cmd(["cap", "whoami", "-s", server_url, "-j"], cwd=auth_proj, env={"HOME": str(fake_home)})
        assert r_who.returncode == 0 and json.loads(r_who.stdout)["user"] == "alice"
        r_off = run_cmd(["cap", "whoami", "--offline", "-j"], cwd=auth_proj, env={"HOME": str(fake_home)})
        assert r_off.returncode == 0 and json.loads(r_off.stdout)["token_source"] == ".env.local"
        print("[PASS] 20. cap whoami (online user=alice & offline token_source=.env.local)")

        # 21. cap logout (--local and global)
        assert run_cmd(["cap", "logout", "--local", "-j"], cwd=auth_proj, env={"HOME": str(fake_home)}).returncode == 0
        assert not (auth_proj / ".env.local").exists()
        assert run_cmd(["cap", "logout", "-j"], cwd=auth_proj, env={"HOME": str(fake_home)}).returncode == 0
        assert not cloud_file.exists()
        print("[PASS] 21. cap logout (--local & global credentials cleaned)")

        # 22. Whole-directory cpc check catches syntax error in secondary module src/helper.cp
        (proj / "src" / "aws_leak.cp").unlink(missing_ok=True)
        (proj / "src" / "helper.cp").write_text("pub fn bad(): i32 { let x: i32 = ; }\n")
        r_dir = run_cmd(["cap", "deploy", "-d", "-j"], cwd=proj)
        assert r_dir.returncode != 0 and json.loads(r_dir.stdout)["failed_gate"] == "local_cpc_check"
        r_cpc_json = run_cmd(["/data/dev/cp/cpc/target/release/cpc", "check", "--json", "src"], cwd=proj)
        assert r_cpc_json.returncode != 0
        cpc_rep = json.loads(r_cpc_json.stdout)
        assert cpc_rep["status"] == "error" and cpc_rep["errors"] >= 1
        assert any("helper.cp" in d.get("file", "") for d in cpc_rep["diagnostics"])
        (proj / "src" / "helper.cp").unlink(missing_ok=True)
        print("[PASS] 22. Whole-directory cpc check --json & cap deploy caught secondary src/helper.cp error")

        print("\nALL 22/22 CAP DEPLOY, AUTH & CPC-DIR-CHECK REGRESSION TESTS PASSED!")
    finally:
        httpd.shutdown()
        shutil.rmtree(base, ignore_errors=True)


if __name__ == "__main__":
    main()
