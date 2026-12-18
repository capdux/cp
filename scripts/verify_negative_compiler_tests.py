#!/usr/bin/env python3
"""
Negative Compiler Diagnostics Regression Gate (`scripts/verify_negative_compiler_tests.py`)

Fast, read-only, concurrent regression gate that discovers all negative
compile-time tests in `cap/test/` and verifies them against Release `cpc`:

  1. Non-zero exit code enforcement (`rc > 0`): prevents silent regressions in
     ownership, borrow-checking, lifetime, decorator/meta, unsafe, or syntax gates.
  2. Zero-crash enforcement: rejects Rust `panicked at`, `SIGSEGV`, `SIGABRT`,
     `stack backtrace`, or signal termination (`rc < 0`).
  3. AI-First diagnostic audit: tracks `error[E####]` code distribution,
     `= help:` / `= suggestion:` coverage, and flags codegen `DEBUG PANIC:`
     fallbacks that bypass `cpc check`.

Does NOT invoke `cap test -m` and redirects stdout to DEVNULL (zero workspace
pollution, safe to run concurrently with other test suites).

Usage:
  python3 scripts/verify_negative_compiler_tests.py
  python3 scripts/verify_negative_compiler_tests.py --json
  python3 scripts/verify_negative_compiler_tests.py --mode both
"""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import re
import subprocess
import sys
import time
from collections import Counter
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
CAP_TEST_DIR = ROOT / "cap" / "test"
DEFAULT_CPC_BIN = Path("/root/.cap/bin/cpc")

# Explicitly known negative compile-time tests whose filenames do not contain `_fail`
EXPLICIT_NEGATIVE_TESTS: frozenset[str] = frozenset(
    {
        "test_move.cp",
        "test_undefined.cp",
        "test_json_error.cp",
    }
)

# Header comment markers (within first 25 lines) that unambiguously declare a
# compile-time negative test file
NEGATIVE_HEADER_RE = re.compile(
    r"//\s*(?:This should fail to compile|Negative test:|反向测试[：:]|负向测试[：:])",
    re.IGNORECASE,
)

ERROR_CODE_RE = re.compile(r"error\[(E\d+)\]")
GENERIC_ERROR_RE = re.compile(r"(?:^|\n)error:")
CRASH_RE = re.compile(
    r"panicked at|SIGSEGV|SIGABRT|stack backtrace|fatal runtime error|segmentation fault",
    re.IGNORECASE,
)
DEBUG_PANIC_RE = re.compile(r"DEBUG PANIC:")
HELP_RE = re.compile(r"(?:^|\n)\s*(?:=\s*)?help:", re.IGNORECASE)
SUGGESTION_RE = re.compile(r"(?:^|\n)\s*(?:=\s*)?suggestion:", re.IGNORECASE)

# Known root-cause hints for negative fixtures currently exiting 0
KNOWN_EXIT0_HINTS: dict[str, tuple[str, str]] = {
    "test_for_paren_fail.cp": (
        "fixture_auto_fixed",
        "Fixture mutated in commit 0884b35d0 (`for item of list` -> `for (item of list)`), making it valid CP.",
    ),
    "test_json_diag_fail.cp": (
        "fixture_auto_fixed",
        "Fixture mutated in commit 0884b35d0 (`if true` -> `if (true)`), making it valid CP.",
    ),
    "test_json_error.cp": (
        "fixture_auto_fixed",
        "Fixture mutated in commit 0884b35d0 (`if true` -> `if (true)`), making it valid CP.",
    ),
    "test_let_mut_fail.cp": (
        "fixture_auto_fixed",
        "Fixture mutated in commit 0884b35d0 (`let mut count = 0;` -> `let count = 0;`), making it valid CP.",
    ),
    "test_pipe_capture_fail.cp": (
        "fixture_auto_fixed",
        "Fixture mutated in commit 0884b35d0 (`if (opt) |*val|` -> `if (*val := opt)`), making it valid CP.",
    ),
    "test_trait_class_fail_readonly_mutate.cp": (
        "fixture_auto_fixed",
        "Fixture mutated in commit 0884b35d0 (`fn badMutate()` -> `fn badMutate(*_)`), granting mutable receiver.",
    ),
    "test_trait_class_fail_use_after_move_self.cp": (
        "fixture_auto_fixed",
        "Fixture mutated in commit 0884b35d0 (`fn close(move _)` -> `fn close(*_, move _)`), masking move-self check.",
    ),
    "test_error_fail_incompatible_from.cp": (
        "compiler_check_gap",
        "Missing compile-time check: `?` converts `DbErr` -> `AppErr` without a `from DbErr` declaration.",
    ),
    "test_error_fail_non_exhaustive_switch.cp": (
        "compiler_check_gap",
        "Missing compile-time check: `switch` over `string? ! FileErr` omits `Err(FileErr.ReadEOF)` and `null` without `*`.",
    ),
    "test_lifetime_fail_nll.cp": (
        "compiler_check_gap",
        "Missing compile-time NLL borrow check: `let b = a` moves `a` while read borrow `r = &a` is still live.",
    ),
    "test_mut_borrow_fail_conflict.cp": (
        "compiler_check_gap",
        "Missing compile-time borrow-conflict check: `m.set(...)` mutates `m` while read borrow `r = &m` is active.",
    ),
    "test_mut_borrow_fail_readonly.cp": (
        "compiler_check_gap",
        "Missing compile-time readonly-borrow check: `r.push(30)` mutates container through read-only borrow `r = &v`.",
    ),
    "test_parallel_fail_mutate_capture.cp": (
        "compiler_check_gap",
        "Missing compile-time `@parallel` capture check: async closure mutates outer local `count = 20`.",
    ),
    "test_undefined.cp": (
        "compiler_check_gap",
        "Missing compile-time definite-initialization check: `let x: i32 = undefined;` is read before guaranteed init.",
    ),
}


