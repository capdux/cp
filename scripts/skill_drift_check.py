#!/usr/bin/env python3
# Origin: Design absorbed from _ref/blood/compiler/drive/skill_drift_tests.blood (MIT, anomalyco/blood)
"""Skill & Documentation Drift Checker for CP (`GEMINI.md`, `cp_agent_ref.md`, live CLI).

Verifies zero drift between agent guidelines and the live repository/toolchain:
  1. Every concrete backticked repo path referenced in `GEMINI.md` (`doc/...`,
     `scripts/...`, `cp_agent_ref.md`, `cp_agent_lib_ref.md`) exists on disk.
  2. Live `/root/.cap/bin/cpc --help` and `/root/.cap/bin/cap --help` (when present)
     expose all core documented subcommands (`check`, `brief`, `fmt`, `build`, `test`,
     `run`, `slim`).
  3. Size budgets: `GEMINI.md` <= 30 KiB and `cp_agent_lib_ref.md` <= 64 KiB.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Dict, List, Set

REPO_ROOT = Path(__file__).resolve().parent.parent
GEMINI_MD = REPO_ROOT / "GEMINI.md"
AGENT_REF_MD = REPO_ROOT / "cp_agent_ref.md"
AGENT_LIB_REF_MD = REPO_ROOT / "cp_agent_lib_ref.md"

CPC_BIN = Path("/root/.cap/bin/cpc")
CAP_BIN = Path("/root/.cap/bin/cap")

MAX_GEMINI_BYTES = 30 * 1024
MAX_AGENT_LIB_REF_BYTES = 64 * 1024

REQUIRED_CPC_SUBCOMMANDS = ("check", "brief", "fmt", "map", "show", "affected")
REQUIRED_CAP_SUBCOMMANDS = ("build", "test", "run", "slim", "map", "show")

PATH_REF_RE = re.compile(
    r"(?<![A-Za-z0-9_/-])(?:cpc_cp/scripts|doc|scripts)/[A-Za-z0-9_./<>*-]+|(?:/data/dev/cp/)?cp_agent(?:_lib)?_ref\.md"
)


def extract_gemini_paths(text: str) -> List[str]:
    """Extract unique concrete repo paths referenced inside backticks or code blocks."""
    found: Set[str] = set()

    # Inline backticks
    for token in re.findall(r"`([^`\n]+)`", text):
        for match in PATH_REF_RE.findall(token):
            found.add(match)

    # Fenced code blocks
    in_fence = False
    for line in text.splitlines():
        if line.strip().startswith("```"):
            in_fence = not in_fence
            continue
        if in_fence:
            for match in PATH_REF_RE.findall(line):
                found.add(match)

    concrete: List[str] = []
    for raw in sorted(found):
        # Skip template/glob placeholders such as `doc/lib/<mod>.md` or `temp/*.py`
        if any(ch in raw for ch in ("<", ">", "*")):
            continue
        cleaned = raw.rstrip(".,;:")
        if cleaned.startswith("/data/dev/cp/"):
            cleaned = cleaned[len("/data/dev/cp/") :]
        if cleaned:
            concrete.append(cleaned)
    return sorted(set(concrete))


def has_word(text: str, word: str) -> bool:
    return re.search(rf"(?<![A-Za-z0-9_-]){re.escape(word)}(?![A-Za-z0-9_-])", text) is not None


def check_cli_help(
    binary: Path, required_cmds: tuple[str, ...], label: str
) -> Dict[str, object]:
    if not binary.is_file():
        return {
            "binary": str(binary),
            "present": False,
            "missing": [],
            "warning": f"{label} binary not found at {binary}; skipped live --help check",
        }
    proc = subprocess.run(
        [str(binary), "--help"],
        cwd=str(REPO_ROOT),
        capture_output=True,
        text=True,
        check=False,
        timeout=15,
    )
    output = (proc.stdout or "") + "\n" + (proc.stderr or "")
    missing = [cmd for cmd in required_cmds if not has_word(output, cmd)]
    return {
        "binary": str(binary),
        "present": True,
        "exit_code": proc.returncode,
        "checked": list(required_cmds),
        "missing": missing,
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Verify zero drift between GEMINI.md/cp_agent_ref.md and live repo/CLI."
    )
    parser.add_argument(
        "--json",
        action="store_true",
        dest="as_json",
        help="Emit machine-readable JSON output.",
    )
    args = parser.parse_args()

    errors: List[str] = []
    warnings: List[str] = []

    # 1. Required docs & size budgets
    size_checks: Dict[str, Dict[str, object]] = {}
    for name, path, limit in (
        ("GEMINI.md", GEMINI_MD, MAX_GEMINI_BYTES),
        ("cp_agent_lib_ref.md", AGENT_LIB_REF_MD, MAX_AGENT_LIB_REF_BYTES),
    ):
        if not path.is_file():
            errors.append(f"missing required doc: {name}")
            size_checks[name] = {"exists": False, "bytes": 0, "limit": limit, "ok": False}
        else:
            sz = path.stat().st_size
            ok = sz <= limit
            if not ok:
                errors.append(f"{name} exceeds budget: {sz} bytes > {limit} bytes")
            size_checks[name] = {"exists": True, "bytes": sz, "limit": limit, "ok": ok}

    if not AGENT_REF_MD.is_file():
        errors.append("missing required doc: cp_agent_ref.md")

    # 2. Backticked repo paths in GEMINI.md
    referenced_paths: List[str] = []
    missing_paths: List[str] = []
    if GEMINI_MD.is_file():
        referenced_paths = extract_gemini_paths(GEMINI_MD.read_text(encoding="utf-8"))
        for rel in referenced_paths:
            target = REPO_ROOT / rel
            if not target.exists():
                missing_paths.append(rel)
                errors.append(f"broken path referenced in GEMINI.md: {rel}")

    # 3. Live cpc --help and cap --help subcommands
    cpc_check = check_cli_help(CPC_BIN, REQUIRED_CPC_SUBCOMMANDS, "cpc")
    cap_check = check_cli_help(CAP_BIN, REQUIRED_CAP_SUBCOMMANDS, "cap")

    for label, chk in (("cpc", cpc_check), ("cap", cap_check)):
        if not chk["present"]:
            warnings.append(str(chk.get("warning", "")))
        else:
            missing_cmds = chk["missing"]
            if missing_cmds:
                errors.append(
                    f"{label} --help missing documented subcommand(s): {', '.join(missing_cmds)}"
                )

    passed = len(errors) == 0
    payload = {
        "passed": passed,
        "sizes": size_checks,
        "paths_checked": len(referenced_paths),
        "missing_paths": missing_paths,
        "cli": {"cpc": cpc_check, "cap": cap_check},
        "warnings": warnings,
        "errors": errors,
    }

    if args.as_json:
        print(json.dumps(payload, indent=2))
    else:
        status = "PASS" if passed else "FAIL"
        g_sz = size_checks["GEMINI.md"]["bytes"]
        l_sz = size_checks["cp_agent_lib_ref.md"]["bytes"]
        print(
            f"[skill_drift_check] {status} | paths={len(referenced_paths)} "
            f"| GEMINI.md={g_sz}B/{MAX_GEMINI_BYTES}B "
            f"| cp_agent_lib_ref.md={l_sz}B/{MAX_AGENT_LIB_REF_BYTES}B"
        )
        for w in warnings:
            print(f"  WARN: {w}", file=sys.stderr)
        for e in errors:
            print(f"  DRIFT: {e}", file=sys.stderr)

    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
