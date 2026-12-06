#!/usr/bin/env python3
"""End-to-end verification suite for CapPage frontend dual-source install,
flattened cap.dag.json, single-package cap.bundle.json, capdux.org-only publish guard,
and cap deploy frontend DAG pre-warming."""
import base64
import hashlib
import http.server
import io
import json
import os
import shutil
import socketserver
import subprocess
import tarfile
import threading
from pathlib import Path


def make_tgz(files_dict: dict) -> bytes:
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz") as tf:
        for rel, content in files_dict.items():
            raw = content.encode("utf-8") if isinstance(content, str) else content
            info = tarfile.TarInfo(name=f"package/{rel}")
            info.size = len(raw)
            tf.addfile(info, io.BytesIO(raw))
    return buf.getvalue()


def start_mock_registry(initial_packages: dict, record_puts: list):
    """Starts a local npm/capdux compatible mock HTTP registry."""
    store = dict(initial_packages)  # name -> {version: tgz_bytes, pkg_json: dict}

    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def _send(self, code, data, ctype="application/json"):
            raw = data if isinstance(data, bytes) else json.dumps(data).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def do_GET(self):
            path = self.path.lstrip("/")
            # URL-decode scoped package names (%2f / %2F -> /)
            path = path.replace("%2f", "/").replace("%2F", "/")
            if path.startswith("-/tarball/"):
                key = path[len("-/tarball/"):]
                for name, info in store.items():
                    safe_name = name.replace("/", "-")
                    if f"{name}-{info['version']}.tgz" == key or f"{safe_name}-{info['version']}.tgz" == key:
                        self._send(200, info["tgz"], "application/octet-stream")
                        return
                self._send(404, {"error": "tarball not found"})
                return

            # Check /<name>/<ver> existence probe
            parts = path.split("/")
            if len(parts) == 2 and parts[0] in store and store[parts[0]]["version"] == parts[1]:
                self._send(200, {"name": parts[0], "version": parts[1]})
                return

            if path in store:
                info = store[path]
                ver = info["version"]
                tgz = info["tgz"]
                shasum = hashlib.sha1(tgz).hexdigest()
                sha512 = "sha512-" + base64.b64encode(hashlib.sha512(tgz).digest()).decode("ascii")
                host_port = self.headers.get("Host")
                safe_name = path.replace("/", "-")
                meta = {
                    "name": path,
                    "dist-tags": {"latest": ver},
                    "versions": {
                        ver: {
                            "name": path,
                            "version": ver,
                            "dependencies": info.get("dependencies", {}),
                            "dist": {
                                "tarball": f"http://{host_port}/-/tarball/{safe_name}-{ver}.tgz",
                                "shasum": shasum,
                                "integrity": sha512,
                            },
                        }
                    },
                }
                self._send(200, meta)
                return

            self._send(404, {"error": f"not found: {path}"})

        def do_PUT(self):
            n = int(self.headers.get("Content-Length", "0"))
            body = json.loads(self.rfile.read(n).decode("utf-8"))
            name = body["name"]
            ver = list(body["versions"].keys())[0]
            att = list(body["_attachments"].values())[0]["data"]
            tgz_bytes = base64.b64decode(att)
            with tarfile.open(fileobj=io.BytesIO(tgz_bytes), mode="r:gz") as tf:
                members = tf.getnames()
                cap_json = json.loads(tf.extractfile("package/cap.json").read()) if "package/cap.json" in members else None
                cap_dag = json.loads(tf.extractfile("package/cap.dag.json").read()) if "package/cap.dag.json" in members else None
                cap_bundle = json.loads(tf.extractfile("package/cap.bundle.json").read()) if "package/cap.bundle.json" in members else None
            record_puts.append({
                "name": name,
                "version": ver,
                "members": members,
                "cap_json": cap_json,
                "cap_dag": cap_dag,
                "cap_bundle": cap_bundle,
            })
            store[name] = {"version": ver, "tgz": tgz_bytes, "dependencies": body["versions"][ver].get("dependencies", {})}
            self._send(200, {"ok": True})

    httpd = socketserver.TCPServer(("127.0.0.1", 0), Handler)
    port = httpd.server_address[1]
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd, port