def discover_negative_tests(test_dir: Path) -> list[Path]:
    """Auto-discover all negative compile-time test files under `cap/test/`."""
    discovered: list[Path] = []
    if not test_dir.is_dir():
        return discovered

    for path in sorted(test_dir.glob("*.cp")):
        name = path.name
        if name.endswith("_pass.cp"):
            continue
        if "_fail" in name or name in EXPLICIT_NEGATIVE_TESTS:
            discovered.append(path)
            continue

        # Inspect file header for explicit negative-test declarations while
        # excluding standard positive `cap:test` runtime suites.
        try:
            head_lines = path.read_text(encoding="utf-8", errors="ignore").splitlines()[:25]
        except OSError:
            continue
        head = "\n".join(head_lines)
        if 'from "cap:test"' in head or "from 'cap:test'" in head:
            continue
        if NEGATIVE_HEADER_RE.search(head):
            discovered.append(path)

    return discovered


def _run_cpc(cpc_bin: Path, mode: str, path: Path, timeout_s: float) -> dict[str, Any]:
    if mode == "lib":
        cmd = [str(cpc_bin), "--lib", str(path)]
    elif mode == "check":
        cmd = [str(cpc_bin), "check", str(path)]
    else:
        raise ValueError(f"Unsupported mode: {mode}")

    t0 = time.perf_counter()
    try:
        proc = subprocess.run(
            cmd,
            stdout=subprocess.DEVNULL if mode == "lib" else subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            timeout=timeout_s,
        )
        elapsed_ms = round((time.perf_counter() - t0) * 1000.0, 2)
        stderr = proc.stderr or ""
        if mode == "check" and not stderr and proc.stdout:
            stderr = proc.stdout
        rc = proc.returncode
        timed_out = False
    except subprocess.TimeoutExpired:
        elapsed_ms = round((time.perf_counter() - t0) * 1000.0, 2)
        stderr = f"TIMEOUT after {timeout_s}s"
        rc = -999
        timed_out = True

    error_codes = sorted(set(ERROR_CODE_RE.findall(stderr)))
    has_generic_error = bool(GENERIC_ERROR_RE.search(stderr))
    crashed = timed_out or rc < 0 or bool(CRASH_RE.search(stderr))
    has_debug_panic = bool(DEBUG_PANIC_RE.search(stderr))
    has_help = bool(HELP_RE.search(stderr))
    has_suggestion = bool(SUGGESTION_RE.search(stderr))

    first_diag_line = ""
    for line in stderr.splitlines():
        s = line.strip()
        if s and not s.startswith("DEBUG PANIC:"):
            first_diag_line = s
            break
    if not first_diag_line and stderr.strip():
        first_diag_line = stderr.strip().splitlines()[0]

    passed = (rc > 0) and (not crashed)

    result: dict[str, Any] = {
        "file": path.name,
        "path": str(path),
        "mode": mode,
        "returncode": rc,
        "passed": passed,
        "crashed": crashed,
        "timed_out": timed_out,
        "has_debug_panic": has_debug_panic,
        "error_codes": error_codes,
        "has_generic_error": has_generic_error,
        "has_help": has_help,
        "has_suggestion": has_suggestion,
        "first_diagnostic": first_diag_line,
        "elapsed_ms": elapsed_ms,
    }

    if rc == 0:
        cat, reason = KNOWN_EXIT0_HINTS.get(
            path.name,
            ("unexpected_exit_0", "Compiler accepted negative test with exit code 0."),
        )
        result["exit0_category"] = cat
        result["exit0_root_cause"] = reason

    return result


