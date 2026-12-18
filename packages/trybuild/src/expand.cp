// packages/trybuild/src/expand.cp — Glob expansion and test case filtering
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/expand.rs)

import { CpVec } from "cap:col";
import { CanonicalPath, StrBuf, strContains } from "./env_path.cp";

/// Expected compilation outcome for a registered UI test case.
pub enum Expected {
    Pass,
    CompileFail,
}

/// Returns the human-readable label ("pass" or "compile-fail").
pub fn expectedLabel(exp: Expected): string {
    match (exp) {
        Expected.Pass => return "pass",
        Expected.CompileFail => return "compile-fail",
    }
}

/// A user-registered test pattern (exact path or glob pattern).
pub struct TestSpec {
    pub path: string;
    pub expected: Expected;

    pub static fn pass(path: string): TestSpec {
        return TestSpec { path: path, expected: Expected.Pass };
    }

    pub static fn compileFail(path: string): TestSpec {
        return TestSpec { path: path, expected: Expected.CompileFail };
    }
}

/// An expanded concrete test case with a unique Cargo binary target name.
pub struct ExpandedTest {
    pub name: string;
    pub path: string;
    pub expected: Expected;
    pub is_from_glob: bool;

    pub static fn new(name: string, path: string, expected: Expected, is_from_glob: bool): ExpandedTest {
        return ExpandedTest {
            name: name,
            path: path,
            expected: expected,
            is_from_glob: is_from_glob,
        };
    }
}

/// Checks whether a pattern string contains glob metacharacters (`*`, `?`, `[`).
pub fn hasGlobMeta(pattern: string): bool {
    let i: usize = 0;
    while (i < pattern.len) {
        let c = pattern[i];
        if (c == 42 || c == 63 || c == 91) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Matches a path string against a glob pattern supporting `*`, `?`, and `**`.
pub fn globMatch(pattern: string, text: string): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && pattern[pi] == 42) {
            // Handle `**` (matches across `/`) and `*` (matches segment or any)
            let is_double = (pi + 1 < pattern.len && pattern[pi + 1] == 42);
            if (is_double) {
                pi += 2;
                if (pi < pattern.len && pattern[pi] == 47) {
                    pi += 1;
                }
            } else {
                pi += 1;
            }
            star_pi = pi;
            star_ti = ti;
        } else if (pi < pattern.len && (pattern[pi] == 63 || pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (sp := star_pi) {
            star_ti += 1;
            ti = star_ti;
            pi = sp;
        } else {
            return false;
        }
    }

    while (pi < pattern.len && (pattern[pi] == 42 || pattern[pi] == 47)) {
        if (pattern[pi] == 42) {
            pi += 1;
        } else {
            break;
        }
    }

    return pi == pattern.len;
}

/// Generates a valid Cargo binary name (`trybuild000`, `trybuild001`, ...) into `out`.
pub fn formatBinNameInto(out: *StrBuf, index: usize) {
    out.clear();
    out.pushStr("trybuild");
    if (index < 10) {
        out.pushStr("00");
    } else if (index < 100) {
        out.pushStr("0");
    }
    out.pushUsize(index);
}

/// Expands a list of `TestSpec` entries against a catalog of available candidate file paths,
/// deduplicating paths and assigning deterministic `trybuildNNN` target names.
pub fn expandTestSpecs(specs: []const TestSpec, candidates: []const string): CpVec<ExpandedTest> {
    let expanded = CpVec<ExpandedTest>.new();
    let seen = CpVec<string>.new();
    defer seen.deinit();

    let si: usize = 0;
    while (si < specs.len) {
        let spec = specs[si];
        if (hasGlobMeta(spec.path)) {
            let ci: usize = 0;
            while (ci < candidates.len) {
                let cand = candidates[ci];
                if (globMatch(spec.path, cand)) {
                    let already = false;
                    let k: usize = 0;
                    while (k < seen.len) {
                        if (seen.data[k] == cand) {
                            already = true;
                            break;
                        }
                        k += 1;
                    }
                    if (!already) {
                        seen.push(cand);
                        let cp = CanonicalPath.new(cand);
                        expanded.push(ExpandedTest.new(cp.fileStem(), cand, spec.expected, true));
                    }
                }
                ci += 1;
            }
        } else {
            let already = false;
            let k: usize = 0;
            while (k < seen.len) {
                if (seen.data[k] == spec.path) {
                    already = true;
                    break;
                }
                k += 1;
            }
            if (!already) {
                seen.push(spec.path);
                let cp = CanonicalPath.new(spec.path);
                expanded.push(ExpandedTest.new(cp.fileStem(), spec.path, spec.expected, false));
            }
        }
        si += 1;
    }

    return expanded;
}

/// Filters expanded tests according to an optional CLI filter substring (e.g. `trybuild=foo.rs`).
pub fn filterExpandedTests(tests: []const ExpandedTest, filter_substr: string): CpVec<ExpandedTest> {
    let out = CpVec<ExpandedTest>.new();
    let i: usize = 0;
    while (i < tests.len) {
        if (filter_substr.len == 0 || strContains(tests[i].path, filter_substr) || strContains(tests[i].name, filter_substr)) {
            out.push(tests[i]);
        }
        i += 1;
    }
    return out;
}
