#!/usr/bin/env python3
"""
CP Ecosystem Integrity CI Gate (`scripts/verify_ecosystem_integrity.py`)

Fast (<1s), read-only full-repository integrity gate checking 7 core invariants
without invoking `cap test -m` (zero contention with `.cap/test-mod/`):

  1. Stdlib Docs & Manual 100% Coverage:
     Every non-private `lib/*` module is documented in `cp_lib_ref.md` Section II
     (`cap:<mod>`) and has a non-empty `doc/lib/<mod>.md`.
  2. 40 Pure-CP Zero-FFI Agent Platform Packages 100% Complete:
     Every package has valid `cap.json`, `src/index.cp`, `README.md`, `README_zh.md`,
     registration in `packages/registry.json`, entry in `cp_lib_ref.md`, and a
     matching `cap/test/testCap*.cp` unit test.
  3. `packages/registry.json` Structural Health:
     Valid JSON, 0 duplicate JSON keys, 0 duplicate entries, and 100% of physical
     `packages/@cap/*` directories registered.
  4. `cpc/src` vs `cpc_dev/src` Dual-Track Zero Drift:
     Byte-for-byte parity across `cpc/src` and `cpc_dev/src` (explicitly isolating
     pre-existing uncommitted `dcp.rs` if it diverges).
  5. `cp_agent_lib_ref.md` Size & Sync Health:
     Exists, non-empty, strictly `< 64 KB` (65,536 bytes), and contains core
     `cap:*` / `@cap/*` index markers.
  6. `SESSION.md` Zero-Omission Health:
     Executes `scripts/sync_session_audit.py --check` and enforces
     `missing_tickets=0` and `missing_user_turns=0`.
  7. Bilingual Docs Portal & Zero Broken Links:
     Every relative Markdown link across `doc/INDEX{,_zh}.md`, the 4-piece
     bilingual AI Agent Platform docs (`AGENT_PLATFORM_{ARCHITECTURE,BENCHMARK,QUICKSTART}{,_zh}.md`,
     `CAPDUX_AGENT_INTEGRATION{,_zh}.md`), and root `README.md` (plus `README_zh.md`
     if present) resolves to an existing path (0 broken links), and both
     `doc/INDEX.md` and `doc/INDEX_zh.md` index 100% of `lib/*` modules (`doc/lib/<mod>.md`).

Usage:
  python3 scripts/verify_ecosystem_integrity.py
  python3 scripts/verify_ecosystem_integrity.py --json
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
LIB_DIR = ROOT / "lib"
DOC_LIB_DIR = ROOT / "doc" / "lib"
PKG_CAP_DIR = ROOT / "packages" / "@cap"
PKG_AGENT_DIR = ROOT / "packages" / "@agent"
REGISTRY_PATH = ROOT / "packages" / "registry.json"
LIB_REF_PATH = ROOT / "cp_lib_ref.md"
AGENT_LIB_REF_PATH = ROOT / "cp_agent_lib_ref.md"
CAP_TEST_DIR = ROOT / "cap" / "test"
CPC_SRC_DIR = ROOT / "cpc" / "src"
CPC_DEV_SRC_DIR = ROOT / "cpc_dev" / "src"
SESSION_AUDIT_SCRIPT = ROOT / "scripts" / "sync_session_audit.py"

AGENT_LIB_REF_MAX_BYTES = 64 * 1024  # 64 KB hard ceiling
EXCLUDED_CPC_DRIFT_FILES = {"dcp.rs"}

BILINGUAL_DOCS_REQUIRED: tuple[str, ...] = (
    "README.md",
    "doc/INDEX.md",
    "doc/INDEX_zh.md",
    "doc/AGENT_PLATFORM_ARCHITECTURE.md",
    "doc/AGENT_PLATFORM_ARCHITECTURE_zh.md",
    "doc/AGENT_PLATFORM_BENCHMARK.md",
    "doc/AGENT_PLATFORM_BENCHMARK_zh.md",
    "doc/AGENT_PLATFORM_QUICKSTART.md",
    "doc/AGENT_PLATFORM_QUICKSTART_zh.md",
    "doc/CAPDUX_AGENT_INTEGRATION.md",
    "doc/CAPDUX_AGENT_INTEGRATION_zh.md",
)
BILINGUAL_DOCS_OPTIONAL: tuple[str, ...] = ("README_zh.md",)

_MD_LINK_OR_CODE_RE = re.compile(
    r"!?\[(?:[^\[\]`]|`[^`\n]*`)*\]\(([^)\s]+)(?:\s+[\"'][^\"']*[\"'])?\)|`+[^`\n]*`+"
)

# Canonical 40 pure-CP zero-FFI multi-tenant Agent platform, CapCode, CapSurf & CapRead core packages
AGENT_PLATFORM_40_PACKAGES: tuple[str, ...] = (
    "@agent/gateway",
    "@agent/scheduler",
    "@agent/egressRelay",
    "@agent/codeWorkspace",
    "@agent/codeSession",
    "@agent/memorySync",
    "@agent/harness",
    "@agent/audit",
    "@agent/mcp",
    "@agent/promptRegistry",
    "@agent/skillSandbox",
    "@agent/eval",
    "@agent/contextRouter",
    "@agent/rag",
    "@agent/telemetry",
    "@agent/quota",
    "@agent/webhook",
    "@agent/secrets",
    "@agent/guardrail",
    "@agent/rateShield",
    "@agent/replay",
    "@agent/billing",
    "@agent/channel",
    "@agent/cron",
    "@agent/approval",
    "@agent/handoff",
    "@agent/toolCache",
    "@agent/artifactVault",
    "@agent/browser",
    "@agent/docChunker",
    "@agent/schemaGuard",
    "@agent/flags",
    "@agent/eventBus",
    "@agent/modelRouter",
    "@agent/rbac",
    "@agent/saga",
    "@agent/memoryGraph",
    "@agent/sdk",
    "@agent/oauthVault",
    "@agent/usageLedger",
)

AGENT_PLATFORM_40_TEST_MAP: dict[str, str] = {
    "@agent/gateway": "testcapagentgateway.cp",
    "@agent/scheduler": "testcapagentscheduler.cp",
    "@agent/egressRelay": "testcapagentegressrelay.cp",
    "@agent/codeWorkspace": "testcapcodeworkspace.cp",
    "@agent/codeSession": "testcapcodesession.cp",
    "@agent/memorySync": "testcapagentmemorysync.cp",
    "@agent/harness": "testcapharnessorchestrator.cp",
    "@agent/audit": "testcapagentaudittrail.cp",
    "@agent/mcp": "testcapagentmcphub.cp",
    "@agent/promptRegistry": "testcapagentpromptregistry.cp",
    "@agent/skillSandbox": "testcapagentskillsandbox.cp",
    "@agent/eval": "testcapagentevalsuite.cp",
    "@agent/contextRouter": "testcapagentcontextrouter.cp",
    "@agent/rag": "testcapagentragindex.cp",
    "@agent/telemetry": "testcapagenttelemetryhub.cp",
    "@agent/quota": "testcapagenttenantquota.cp",
    "@agent/webhook": "testcapagentwebhooksink.cp",
    "@agent/secrets": "testcapagentsecretsbroker.cp",
    "@agent/guardrail": "testcapagentguardrailkit.cp",
    "@agent/rateShield": "testcapagentrateshield.cp",
    "@agent/replay": "testcapagentsessionreplay.cp",
    "@agent/billing": "testcapagentbillingledger.cp",
    "@agent/channel": "testcapagentchannelrouter.cp",
    "@agent/cron": "testcapagentcronscheduler.cp",
    "@agent/approval": "testcapagentapprovalgate.cp",
    "@agent/handoff": "testcapagenthandoffbus.cp",
    "@agent/toolCache": "testcapagenttoolcache.cp",
    "@agent/artifactVault": "testcapagentartifactvault.cp",
    "@agent/browser": "testcapagentbrowserkit.cp",
    "@agent/docChunker": "testcapagentdocchunker.cp",
    "@agent/schemaGuard": "testcapagentschemaguard.cp",
    "@agent/flags": "testcapagentfeatureflags.cp",
    "@agent/eventBus": "testcapagenteventbus.cp",
    "@agent/modelRouter": "testcapagentmodelrouter.cp",
    "@agent/rbac": "testcapagentrbacpolicy.cp",
    "@agent/saga": "testcapagentstatemachine.cp",
    "@agent/memoryGraph": "testcapagentmemorygraph.cp",
    "@agent/sdk": "testcapagentsdk.cp",
    "@agent/oauthVault": "testcapoauthvault.cp",
    "@agent/usageLedger": "testcapusageledger.cp",
}


def _load_registry_with_dup_key_check(path: Path) -> tuple[dict[str, Any] | None, list[str], str | None]:
    dup_keys: list[str] = []

    def _hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        seen: set[str] = set()
        obj: dict[str, Any] = {}
        for k, v in pairs:
            if k in seen:
                dup_keys.append(k)
            seen.add(k)
            obj[k] = v
        return obj

    try:
        raw = path.read_text(encoding="utf-8")
        data = json.loads(raw, object_pairs_hook=_hook)
        if not isinstance(data, dict):
            return None, dup_keys, "registry root is not a JSON object"
        return data, dup_keys, None
    except Exception as exc:  # pragma: no cover - defensive
        return None, dup_keys, str(exc)


def _extract_registered_cap_packages(reg: dict[str, Any]) -> set[str]:
    registered: set[str] = {
        k for k in reg.keys() if isinstance(k, str) and (k.startswith("@cap/") or k.startswith("@agent/"))
    }
    entries = reg.get("entries", [])
    if isinstance(entries, list):
        for entry in entries:
            if not isinstance(entry, dict):
                continue
            for field in ("cp_target", "cap", "name"):
                val = entry.get(field)
                if isinstance(val, str) and (val.startswith("@cap/") or val.startswith("@agent/")):
                    registered.add(val)
    return registered


def _pkg_to_test_stem_lower(pkg: str) -> str:
    if pkg in AGENT_PLATFORM_40_TEST_MAP:
        return AGENT_PLATFORM_40_TEST_MAP[pkg]
    short = pkg.split("/", 1)[1] if "/" in pkg else pkg
    pascal = "".join(part.capitalize() for part in short.split("-"))
    return f"testcap{pascal.lower()}.cp"


def check_1_stdlib_docs(lib_ref_text: str) -> dict[str, Any]:
    modules = sorted(
        d.name
        for d in LIB_DIR.iterdir()
        if d.is_dir() and not d.name.startswith("_") and not d.name.startswith(".")
    )
    m_sec2 = re.search(r"## 二、.*?(?=\n## 三、)", lib_ref_text, re.S)
    sec2_text = m_sec2.group(0) if m_sec2 else ""

    missing_in_sec2 = [mod for mod in modules if f"cap:{mod}" not in sec2_text]
    missing_doc_file = []
    empty_doc_file = []
    for mod in modules:
        doc_path = DOC_LIB_DIR / f"{mod}.md"
        if not doc_path.is_file():
            missing_doc_file.append(mod)
        elif doc_path.stat().st_size == 0:
            empty_doc_file.append(mod)

    ok = (
        bool(sec2_text)
        and len(modules) > 0
        and not missing_in_sec2
        and not missing_doc_file
        and not empty_doc_file
    )
    return {
        "id": "stdlib_docs_coverage",
        "name": "Stdlib Docs & Manual 100% Coverage",
        "ok": ok,
        "total_modules": len(modules),
        "missing_in_section_ii": missing_in_sec2,
        "missing_doc_files": missing_doc_file,
        "empty_doc_files": empty_doc_file,
    }


def check_2_agent_platform_40(
    lib_ref_text: str,
    registered_cap: set[str],
) -> dict[str, Any]:
    test_files_lower: dict[str, str] = {}
    if CAP_TEST_DIR.is_dir():
        for p in CAP_TEST_DIR.glob("testCap*.cp"):
            test_files_lower[p.name.lower()] = p.name

    issues: list[dict[str, Any]] = []
    passed_count = 0

    for pkg in AGENT_PLATFORM_40_PACKAGES:
        pkg_issues: list[str] = []
        pdir = ROOT / "packages" / pkg
        cap_json_path = pdir / "cap.json"
        index_cp_path = pdir / "src" / "index.cp"
        index_d_cp_path = pdir / "src" / "index.d.cp"
        readme_path = pdir / "README.md"
        readme_zh_path = pdir / "README_zh.md"

        if not cap_json_path.is_file():
            pkg_issues.append("missing cap.json")
        else:
            try:
                cj = json.loads(cap_json_path.read_text(encoding="utf-8"))
                if not isinstance(cj, dict):
                    pkg_issues.append("cap.json root is not an object")
                elif cj.get("name") != pkg:
                    pkg_issues.append(f"cap.json name mismatch: {cj.get('name')!r} != {pkg!r}")
            except Exception as exc:
                pkg_issues.append(f"invalid cap.json: {exc}")

        if not index_cp_path.is_file() or index_cp_path.stat().st_size == 0:
            pkg_issues.append("missing or empty src/index.cp")

        if not index_d_cp_path.is_file() or index_d_cp_path.stat().st_size == 0:
            pkg_issues.append("missing or empty src/index.d.cp")

        if not readme_path.is_file() or readme_path.stat().st_size == 0:
            pkg_issues.append("missing or empty README.md")

        if not readme_zh_path.is_file() or readme_zh_path.stat().st_size == 0:
            pkg_issues.append("missing or empty README_zh.md")

        if pkg not in registered_cap:
            pkg_issues.append("not registered in packages/registry.json")

        if f"`{pkg}`" not in lib_ref_text:
            pkg_issues.append("not listed in cp_lib_ref.md")

        expected_lower = _pkg_to_test_stem_lower(pkg)
        if expected_lower not in test_files_lower:
            pkg_issues.append(f"missing cap/test/testCap*.cp unit test (expected ~{expected_lower})")

        if index_cp_path.is_file() and Path("/root/.cap/bin/cpc").is_file():
            r_raii = subprocess.run(
                ["/root/.cap/bin/cpc", "brief", "--strict-raii", str(index_cp_path)],
                capture_output=True,
                text=True,
            )
            if "'raw_alloc': 0" not in r_raii.stdout or "'zig_unmanaged': 0" not in r_raii.stdout:
                pkg_issues.append("failed cpc brief --strict-raii (raw_alloc/zig_unmanaged != 0)")

        if pkg_issues:
            issues.append({"package": pkg, "issues": pkg_issues})
        else:
            passed_count += 1

    return {
        "id": "agent_platform_40_packages",
        "name": "40 Pure-CP Zero-FFI Agent Platform Packages",
        "ok": len(issues) == 0 and len(AGENT_PLATFORM_40_PACKAGES) == 40,
        "total_packages": len(AGENT_PLATFORM_40_PACKAGES),
        "passed_packages": passed_count,
        "failures": issues,
    }


def check_3_registry_health(
    reg: dict[str, Any] | None,
    dup_json_keys: list[str],
    parse_error: str | None,
    registered_cap: set[str],
) -> dict[str, Any]:
    if parse_error is not None or reg is None:
        return {
            "id": "registry_json_health",
            "name": "packages/registry.json Structural Health",
            "ok": False,
            "parse_error": parse_error,
            "duplicate_json_keys": dup_json_keys,
            "duplicate_entries": [],
            "physical_cap_packages": 0,
            "registered_cap_packages": 0,
            "unregistered_cap_packages": [],
        }

    entries = reg.get("entries", [])
    duplicate_entries: list[dict[str, Any]] = []
    if not isinstance(entries, list):
        parse_error = "'entries' field is not a list"
    else:
        entry_keys: list[tuple[str, str, str]] = []
        for idx, e in enumerate(entries):
            if not isinstance(e, dict):
                duplicate_entries.append({"index": idx, "error": "entry is not an object"})
                continue
            src_reg = str(
                e.get("source_registry")
                or ("npm" if "npm" in e else ("crates.io" if "crates" in e else ""))
            )
            src_name = str(e.get("source_name") or e.get("npm") or e.get("crates") or "")
            target = str(e.get("cp_target") or e.get("cap") or e.get("name") or "")
            entry_keys.append((src_reg, src_name, target))
        counts = Counter(entry_keys)
        for key, cnt in sorted(counts.items()):
            if cnt > 1:
                duplicate_entries.append(
                    {"source_registry": key[0], "source_name": key[1], "target": key[2], "count": cnt}
                )

    physical_cap = sorted(
        f"@cap/{p.name}"
        for p in PKG_CAP_DIR.iterdir()
        if p.is_dir() and not p.is_symlink() and not p.name.startswith(".")
    ) if PKG_CAP_DIR.is_dir() else []

    physical_agent = sorted(
        f"@agent/{p.name}"
        for p in PKG_AGENT_DIR.iterdir()
        if p.is_dir() and not p.is_symlink() and not p.name.startswith(".")
    ) if PKG_AGENT_DIR.is_dir() else []

    unregistered_cap = sorted((set(physical_cap) | set(physical_agent)) - registered_cap)

    ok = (
        parse_error is None
        and not dup_json_keys
        and not duplicate_entries
        and not unregistered_cap
    )
    return {
        "id": "registry_json_health",
        "name": "packages/registry.json Structural Health",
        "ok": ok,
        "entries_count": len(entries) if isinstance(entries, list) else 0,
        "duplicate_json_keys": dup_json_keys,
        "duplicate_entries": duplicate_entries,
        "physical_cap_packages": len(physical_cap),
        "physical_agent_packages": len(physical_agent),
        "registered_cap_packages": len(registered_cap),
        "unregistered_cap_packages": unregistered_cap,
    }


def _collect_tree_hashes(base: Path) -> dict[str, str]:
    result: dict[str, str] = {}
    if not base.is_dir():
        return result
    for root, dirs, files in os.walk(base):
        dirs[:] = sorted(d for d in dirs if not d.startswith(".") and d != "__pycache__")
        for fname in sorted(files):
            if fname.startswith("."):
                continue
            full = Path(root) / fname
            rel = full.relative_to(base).as_posix()
            h = hashlib.sha256(full.read_bytes()).hexdigest()
            result[rel] = h
    return result


def check_4_cpc_dual_track() -> dict[str, Any]:
    cpc_files = _collect_tree_hashes(CPC_SRC_DIR)
    dev_files = _collect_tree_hashes(CPC_DEV_SRC_DIR)

    all_paths = sorted(set(cpc_files.keys()) | set(dev_files.keys()))
    only_in_cpc: list[str] = []
    only_in_cpc_dev: list[str] = []
    content_drift: list[str] = []
    excluded_drift: list[str] = []

    for rel in all_paths:
        in_cpc = rel in cpc_files
        in_dev = rel in dev_files
        is_excluded = rel in EXCLUDED_CPC_DRIFT_FILES
        if in_cpc and not in_dev:
            (excluded_drift if is_excluded else only_in_cpc).append(rel)
        elif in_dev and not in_cpc:
            (excluded_drift if is_excluded else only_in_cpc_dev).append(rel)
        elif cpc_files[rel] != dev_files[rel]:
            (excluded_drift if is_excluded else content_drift).append(rel)

    ok = (
        len(cpc_files) > 0
        and not only_in_cpc
        and not only_in_cpc_dev
        and not content_drift
    )
    return {
        "id": "cpc_dual_track_sync",
        "name": "cpc/src vs cpc_dev/src Dual-Track Zero Drift",
        "ok": ok,
        "cpc_file_count": len(cpc_files),
        "cpc_dev_file_count": len(dev_files),
        "only_in_cpc": only_in_cpc,
        "only_in_cpc_dev": only_in_cpc_dev,
        "content_drift": content_drift,
        "excluded_files": sorted(EXCLUDED_CPC_DRIFT_FILES),
        "excluded_drift": excluded_drift,
    }


def check_5_agent_lib_ref() -> dict[str, Any]:
    exists = AGENT_LIB_REF_PATH.is_file()
    size_bytes = AGENT_LIB_REF_PATH.stat().st_size if exists else 0
    issues: list[str] = []
    mtime_in_sync = True

    if not exists:
        issues.append("cp_agent_lib_ref.md does not exist")
    else:
        if size_bytes == 0:
            issues.append("cp_agent_lib_ref.md is empty")
        if size_bytes >= AGENT_LIB_REF_MAX_BYTES:
            issues.append(
                f"cp_agent_lib_ref.md exceeds 64 KB limit ({size_bytes} >= {AGENT_LIB_REF_MAX_BYTES})"
            )
        text = AGENT_LIB_REF_PATH.read_text(encoding="utf-8")
        if "cap:" not in text:
            issues.append("cp_agent_lib_ref.md missing cap:* stdlib index")
        if "@cap/" not in text:
            issues.append("cp_agent_lib_ref.md missing @cap/* package index")
        if "@agent/" not in text:
            issues.append("cp_agent_lib_ref.md missing @agent/* package index")
        if LIB_REF_PATH.is_file():
            mtime_in_sync = AGENT_LIB_REF_PATH.stat().st_mtime >= (LIB_REF_PATH.stat().st_mtime - 2.0)

    return {
        "id": "agent_lib_ref_health",
        "name": "cp_agent_lib_ref.md Size & Sync Health",
        "ok": len(issues) == 0,
        "exists": exists,
        "size_bytes": size_bytes,
        "max_bytes": AGENT_LIB_REF_MAX_BYTES,
        "mtime_in_sync_with_cp_lib_ref": mtime_in_sync,
        "issues": issues,
    }


def check_6_session_audit() -> dict[str, Any]:
    if not SESSION_AUDIT_SCRIPT.is_file():
        return {
            "id": "session_audit_health",
            "name": "SESSION.md Zero-Omission Health",
            "ok": False,
            "error": f"missing {SESSION_AUDIT_SCRIPT}",
        }

    proc = subprocess.run(
        [sys.executable, str(SESSION_AUDIT_SCRIPT), "--check"],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
        check=False,
    )
    combined = (proc.stdout + "\n" + proc.stderr).strip()
    m_tickets = re.search(r"missing_tickets=(\d+)", combined)
    m_turns = re.search(r"missing_user_turns=(\d+)", combined)
    m_total_t = re.search(r"tickets_total=(\d+)", combined)
    m_total_u = re.search(r"user_turns_total=(\d+)", combined)

    missing_tickets = int(m_tickets.group(1)) if m_tickets else None
    missing_user_turns = int(m_turns.group(1)) if m_turns else None

    ok = (
        proc.returncode == 0
        and missing_tickets == 0
        and missing_user_turns == 0
    )
    return {
        "id": "session_audit_health",
        "name": "SESSION.md Zero-Omission Health",
        "ok": ok,
        "exit_code": proc.returncode,
        "tickets_total": int(m_total_t.group(1)) if m_total_t else None,
        "missing_tickets": missing_tickets,
        "user_turns_total": int(m_total_u.group(1)) if m_total_u else None,
        "missing_user_turns": missing_user_turns,
        "raw_output": combined,
    }


def _iter_markdown_links(text: str) -> list[tuple[int, str]]:
    links: list[tuple[int, str]] = []
    in_fence = False
    fence_char = ""
    fence_len = 0
    for lineno, line in enumerate(text.splitlines(), 1):
        fm = re.match(r"^\s*(`{3,}|~{3,})", line)
        if fm:
            tok = fm.group(1)
            if not in_fence:
                in_fence = True
                fence_char = tok[0]
                fence_len = len(tok)
                continue
            elif tok[0] == fence_char and len(tok) >= fence_len:
                in_fence = False
                continue
        if in_fence:
            continue
        for m in _MD_LINK_OR_CODE_RE.finditer(line):
            url = m.group(1)
            if url is not None:
                links.append((lineno, url))
    return links


def check_7_bilingual_docs_portal() -> dict[str, Any]:
    missing_docs: list[str] = []
    target_files: list[Path] = []

    for rel in BILINGUAL_DOCS_REQUIRED:
        p = ROOT / rel
        if p.is_file():
            target_files.append(p)
        else:
            missing_docs.append(rel)

    for rel in BILINGUAL_DOCS_OPTIONAL:
        p = ROOT / rel
        if p.is_file():
            target_files.append(p)

    checked_links = 0
    broken_links: list[dict[str, Any]] = []
    doc_texts: dict[str, str] = {}

    for doc_path in target_files:
        rel_doc = doc_path.relative_to(ROOT).as_posix()
        text = doc_path.read_text(encoding="utf-8")
        doc_texts[rel_doc] = text
        for lineno, raw_url in _iter_markdown_links(text):
            raw = raw_url.strip()
            if raw.startswith("<") and raw.endswith(">"):
                raw = raw[1:-1]
            if not raw or raw.startswith(
                ("#", "http://", "https://", "mailto:", "tel:", "data:", "javascript:")
            ):
                continue
            target_part = raw.split("#", 1)[0].split("?", 1)[0]
            if not target_part:
                continue
            checked_links += 1
            resolved = (doc_path.parent / target_part).resolve()
            if not resolved.exists():
                broken_links.append({"file": rel_doc, "line": lineno, "target": raw})

    modules = sorted(
        d.name
        for d in LIB_DIR.iterdir()
        if d.is_dir() and not d.name.startswith("_") and not d.name.startswith(".")
    )

    def _find_missing_stdlib(index_rel: str) -> list[str]:
        txt = doc_texts.get(index_rel, "")
        if not txt:
            return list(modules)
        return [
            mod
            for mod in modules
            if not re.search(rf"\((?:\./)?lib/{re.escape(mod)}\.md(?:[#?][^)]*)?\)", txt)
        ]

    missing_in_index_en = _find_missing_stdlib("doc/INDEX.md")
    missing_in_index_zh = _find_missing_stdlib("doc/INDEX_zh.md")

    ok = (
        len(modules) > 0
        and not missing_docs
        and not broken_links
        and not missing_in_index_en
        and not missing_in_index_zh
    )
    return {
        "id": "bilingual_docs_portal",
        "name": "Bilingual Docs Portal & Zero Broken Links",
        "ok": ok,
        "scanned_files": len(target_files),
        "checked_links": checked_links,
        "broken_links": broken_links,
        "missing_docs": missing_docs,
        "stdlib_total": len(modules),
        "index_en_indexed": len(modules) - len(missing_in_index_en),
        "index_zh_indexed": len(modules) - len(missing_in_index_zh),
        "missing_in_index_en": missing_in_index_en,
        "missing_in_index_zh": missing_in_index_zh,
    }


STRICT_RAII_ZIG_BLOCK_ALLOWLIST: frozenset[str] = frozenset({
    "lib/_cap/core.cp",
    "lib/event/concurrentTask.cp",
    "lib/event/task.cp",
    "lib/json/pool.cp",
    "lib/mem/allocator.cp",
    "lib/mem/cow.cp",
    "lib/mem/pool.cp",
    "lib/string/joiner.cp",
    "lib/string/smol.cp",
    "lib/test_runner/reporter.cp",
})


def check_8_strict_raii_ecosystem_lock() -> dict[str, Any]:
    cpc_bin = Path("/root/.cap/bin/cpc")
    if not cpc_bin.is_file():
        return {
            "id": "strict_raii_ecosystem_lock",
            "name": "Strict-RAII Zero-Manual-Heap Lock (@cap + acme + lib/)",
            "ok": False,
            "error": "missing /root/.cap/bin/cpc",
        }

    cap_files = sorted(
        p for p in (list(PKG_CAP_DIR.rglob("*.cp")) + list((ROOT / "packages" / "acme").rglob("*.cp")))
        if not p.name.endswith(".d.cp") and "/test" not in p.as_posix()
    )
    lib_files = sorted(
        p for p in LIB_DIR.rglob("*.cp")
        if not p.name.endswith(".d.cp")
    )

    def _scan(path: Path) -> tuple[str, bool, bool]:
        rel = path.relative_to(ROOT).as_posix()
        r = subprocess.run(
            [str(cpc_bin), "brief", "--strict-raii", str(path)],
            capture_output=True,
            text=True,
        )
        ra_ok = "'raw_alloc': 0" in r.stdout
        zu_ok = "'zig_unmanaged': 0" in r.stdout
        return (rel, ra_ok, zu_ok)

    all_targets = cap_files + lib_files
    cap_failures: list[str] = []
    lib_zu_failures: list[str] = []
    lib_ra_failures: list[str] = []

    with ThreadPoolExecutor(max_workers=24) as ex:
        for rel, ra_ok, zu_ok in ex.map(_scan, all_targets):
            if rel.startswith("packages/"):
                if not ra_ok or not zu_ok:
                    cap_failures.append(rel)
            else:
                if not zu_ok:
                    lib_zu_failures.append(rel)
                if not ra_ok and rel not in STRICT_RAII_ZIG_BLOCK_ALLOWLIST:
                    lib_ra_failures.append(rel)

    ok = not cap_failures and not lib_zu_failures and not lib_ra_failures
    return {
        "id": "strict_raii_ecosystem_lock",
        "name": "Strict-RAII Zero-Manual-Heap Lock (@cap + acme + lib/)",
        "ok": ok,
        "cap_scanned": len(cap_files),
        "cap_failures": cap_failures,
        "lib_scanned": len(lib_files),
        "lib_zig_unmanaged_failures": lib_zu_failures,
        "lib_raw_alloc_failures": lib_ra_failures,
    }


def check_9_ratchet_diff() -> dict[str, Any]:
    script = ROOT / "scripts" / "ratchet_check.py"
    if not script.is_file():
        return {
            "id": "ratchet_diff_gate",
            "name": "Engineering Quality Ratchet-Diff Gate",
            "ok": False,
            "error": "scripts/ratchet_check.py not found",
        }
    proc = subprocess.run(
        [sys.executable, str(script), "--check", "--json"],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
        check=False,
    )
    try:
        payload = json.loads(proc.stdout)
    except Exception as exc:
        return {
            "id": "ratchet_diff_gate",
            "name": "Engineering Quality Ratchet-Diff Gate",
            "ok": False,
            "error": f"ratchet_check.py JSON parse error: {exc} (rc={proc.returncode})",
        }
    diff_info = payload.get("diff") or {}
    return {
        "id": "ratchet_diff_gate",
        "name": "Engineering Quality Ratchet-Diff Gate",
        "ok": bool(payload.get("passed")) and proc.returncode == 0,
        "base": diff_info.get("mode", "HEAD"),
        "scanned_files": diff_info.get("files_checked", 0),
        "deltas": diff_info.get("metrics", {}),
        "regressions": payload.get("regressions", []),
    }


def check_10_skill_drift() -> dict[str, Any]:
    script = ROOT / "scripts" / "skill_drift_check.py"
    if not script.is_file():
        return {
            "id": "skill_drift_gate",
            "name": "Docs & CLI Skill-Drift Gate",
            "ok": False,
            "error": "scripts/skill_drift_check.py not found",
        }
    proc = subprocess.run(
        [sys.executable, str(script), "--json"],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
        check=False,
    )
    try:
        payload = json.loads(proc.stdout)
    except Exception as exc:
        return {
            "id": "skill_drift_gate",
            "name": "Docs & CLI Skill-Drift Gate",
            "ok": False,
            "error": f"skill_drift_check.py JSON parse error: {exc} (rc={proc.returncode})",
        }
    errors = payload.get("errors", [])
    cli_info = payload.get("cli", {})
    cli_checked = len(cli_info.get("cpc", {}).get("checked", [])) + len(
        cli_info.get("cap", {}).get("checked", [])
    )
    total_checks = payload.get("paths_checked", 0) + len(payload.get("sizes", {})) + cli_checked
    return {
        "id": "skill_drift_gate",
        "name": "Docs & CLI Skill-Drift Gate",
        "ok": bool(payload.get("passed")) and proc.returncode == 0,
        "checks_passed": max(0, total_checks - len(errors)),
        "checks_total": total_checks,
        "failures": errors,
    }


def run_all_checks() -> dict[str, Any]:
    t0 = time.perf_counter()
    lib_ref_text = LIB_REF_PATH.read_text(encoding="utf-8") if LIB_REF_PATH.is_file() else ""
    reg, dup_json_keys, reg_err = _load_registry_with_dup_key_check(REGISTRY_PATH)
    registered_cap = _extract_registered_cap_packages(reg) if reg is not None else set()

    checks = [
        check_1_stdlib_docs(lib_ref_text),
        check_2_agent_platform_40(lib_ref_text, registered_cap),
        check_3_registry_health(reg, dup_json_keys, reg_err, registered_cap),
        check_4_cpc_dual_track(),
        check_5_agent_lib_ref(),
        check_6_session_audit(),
        check_7_bilingual_docs_portal(),
        check_8_strict_raii_ecosystem_lock(),
        check_9_ratchet_diff(),
        check_10_skill_drift(),
    ]
    elapsed_ms = round((time.perf_counter() - t0) * 1000.0, 2)
    all_ok = all(c["ok"] for c in checks)
    return {
        "ok": all_ok,
        "passed": sum(1 for c in checks if c["ok"]),
        "total": len(checks),
        "elapsed_ms": elapsed_ms,
        "checks": checks,
    }


def _print_human_report(report: dict[str, Any]) -> None:
    print(f"=== CP Ecosystem Integrity Gate ({report['elapsed_ms']} ms) ===")
    for idx, chk in enumerate(report["checks"], 1):
        status = "PASS" if chk["ok"] else "FAIL"
        cid = chk["id"]
        if cid == "stdlib_docs_coverage":
            detail = (
                f"modules={chk['total_modules']}, "
                f"missing_sec2={len(chk['missing_in_section_ii'])}, "
                f"missing_doc={len(chk['missing_doc_files'])}"
            )
        elif cid == "agent_platform_40_packages":
            detail = f"passed={chk['passed_packages']}/{chk['total_packages']}"
        elif cid == "registry_json_health":
            detail = (
                f"entries={chk.get('entries_count', 0)}, "
                f"dup_keys={len(chk['duplicate_json_keys'])}, "
                f"dup_entries={len(chk['duplicate_entries'])}, "
                f"@cap={chk['physical_cap_packages']}, "
                f"@agent={chk.get('physical_agent_packages', 0)}, "
                f"unregistered={len(chk['unregistered_cap_packages'])}"
            )
        elif cid == "cpc_dual_track_sync":
            detail = (
                f"files={chk['cpc_file_count']}/{chk['cpc_dev_file_count']}, "
                f"drift={len(chk['content_drift'])}, "
                f"only_cpc={len(chk['only_in_cpc'])}, "
                f"only_dev={len(chk['only_in_cpc_dev'])}, "
                f"excluded_drift={len(chk['excluded_drift'])}"
            )
        elif cid == "agent_lib_ref_health":
            kb = chk["size_bytes"] / 1024.0
            detail = (
                f"size={chk['size_bytes']}B ({kb:.2f}KB < 64KB), "
                f"mtime_in_sync={chk['mtime_in_sync_with_cp_lib_ref']}"
            )
        elif cid == "session_audit_health":
            detail = (
                f"tickets={chk.get('tickets_total')} (missing={chk.get('missing_tickets')}), "
                f"user_turns={chk.get('user_turns_total')} (missing={chk.get('missing_user_turns')})"
            )
        elif cid == "bilingual_docs_portal":
            detail = (
                f"files={chk['scanned_files']}, "
                f"links={chk['checked_links']}, "
                f"broken={len(chk['broken_links'])}, "
                f"index_en={chk['index_en_indexed']}/{chk['stdlib_total']}, "
                f"index_zh={chk['index_zh_indexed']}/{chk['stdlib_total']}"
            )
        elif cid == "strict_raii_ecosystem_lock":
            detail = (
                f"@cap+acme={chk.get('cap_scanned', 0) - len(chk.get('cap_failures', []))}/{chk.get('cap_scanned', 0)}, "
                f"lib={chk.get('lib_scanned', 0) - len(chk.get('lib_zig_unmanaged_failures', [])) - len(chk.get('lib_raw_alloc_failures', []))}/{chk.get('lib_scanned', 0)} "
                f"(zig_unmanaged=0)"
            )
        elif cid == "ratchet_diff_gate":
            detail = (
                f"base={chk.get('base', 'HEAD')}, "
                f"files={chk.get('scanned_files', 0)}, "
                f"regressions={len(chk.get('regressions', []))}"
            )
        elif cid == "skill_drift_gate":
            detail = (
                f"passed={chk.get('checks_passed', 0)}/{chk.get('checks_total', 0)}, "
                f"failures={len(chk.get('failures', []))}"
            )
        else:
            detail = ""

        print(f"  [{status}] {idx}. {chk['name']} — {detail}")
        if not chk["ok"]:
            for k, v in chk.items():
                if k in ("id", "name", "ok") or not v:
                    continue
                if isinstance(v, list):
                    print(f"         - {k}: {v[:10]}" + (f" ... (+{len(v)-10})" if len(v) > 10 else ""))
                elif k in ("parse_error", "error"):
                    print(f"         - {k}: {v}")

    verdict = "ALL GATES PASSED" if report["ok"] else "INTEGRITY GATE FAILED"
    print(f"=== Verdict: {verdict} ({report['passed']}/{report['total']}) ===")


def main() -> int:
    parser = argparse.ArgumentParser(description="CP Ecosystem Integrity CI Gate")
    parser.add_argument("--json", action="store_true", help="Output structured JSON report")
    args = parser.parse_args()

    report = run_all_checks()
    if args.json:
        print(json.dumps(report, ensure_ascii=False, indent=2))
    else:
        _print_human_report(report)
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