def run_audit(
    cpc_bin: Path,
    test_dir: Path,
    mode: str = "lib",
    workers: int | None = None,
    timeout_s: float = 15.0,
    strict_debug_panic: bool = False,
) -> dict[str, Any]:
    t_start = time.perf_counter()
    files = discover_negative_tests(test_dir)
    max_workers = workers or min(32, max(4, (os.cpu_count() or 8)))

    primary_mode = "lib" if mode in ("lib", "both") else "check"
    with concurrent.futures.ThreadPoolExecutor(max_workers=max_workers) as pool:
        primary_results = list(
            pool.map(lambda p: _run_cpc(cpc_bin, primary_mode, p, timeout_s), files)
        )

    check_comparison: list[dict[str, Any]] = []
    if mode == "both":
        with concurrent.futures.ThreadPoolExecutor(max_workers=max_workers) as pool:
            check_results = list(
                pool.map(lambda p: _run_cpc(cpc_bin, "check", p, timeout_s), files)
            )
        check_by_file = {r["file"]: r for r in check_results}
        for lib_r in primary_results:
            chk_r = check_by_file[lib_r["file"]]
            if lib_r["returncode"] != chk_r["returncode"]:
                check_comparison.append(
                    {
                        "file": lib_r["file"],
                        "lib_rc": lib_r["returncode"],
                        "check_rc": chk_r["returncode"],
                        "lib_codes": lib_r["error_codes"],
                        "has_debug_panic": lib_r["has_debug_panic"],
                    }
                )

    total = len(primary_results)
    passed_list = [r for r in primary_results if r["passed"]]
    unexpected_pass = [r for r in primary_results if r["returncode"] == 0]
    crashes = [r for r in primary_results if r["crashed"]]
    debug_panic_warnings = [r for r in primary_results if r["has_debug_panic"]]

    code_counter: Counter[str] = Counter()
    for r in passed_list:
        if r["error_codes"]:
            for c in r["error_codes"]:
                code_counter[c] += 1
        elif r["has_generic_error"]:
            code_counter["error:"] += 1
        else:
            code_counter["<unclassified>"] += 1

    help_count = sum(1 for r in passed_list if r["has_help"])
    suggestion_count = sum(1 for r in passed_list if r["has_suggestion"])
    clean_passed = len(passed_list)

    exit0_by_cat: Counter[str] = Counter(
        r.get("exit0_category", "unexpected_exit_0") for r in unexpected_pass
    )

    gate_ok = (len(unexpected_pass) == 0) and (len(crashes) == 0)
    if strict_debug_panic and debug_panic_warnings:
        gate_ok = False

    elapsed_ms = round((time.perf_counter() - t_start) * 1000.0, 2)

    return {
        "status": "PASS" if gate_ok else "FAIL",
        "cpc_bin": str(cpc_bin),
        "test_dir": str(test_dir),
        "mode": mode,
        "elapsed_ms": elapsed_ms,
        "summary": {
            "total": total,
            "rejected_cleanly": clean_passed,
            "pass_rate_pct": round((clean_passed / total * 100.0), 2) if total else 100.0,
            "unexpected_exit_0": len(unexpected_pass),
            "unexpected_exit_0_by_category": dict(sorted(exit0_by_cat.items())),
            "crashes_or_panics": len(crashes),
            "debug_panic_warnings": len(debug_panic_warnings),
        },
        "diagnostic_quality": {
            "error_code_distribution": dict(
                sorted(code_counter.items(), key=lambda kv: (-kv[1], kv[0]))
            ),
            "with_help": help_count,
            "with_help_pct": round((help_count / clean_passed * 100.0), 2) if clean_passed else 0.0,
            "with_suggestion": suggestion_count,
            "with_suggestion_pct": round((suggestion_count / clean_passed * 100.0), 2)
            if clean_passed
            else 0.0,
        },
        "unexpected_pass": [
            {
                "file": r["file"],
                "category": r.get("exit0_category", "unexpected_exit_0"),
                "root_cause": r.get("exit0_root_cause", ""),
            }
            for r in unexpected_pass
        ],
        "crashes": [
            {
                "file": r["file"],
                "returncode": r["returncode"],
                "first_diagnostic": r["first_diagnostic"],
            }
            for r in crashes
        ],
        "debug_panic_warnings": [
            {
                "file": r["file"],
                "error_codes": r["error_codes"],
                "first_diagnostic": r["first_diagnostic"],
            }
            for r in debug_panic_warnings
        ],
        "lib_vs_check_divergence": check_comparison,
        "results": primary_results,
    }


