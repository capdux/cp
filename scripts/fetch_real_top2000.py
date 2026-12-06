#!/usr/bin/env python3
"""Fetch real download-ranked Top 2000 lists from crates.io & npm (wooorm/npm-high-impact + api.npmjs.org)
and diff against packages/registry.json + existing packages/ dirs to produce strictly download-ordered
work queues in temp/top2000_queue_{crates,npm}.json."""

import json
import os
import re
import time
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path("/data/dev/cp")
OUT_DIR = ROOT / "temp"
OUT_DIR.mkdir(exist_ok=True)
UA = "cp-lang-ecosystem-top2000/1.0 (https://capdux.org)"


def load_mapped():
    reg = json.loads((ROOT / "packages/registry.json").read_text())
    npm_mapped = set()
    crate_mapped = set()
    for e in reg.get("entries", []):
        src = (e.get("source_registry") or "").lower()
        name = (e.get("source_name") or "").lower()
        target = (e.get("cp_target") or "").lower()
        aliases = [a.lower() for a in e.get("aliases", [])]
        if src == "npm":
            npm_mapped.add(name)
            npm_mapped.add(target)
            npm_mapped.update(aliases)
        elif src in ("crates.io", "crates", "cargo"):
            crate_mapped.add(name)
            crate_mapped.add(target)
            crate_mapped.update(aliases)
    # Also collect all existing package directories under packages/
    pkg_dirs = set()
    for p in (ROOT / "packages").iterdir():
        if p.is_dir():
            if p.name.startswith("@"):
                for sub in p.iterdir():
                    if sub.is_dir():
                        pkg_dirs.add(f"{p.name}/{sub.name}".lower())
                        pkg_dirs.add(sub.name.lower())
            else:
                pkg_dirs.add(p.name.lower())
    return npm_mapped, crate_mapped, pkg_dirs


def fetch_crates_top2000():
    cache = OUT_DIR / "real_top2000_crates.json"
    if cache.exists() and cache.stat().st_size > 100000:
        return json.loads(cache.read_text())
    crates = []
    for page in range(1, 21):
        url = f"https://crates.io/api/v1/crates?sort=downloads&per_page=100&page={page}"
        req = urllib.request.Request(url, headers={"User-Agent": UA})
        with urllib.request.urlopen(req, timeout=25) as r:
            data = json.loads(r.read())
            for c in data.get("crates", []):
                crates.append({
                    "rank": len(crates) + 1,
                    "name": c["name"],
                    "version": c.get("max_stable_version") or c.get("newest_version") or "",
                    "downloads": c["downloads"],
                    "recent_downloads": c.get("recent_downloads", 0),
                    "repository": c.get("repository") or "",
                    "description": (c.get("description") or "").strip()[:140],
                })
        time.sleep(0.25)
    cache.write_text(json.dumps(crates, indent=2, ensure_ascii=False))
    return crates


def fetch_npm_top2000():
    cache = OUT_DIR / "real_top2000_npm.json"
    if cache.exists() and cache.stat().st_size > 50000:
        return json.loads(cache.read_text())
    url = "https://raw.githubusercontent.com/wooorm/npm-high-impact/main/lib/top-download.js"
    req = urllib.request.Request(url, headers={"User-Agent": UA})
    with urllib.request.urlopen(req, timeout=25) as r:
        txt = r.read().decode("utf-8", errors="ignore")
    all_names = re.findall(r"'([a-zA-Z0-9._@/-]+)'", txt)
    # Deduplicate preserving order; keep up to 2500 unscoped + scoped
    seen = set()
    unscoped = []
    scoped = []
    for n in all_names:
        if n in seen:
            continue
        seen.add(n)
        if n.startswith("@"):
            scoped.append(n)
        elif "/" not in n:
            unscoped.append(n)
    # Query weekly downloads in bulk for unscoped (npm bulk API only supports unscoped)
    results = []
    target_unscoped = unscoped[:2500]
    for i in range(0, len(target_unscoped), 100):
        batch = target_unscoped[i : i + 100]
        joined = ",".join(urllib.parse.quote(x, safe="") for x in batch)
        api_url = f"https://api.npmjs.org/downloads/point/last-week/{joined}"
        req2 = urllib.request.Request(api_url, headers={"User-Agent": UA})
        try:
            with urllib.request.urlopen(req2, timeout=25) as r2:
                data = json.loads(r2.read())
                for pkg, info in data.items():
                    if isinstance(info, dict) and "downloads" in info:
                        results.append({"name": pkg, "weekly_downloads": int(info["downloads"])})
        except Exception as ex:
            print(f"npm batch {i} err:", ex)
        time.sleep(0.12)
    results.sort(key=lambda x: x["weekly_downloads"], reverse=True)
    top2000 = []
    for idx, item in enumerate(results[:2000], 1):
        item["rank"] = idx
        top2000.append(item)
    cache.write_text(json.dumps(top2000, indent=2, ensure_ascii=False))
    return top2000


def main():
    npm_mapped, crate_mapped, pkg_dirs = load_mapped()
    crates = fetch_crates_top2000()
    npms = fetch_npm_top2000()

    # Filter out already-mapped & platform-specific/windows/apple/proc-macro-internal/types-only noise
    SKIP_CRATE_PREFIXES = (
        "windows-sys", "windows_", "windows-targets", "windows-core", "windows-result",
        "windows-strings", "windows-link", "windows-implement", "windows-interface",
        "winapi", "core-foundation", "objc2", "objc-", "block2", "dispatch2",
        "redox_", "wasi", "wasm-bindgen", "js-sys", "web-sys", "hermit-abi",
        "android-", "fuchsia-", "target-lexicon", "rustc-", "proc-macro",
    )

    missing_crates = []
    skipped_platform_crates = 0
    for c in crates:
        nl = c["name"].lower()
        if nl in crate_mapped or nl in pkg_dirs or nl.replace("_", "-") in crate_mapped or nl.replace("-", "_") in crate_mapped:
            continue
        if any(nl.startswith(p) for p in SKIP_CRATE_PREFIXES):
            skipped_platform_crates += 1
            continue
        missing_crates.append(c)

    missing_npm = []
    for n in npms:
        nl = n["name"].lower()
        if nl in npm_mapped or nl in pkg_dirs:
            continue
        missing_npm.append(n)

    (OUT_DIR / "top2000_queue_crates.json").write_text(json.dumps(missing_crates, indent=2, ensure_ascii=False))
    (OUT_DIR / "top2000_queue_npm.json").write_text(json.dumps(missing_npm, indent=2, ensure_ascii=False))

    print(f"=== TOP 2000 AUDIT ===")
    print(f"crates.io: fetched={len(crates)}, already_mapped={len(crates) - len(missing_crates) - skipped_platform_crates}, platform_skipped={skipped_platform_crates}, remaining_queue={len(missing_crates)}")
    print(f"npm:       fetched={len(npms)}, already_mapped={len(npms) - len(missing_npm)}, remaining_queue={len(missing_npm)}")
    print("\nTop 20 remaining crates.io:")
    for c in missing_crates[:20]:
        print(f"  #{c['rank']:4d} {c['name']:30s} dl={c['downloads']:>12,d}  {c['description'][:60]}")
    print("\nTop 20 remaining npm:")
    for n in missing_npm[:20]:
        print(f"  #{n['rank']:4d} {n['name']:30s} wk={n['weekly_downloads']:>12,d}")


if __name__ == "__main__":
    main()
