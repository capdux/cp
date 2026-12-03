#!/usr/bin/env python3
"""
Atomic package refresh & Cloudflare R2 publisher (`scripts/publish_r2_pkg.py`).
Reads CF_ACCOUNT_ID and CF_API_TOKEN from environment variables (never hardcoded).

Usage:
  CF_ACCOUNT_ID=... CF_API_TOKEN=... python3 scripts/publish_r2_pkg.py taffy [parley ...] [--with-registry]
"""

import hashlib
import json
import os
import subprocess
import sys
import tempfile
import urllib.parse
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def r2_put(acct: str, tok: str, key: str, data_bytes: bytes, content_type: str) -> None:
    enc = urllib.parse.quote(key, safe="")
    req = urllib.request.Request(
        f"https://api.cloudflare.com/client/v4/accounts/{acct}/r2/buckets/capdux-packages/objects/{enc}",
        data=data_bytes,
        method="PUT",
        headers={"Authorization": f"Bearer {tok}", "Content-Type": content_type},
    )
    with urllib.request.urlopen(req, timeout=30) as r:
        res = json.loads(r.read().decode())
        if not res.get("success"):
            raise RuntimeError(f"R2 PUT {key} failed: {res}")


def main() -> None:
    args = sys.argv[1:]
    with_registry = "--with-registry" in args
    pkgs = [a for a in args if not a.startswith("--")]
    if not pkgs and not with_registry:
        print("Usage: publish_r2_pkg.py <pkg...> [--with-registry]", file=sys.stderr)
        sys.exit(2)

    acct = os.environ.get("CF_ACCOUNT_ID", "").strip()
    tok = os.environ.get("CF_API_TOKEN", "").strip()
    if not acct or not tok:
        print("ERROR: CF_ACCOUNT_ID and CF_API_TOKEN must be set in env", file=sys.stderr)
        sys.exit(2)

    # 1. Force-refresh src/index.d.cp & 4-track manuals
    for name in pkgs:
        dcp = ROOT / "packages" / name / "src" / "index.d.cp"
        if dcp.exists():
            dcp.unlink()
    if pkgs:
        subprocess.run(["python3", str(ROOT / "scripts/gen_pkg_docs.py"), "--apply"], check=True)
        subprocess.run(["python3", str(ROOT / "scripts/gen_agent_lib_ref.py")], check=True)
        subprocess.run(["python3", str(ROOT / "scripts/gen_pkg_ref.py")], check=True)

    now = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    with tempfile.TemporaryDirectory(prefix="cap_pub_") as tmpdir:
        out_dir = Path(tmpdir)
        for name in pkgs:
            pdir = ROOT / "packages" / name
            meta = json.loads((pdir / "cap.json").read_text(encoding="utf-8"))
            ver = meta.get("ver", "0.1.0")
            r = subprocess.run(
                ["cap", "pack", f"--out={out_dir}"],
                cwd=str(pdir),
                capture_output=True,
                text=True,
            )
            if r.returncode != 0:
                raise RuntimeError(f"cap pack failed for {name}: {r.stdout}\n{r.stderr}")
            cap_file = out_dir / f"{name}-{ver}.cap"
            raw = cap_file.read_bytes()
            sha = "sha256-" + hashlib.sha256(raw).hexdigest()
            unpacked = sum(f.stat().st_size for f in pdir.rglob("*") if f.is_file())
            r2_key = f"pkg/{name}/{ver}/{name}-{ver}.cap"
            r2_put(acct, tok, r2_key, raw, "application/zstd")
            packument = {
                "name": name,
                "description": meta.get("description", ""),
                "license": meta.get("license", "MIT"),
                "repository": f"https://github.com/capdux/cp/tree/main/packages/{name}",
                "latest": ver,
                "updated_at": now,
                "versions": [
                    {
                        "ver": ver,
                        "deps": {},
                        "format": "cap",
                        "integrity": sha,
                        "size": len(raw),
                        "unpacked_size": unpacked,
                        "url": f"https://dl.capdux.org/{r2_key}",
                        "security_status": "verified",
                        "published_at": now,
                    }
                ],
            }
            r2_put(
                acct,
                tok,
                f"index/{name}.json",
                json.dumps(packument, separators=(",", ":")).encode(),
                "application/json",
            )
            # Live HTTP 200 verification
            vreq = urllib.request.Request(
                f"https://dl.capdux.org/index/{name}.json",
                headers={"User-Agent": "cap-cli/1.0"},
            )
            with urllib.request.urlopen(vreq, timeout=10) as vr:
                code = vr.status
            print(f"PUBLISHED: {name}@{ver} size={len(raw)}B unpacked={unpacked}B http={code}")

    if with_registry:
        reg_bytes = (ROOT / "packages/registry.json").read_bytes()
        r2_put(acct, tok, "registry.json", reg_bytes, "application/json")
        print(f"PUBLISHED: registry.json bytes={len(reg_bytes)}")


if __name__ == "__main__":
    main()