def start_mock_deploy_server(recorded: list):
    class DeployHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_POST(self):
            n = int(self.headers.get("Content-Length", "0"))
            body = self.rfile.read(n)
            recorded.append({
                "path": self.path,
                "frontend_dag_hdr": self.headers.get("X-Cap-Frontend-Dag", ""),
                "body_json": json.loads(body.decode("utf-8")) if self.path != "/api/v1/deploy" and n > 0 else None,
            })
            if self.path == "/api/v1/repos/ensure":
                raw = b'{"ok":true,"created":false}'
            elif self.path == "/v1/internal/deps/warm":
                raw = b'{"ok":true,"warmed":3,"cached":0}'
            else:
                raw = b'{"ok":true,"url":"https://fe-app.capdux.run"}'
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

    httpd = socketserver.TCPServer(("127.0.0.1", 0), DeployHandler)
    port = httpd.server_address[1]
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd, port


def run_cmd(cmd, cwd, env=None):
    merged = os.environ.copy()
    if env:
        merged.update(env)
    return subprocess.run(cmd, cwd=cwd, env=merged, capture_output=True, text=True)


def main():
    base = Path("/tmp/test_frontend_dag_e2e")
    shutil.rmtree(base, ignore_errors=True)
    base.mkdir(parents=True)

    # Prepare packages for mock capdux.org & mock npm
    pkg_on_capdux_tgz = make_tgz({
        "package.json": json.dumps({"name": "pkg-on-capdux", "version": "1.0.0", "main": "index.js"}),
        "index.js": "export const fromCapdux = true;\n",
    })
    leaf_dep_tgz = make_tgz({
        "package.json": json.dumps({"name": "leaf-dep", "version": "0.5.0", "main": "index.js"}),
        "index.js": "export const leaf = 42;\n",
    })
    pkg_from_npm_tgz = make_tgz({
        "package.json": json.dumps({"name": "pkg-from-npm", "version": "2.0.0", "main": "index.js", "dependencies": {"leaf-dep": "^0.5.0"}}),
        "index.js": "import { leaf } from 'leaf-dep';\nexport const val = leaf + 1;\n",
    })
    rspack_core_tgz = make_tgz({
        "package.json": json.dumps({"name": "@rspack/core", "version": "1.1.8", "main": "index.js"}),
        "index.js": "module.exports = {};\n",
    })

    capdux_puts = []
    npm_puts = []
    deploy_reqs = []

    capdux_srv, capdux_port = start_mock_registry({
        "pkg-on-capdux": {"version": "1.0.0", "tgz": pkg_on_capdux_tgz, "dependencies": {}},
    }, capdux_puts)
    npm_srv, npm_port = start_mock_registry({
        "leaf-dep": {"version": "0.5.0", "tgz": leaf_dep_tgz, "dependencies": {}},
        "pkg-from-npm": {"version": "2.0.0", "tgz": pkg_from_npm_tgz, "dependencies": {"leaf-dep": "^0.5.0"}},
        "@rspack/core": {"version": "1.1.8", "tgz": rspack_core_tgz, "dependencies": {}},
    }, npm_puts)
    deploy_srv, deploy_port = start_mock_deploy_server(deploy_reqs)

    capdux_url = f"http://127.0.0.1:{capdux_port}"
    npm_url = f"http://127.0.0.1:{npm_port}"
    deploy_url = f"http://127.0.0.1:{deploy_port}"

    try:
        proj = base / "fe-app"
        (proj / "src").mkdir(parents=True)
        (proj / "package.json").write_text(json.dumps({
            "name": "fe-app",
            "version": "1.0.0",
            "main": "src/app.js",
            "dependencies": {
                "pkg-on-capdux": "^1.0.0",
                "pkg-from-npm": "^2.0.0",
            },
        }, indent=2))
        (proj / "src" / "app.js").write_text(
            "import { fromCapdux } from 'pkg-on-capdux';\nimport { val } from 'pkg-from-npm';\nexport const out = fromCapdux ? val : 0;\n"
        )

        # 1. Dual-source `cap install`: capdux.org first -> npm fallback -> post-order DAG auto-publish to capdux.org
        r = run_cmd(
            ["cap", "install", f"--capdux-registry={capdux_url}", f"--npm-registry={npm_url}"],
            cwd=proj,
            env={"CAP_TOKEN": "tok_capdux_test"},
        )
        assert r.returncode == 0, f"cap install failed:\n{r.stdout}\n{r.stderr}"
        assert (proj / "node_modules" / "pkg-on-capdux" / "index.js").exists()
        assert (proj / "node_modules" / "pkg-from-npm" / "index.js").exists()
        assert (proj / "node_modules" / "leaf-dep" / "index.js").exists()
        assert len(npm_puts) == 0, "NEVER publish to npm!"
        assert [p["name"] for p in capdux_puts] == ["leaf-dep", "pkg-from-npm"], f"Expected post-order publish ['leaf-dep', 'pkg-from-npm'], got: {[p['name'] for p in capdux_puts]}"
        for p in capdux_puts:
            assert p["cap_json"] is not None and p["cap_json"]["bundle"] == "cap.bundle.json" and p["cap_json"]["dag"] == "cap.dag.json"
            assert p["cap_dag"] is not None and p["cap_dag"]["v"] == 1
            assert p["cap_bundle"] is not None and p["cap_bundle"]["id"] == f"{p['name']}@{p['version']}"
            assert any(v.startswith("function") for v in p["cap_bundle"]["m"].values())
        print("[PASS] 1. Dual-source cap install (capdux.org first -> npm fallback -> post-order DAG auto-publish with cap.json + cap.dag.json + cap.bundle.json)")

        # 2. Verify root flattened cap.dag.json (post-order: leaf-dep@0.5.0 before pkg-from-npm@2.0.0)
        dag = json.loads((proj / "cap.dag.json").read_text())
        ids = [row[0] for row in dag["dag"]]
        assert "leaf-dep@0.5.0" in ids and "pkg-from-npm@2.0.0" in ids and "pkg-on-capdux@1.0.0" in ids
        assert ids.index("leaf-dep@0.5.0") < ids.index("pkg-from-npm@2.0.0"), f"Not topological post-order: {ids}"
        print(f"[PASS] 2. Flattened topological cap.dag.json generated cleanly: {ids}")

        # 3. Rule #7 hard safety guard: --bundle MUST refuse public registry.npmjs.org
        r_guard = run_cmd(
            ["cap", "publish", "--bundle", "--registry=https://registry.npmjs.org", "--dry-run"],
            cwd=proj,
        )
        assert r_guard.returncode != 0 and "capdux.org" in r_guard.stderr
        print("[PASS] 3. Rule #7 guard refused publishing --bundle package to registry.npmjs.org")

        # 4. cap publish --bundle --dry-run --json to capdux.org succeeds with cap.dag.json + cap.bundle.json
        r_pub = run_cmd(
            ["cap", "publish", "--bundle", f"--registry={capdux_url}", "--dry-run", "--json"],
            cwd=proj,
        )
        assert r_pub.returncode == 0, f"cap publish --bundle failed:\n{r_pub.stdout}\n{r_pub.stderr}"
        pub_data = json.loads(r_pub.stdout)
        assert pub_data["bundled"] is True and pub_data["cap_dag"]["v"] == 1
        print("[PASS] 4. cap publish --bundle --dry-run --json produced cap.json + cap.dag.json + cap.bundle.json")

        # 5. cap deploy triggers Capdux server-side frontend DAG pre-warming (`POST /internal/deps/warm`)
        (proj / "src" / "main.cp").write_text('import { print } from "cap:io";\npub fn main() {\n    print("fe+actor");\n}\n')
        (proj / "cap.json").write_text(json.dumps({"name": "fe-app", "ver": "1.0.0"}))
        r_dep = run_cmd(
            ["cap", "deploy", "-s", deploy_url, "-t", "tok_deploy_test", "-j"],
            cwd=proj,
        )
        assert r_dep.returncode == 0, f"cap deploy failed:\n{r_dep.stdout}\n{r_dep.stderr}"
        dep_call = [x for x in deploy_reqs if x["path"] == "/api/v1/deploy"][0]
        assert dep_call["frontend_dag_hdr"] == "present"
        warm_calls = [x for x in deploy_reqs if x["path"] == "/v1/internal/deps/warm"]
        assert len(warm_calls) == 1 and warm_calls[0]["body_json"]["app"] == "fe-app"
        assert len(warm_calls[0]["body_json"]["cap_dag"]["dag"]) == 3
        print("[PASS] 5. cap deploy sent X-Cap-Frontend-Dag & triggered POST /v1/internal/deps/warm cache pre-warming!")

        # 6. cap add <pkg> on frontend package.json project -> writes package.json + dual-source install + mirrors to capdux.org
        add_proj = base / "fe-add-app"
        add_proj.mkdir()
        (add_proj / "package.json").write_text(json.dumps({"name": "fe-add-app", "version": "1.0.0"}, indent=2))
        r_add = run_cmd(
            ["cap", "add", "pkg-on-capdux@^1.0.0", f"--capdux-registry={capdux_url}", f"--npm-registry={npm_url}"],
            cwd=add_proj,
            env={"CAP_TOKEN": "tok_capdux_test"},
        )
        assert r_add.returncode == 0, f"cap add failed:\n{r_add.stdout}\n{r_add.stderr}"
        pj = json.loads((add_proj / "package.json").read_text())
        assert pj["dependencies"]["pkg-on-capdux"] == "^1.0.0"
        assert (add_proj / "node_modules" / "pkg-on-capdux" / "index.js").exists()
        assert any(row[0] == "pkg-on-capdux@1.0.0" for row in json.loads((add_proj / "cap.dag.json").read_text())["dag"])
        print("[PASS] 6. cap add <pkg> updated package.json, installed from capdux.org & generated cap.dag.json")

        # 7. cap remove <pkg> on frontend package.json project -> removes from package.json, node_modules & refreshes cap.dag.json
        r_rm = run_cmd(["cap", "remove", "pkg-on-capdux"], cwd=add_proj)
        assert r_rm.returncode == 0, f"cap remove failed:\n{r_rm.stdout}\n{r_rm.stderr}"
        pj2 = json.loads((add_proj / "package.json").read_text())
        assert "pkg-on-capdux" not in pj2.get("dependencies", {})
        assert not (add_proj / "node_modules" / "pkg-on-capdux").exists()
        assert len(json.loads((add_proj / "cap.dag.json").read_text())["dag"]) == 0
        print("[PASS] 7. cap remove <pkg> cleaned package.json, node_modules & refreshed cap.dag.json")

        # 8. Auto-install @rspack/core when missing in project, ancestors, and global ~/.cap/tools
        iso_home = base / "iso_home"
        iso_home.mkdir()
        rspack_proj = base / "fe-rspack-auto"
        rspack_proj.mkdir()
        (rspack_proj / "package.json").write_text(json.dumps({"name": "fe-rspack-auto", "version": "1.0.0"}, indent=2))
        r_rs = run_cmd(
            ["cap", "install", f"--capdux-registry={capdux_url}", f"--npm-registry={npm_url}"],
            cwd=rspack_proj,
            env={"HOME": str(iso_home), "NODE_PATH": ""},
        )
        assert r_rs.returncode == 0, f"rspack auto-install failed:\n{r_rs.stdout}\n{r_rs.stderr}"
        installed_rspack = iso_home / ".cap" / "tools" / "node_modules" / "@rspack" / "core" / "package.json"
        assert installed_rspack.exists(), f"@rspack/core was not auto-installed into {installed_rspack}!\nstderr={r_rs.stderr}"
        # Second run detects it immediately and skips auto-install
        r_rs2 = run_cmd(
            ["cap", "install", f"--capdux-registry={capdux_url}", f"--npm-registry={npm_url}"],
            cwd=rspack_proj,
            env={"HOME": str(iso_home), "NODE_PATH": ""},
        )
        assert r_rs2.returncode == 0 and "auto-installing" not in r_rs2.stderr
        print("[PASS] 8. cap install auto-installed @rspack/core into ~/.cap/tools when missing (and skipped on 2nd run)")

        print("\nALL 8/8 FRONTEND ADD/REMOVE/INSTALL/RSPACK-AUTO/DAG/BUNDLE/DEPLOY TESTS PASSED!")
    finally:
        capdux_srv.shutdown()
        npm_srv.shutdown()
        deploy_srv.shutdown()
        shutil.rmtree(base, ignore_errors=True)


if __name__ == "__main__":
    main()