def print_human_report(report: dict[str, Any]) -> None:
    s = report["summary"]
    dq = report["diagnostic_quality"]
    print("=" * 72)
    print(f"Negative Compiler Tests Regression Audit [{report['status']}]")
    print("=" * 72)
    print(f"CPC Binary       : {report['cpc_bin']} (mode={report['mode']})")
    print(f"Test Directory   : {report['test_dir']}")
    print(f"Elapsed          : {report['elapsed_ms']:.2f} ms")
    print(
        f"Summary          : {s['rejected_cleanly']}/{s['total']} rejected cleanly "
        f"({s['pass_rate_pct']:.2f}%) | unexpected exit 0: {s['unexpected_exit_0']} "
        f"| crashes/panics: {s['crashes_or_panics']}"
    )
    print(
        f"AI-First Quality : help={dq['with_help']}/{s['rejected_cleanly']} "
        f"({dq['with_help_pct']:.1f}%) | suggestion={dq['with_suggestion']}/"
        f"{s['rejected_cleanly']} ({dq['with_suggestion_pct']:.1f}%)"
    )

    print("\nError Code Distribution:")
    for code, count in dq["error_code_distribution"].items():
        print(f"  {code:<16s} : {count}")

    if report["crashes"]:
        print("\n[CRITICAL] Crashes / Rust Panics:")
        for item in report["crashes"]:
            print(f"  - {item['file']} (rc={item['returncode']}): {item['first_diagnostic']}")

    if report["unexpected_pass"]:
        print(f"\n[FAIL] Unexpected Exit 0 ({len(report['unexpected_pass'])} files):")
        for item in report["unexpected_pass"]:
            print(f"  - {item['file']} [{item['category']}]")
            if item["root_cause"]:
                print(f"      -> {item['root_cause']}")

    if report["debug_panic_warnings"]:
        print(
            f"\n[WARN] Codegen `DEBUG PANIC:` Fallback ({len(report['debug_panic_warnings'])} files, "
            "rejected in `--lib` but bypassed in `cpc check`):"
        )
        for item in report["debug_panic_warnings"]:
            codes = ",".join(item["error_codes"])
            print(f"  - {item['file']} [{codes}]: {item['first_diagnostic']}")

    if report["lib_vs_check_divergence"]:
        print(f"\n[INFO] `cpc --lib` vs `cpc check` Divergence ({len(report['lib_vs_check_divergence'])} files):")
        for item in report["lib_vs_check_divergence"]:
            print(
                f"  - {item['file']}: lib_rc={item['lib_rc']} vs check_rc={item['check_rc']} "
                f"(codes={item['lib_codes']}, debug_panic={item['has_debug_panic']})"
            )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Verify all negative compile-time tests in cap/test/ against Release cpc."
    )
    parser.add_argument(
        "--cpc",
        type=Path,
        default=DEFAULT_CPC_BIN,
        help=f"Path to cpc binary (default: {DEFAULT_CPC_BIN})",
    )
    parser.add_argument(
        "--test-dir",
        type=Path,
        default=CAP_TEST_DIR,
        help=f"Directory containing .cp tests (default: {CAP_TEST_DIR})",
    )
    parser.add_argument(
        "--mode",
        choices=("lib", "check", "both"),
        default="lib",
        help="Verification mode: `lib` (`cpc --lib`), `check` (`cpc check`), or `both` (default: lib)",
    )
    parser.add_argument(
        "--workers",
        type=int,
        default=None,
        help="Max concurrent cpc worker threads",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=15.0,
        help="Per-file timeout in seconds (default: 15.0)",
    )
    parser.add_argument(
        "--strict-debug-panic",
        action="store_true",
        help="Treat codegen `DEBUG PANIC:` fallback as a gate failure",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Emit machine-readable JSON report to stdout",
    )
    args = parser.parse_args(argv)

    if not args.cpc.is_file():
        err = {"status": "ERROR", "error": f"cpc binary not found: {args.cpc}"}
        if args.json:
            print(json.dumps(err, ensure_ascii=False, indent=2))
        else:
            print(f"ERROR: {err['error']}", file=sys.stderr)
        return 2

    report = run_audit(
        cpc_bin=args.cpc,
        test_dir=args.test_dir,
        mode=args.mode,
        workers=args.workers,
        timeout_s=args.timeout,
        strict_debug_panic=args.strict_debug_panic,
    )

    if args.json:
        print(json.dumps(report, ensure_ascii=False, indent=2))
    else:
        print_human_report(report)

    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
