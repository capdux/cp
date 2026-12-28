#!/usr/bin/env python3
# Origin: Design absorbed from _ref/blood/AGENTS.md ratchet-diff (MIT, anomalyco/blood)
"""CI Ratchet-Diff Checker for Safe CP (`lib/` and `packages/`).

Counts forbidden/legacy patterns ONLY in added vs removed lines of modified `.cp`
files under `lib/` and `packages/` (excluding `_*.cp` FFI wrappers for `anyopaque`
and `unsafe`), enforcing the ratchet rule: net delta must be <= 0 on every metric.
Optionally validates total repository counts against `scripts/ratchet_baseline.json`
when present.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path
from typing import Dict, List, Tuple

REPO_ROOT = Path(__file__).resolve().parent.parent
BASELINE_PATH = REPO_ROOT / "scripts" / "ratchet_baseline.json"
SCOPED_PREFIXES = ("lib/", "packages/")

# Tracked legacy/forbidden patterns on non-comment code text
PATTERNS: Dict[str, re.Pattern[str]] = {
    "zig_block": re.compile(r"\bzig\s*\{"),
    "anyopaque": re.compile(r"\banyopaque\b"),
    "std_array_list_unmanaged": re.compile(r"\bstd\.ArrayListUnmanaged\b"),
    "std_hash_map_unmanaged": re.compile(r"\bstd\.(?:Auto|String)?HashMapUnmanaged\b"),
    "var_decl": re.compile(r"^\s*(?:pub\s+|priv\s+|threadlocal\s+)?var\s+[A-Za-z_]"),
}

FFI_EXEMPT_METRICS = {"anyopaque", "unsafe"}


def run_git(args: List[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", *args],
        cwd=str(REPO_ROOT),
        capture_output=True,
        text=True,
        check=False,
    )


def strip_line_comment(line: str) -> str:
    """Remove `// ...` trailing comments while respecting double/single quotes."""
    in_quote: str | None = None
    escaped = False
    i = 0
    n = len(line)
    while i < n:
        ch = line[i]
        if escaped:
            escaped = False
            i += 1
            continue
        if in_quote is not None:
            if ch == "\\":
                escaped = True
            elif ch == in_quote:
                in_quote = None
            i += 1
            continue
        if ch in ('"', "'", "`"):
            in_quote = ch
            i += 1
            continue
        if ch == "/" and i + 1 < n and line[i + 1] == "/":
            return line[:i]
        i += 1
    return line


def is_scoped_cp(rel_path: str) -> bool:
    norm = rel_path.replace("\\", "/")
    if norm.startswith("a/") or norm.startswith("b/"):
        norm = norm[2:]
    return norm.endswith(".cp") and norm.startswith(SCOPED_PREFIXES)


def is_ffi_wrapper(rel_path: str) -> bool:
    return Path(rel_path).name.startswith("_")


def count_line_metrics(rel_path: str, line: str) -> Dict[str, int]:
    code = strip_line_comment(line)
    if not code.strip():
        return {}
    ffi = is_ffi_wrapper(rel_path)
    hits: Dict[str, int] = {}
    for metric, pat in PATTERNS.items():
        if ffi and metric in FFI_EXEMPT_METRICS:
            continue
        n = len(pat.findall(code))
        if n > 0:
            hits[metric] = n
    return hits


def parse_unified_diff(diff_text: str) -> Tuple[Dict[str, int], Dict[str, int], List[str]]:
    added = {k: 0 for k in PATTERNS}
    removed = {k: 0 for k in PATTERNS}
    touched_files: List[str] = []
    seen_files = set()
    cur_file: str | None = None

    for raw in diff_text.splitlines():
        if raw.startswith("+++ "):
            target = raw[4:].strip()
            if target == "/dev/null":
                cur_file = None
            else:
                if target.startswith("b/"):
                    target = target[2:]
                cur_file = target if is_scoped_cp(target) else None
                if cur_file and cur_file not in seen_files:
                    seen_files.add(cur_file)
                    touched_files.append(cur_file)
            continue
        if raw.startswith("--- ") or raw.startswith("diff --git") or raw.startswith("@@"):
            continue
        if not cur_file:
            continue
        if raw.startswith("+"):
            for k, v in count_line_metrics(cur_file, raw[1:]).items():
                added[k] += v
        elif raw.startswith("-"):
            for k, v in count_line_metrics(cur_file, raw[1:]).items():
                removed[k] += v

    return added, removed, touched_files


def list_untracked_scoped_cp() -> List[str]:
    proc = run_git(["ls-files", "--others", "--exclude-standard", "--", "lib/", "packages/"])
    if proc.returncode != 0:
        return []
    return [line.strip() for line in proc.stdout.splitlines() if is_scoped_cp(line.strip())]


def has_dirty_scoped_tree() -> bool:
    proc = run_git(["status", "--porcelain", "--", "lib/", "packages/"])
    if proc.returncode != 0:
        return False
    for line in proc.stdout.splitlines():
        if len(line) >= 4:
            path_part = line[3:].strip()
            if " -> " in path_part:
                path_part = path_part.split(" -> ", 1)[1].strip()
            if is_scoped_cp(path_part):
                return True
    return False


def collect_diff_ratchet(base_ref: str | None) -> Dict[str, object]:
    include_untracked = False
    if base_ref:
        mode = f"git diff {base_ref}"
        diff_args = ["diff", "--unified=0", base_ref, "--", "lib/", "packages/"]
        include_untracked = ".." not in base_ref
    elif has_dirty_scoped_tree():
        mode = "working-tree vs HEAD"
        diff_args = ["diff", "--unified=0", "HEAD", "--", "lib/", "packages/"]
        include_untracked = True
    else:
        has_parent = run_git(["rev-parse", "--verify", "HEAD~1"]).returncode == 0
        if has_parent:
            mode = "HEAD~1..HEAD"
            diff_args = ["diff", "--unified=0", "HEAD~1..HEAD", "--", "lib/", "packages/"]
        else:
            mode = "empty (single commit)"
            diff_args = []

    diff_text = ""
    if diff_args:
        proc = run_git(diff_args)
        if proc.returncode != 0:
            raise RuntimeError(f"git {' '.join(diff_args)} failed: {proc.stderr.strip()}")
        diff_text = proc.stdout

    added, removed, touched = parse_unified_diff(diff_text)

    if include_untracked:
        for rel_path in list_untracked_scoped_cp():
            full = REPO_ROOT / rel_path
            if not full.is_file():
                continue
            touched.append(rel_path)
            try:
                content = full.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            for line in content.splitlines():
                for k, v in count_line_metrics(rel_path, line).items():
                    added[k] += v

    metrics: Dict[str, Dict[str, int]] = {}
    regressions: List[str] = []
    for k in PATTERNS:
        net = added[k] - removed[k]
        metrics[k] = {"added": added[k], "removed": removed[k], "net": net}
        if net > 0:
            regressions.append(f"{k}: +{added[k]} / -{removed[k]} (net +{net})")

    return {
        "mode": mode,
        "files_checked": len(touched),
        "metrics": metrics,
        "regressions": regressions,
    }


def check_baseline_file() -> Dict[str, object] | None:
    if not BASELINE_PATH.is_file():
        return None
    data = json.loads(BASELINE_PATH.read_text(encoding="utf-8"))
    limits = data.get("metrics", data)
    totals = {k: 0 for k in PATTERNS}
    for prefix in ("lib", "packages"):
        root = REPO_ROOT / prefix
        if not root.is_dir():
            continue
        for path in root.rglob("*.cp"):
            rel = path.relative_to(REPO_ROOT).as_posix()
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            for line in text.splitlines():
                for k, v in count_line_metrics(rel, line).items():
                    totals[k] += v

    violations: List[str] = []
    for k, cur in totals.items():
        if k in limits and isinstance(limits[k], (int, float)) and cur > limits[k]:
            violations.append(f"baseline {k}: current {cur} > limit {limits[k]}")

    return {
        "baseline_path": str(BASELINE_PATH.relative_to(REPO_ROOT)),
        "totals": totals,
        "limits": {k: limits[k] for k in PATTERNS if k in limits},
        "violations": violations,
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="CI Ratchet-Diff checker for Safe CP under lib/ and packages/."
    )
    parser.add_argument(
        "--base",
        default=None,
        help="Git ref or range to diff against (default: dirty tree vs HEAD, else HEAD~1..HEAD).",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="Enable CI enforcement mode (exits 1 on any positive net delta).",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        dest="as_json",
        help="Emit machine-readable JSON output.",
    )
    args = parser.parse_args()

    try:
        diff_res = collect_diff_ratchet(args.base)
        baseline_res = check_baseline_file()
    except Exception as exc:
        if args.as_json:
            print(json.dumps({"passed": False, "error": str(exc)}, indent=2))
        else:
            print(f"[ratchet_check] ERROR: {exc}", file=sys.stderr)
        return 1

    regressions: List[str] = list(diff_res["regressions"])  # type: ignore[arg-type]
    if baseline_res is not None:
        regressions.extend(baseline_res["violations"])  # type: ignore[arg-type]

    passed = len(regressions) == 0
    payload = {
        "passed": passed,
        "diff": diff_res,
        "baseline": baseline_res,
        "regressions": regressions,
    }

    if args.as_json:
        print(json.dumps(payload, indent=2))
    else:
        status = "PASS" if passed else "FAIL"
        print(
            f"[ratchet_check] {status} | mode={diff_res['mode']} | "
            f"files={diff_res['files_checked']}"
        )
        metrics_map: Dict[str, Dict[str, int]] = diff_res["metrics"]  # type: ignore[assignment]
        summary = ", ".join(
            f"{k}={v['net']:+d} (+{v['added']}/-{v['removed']})"
            for k, v in metrics_map.items()
        )
        print(f"  metrics: {summary}")
        if regressions:
            for reg in regressions:
                print(f"  REGRESSION: {reg}", file=sys.stderr)

    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
