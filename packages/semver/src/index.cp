// Source: crates.io/semver (https://github.com/dtolnay/semver)
/// `@cap/semver` — Unified Zero-Heap SemVer 2.0.0 Engine (1:1 parity with Rust `semver` v1.0.27 + npm `semver`).
///
/// A parser and evaluator for Cargo's flavor of Semantic Versioning as well as
/// npm `node-semver` ranges.
///
/// Semantic Versioning (see <https://semver.org>) is a guideline for how
/// version numbers are assigned and incremented. It is widely followed within
/// the Cargo/crates.io ecosystem for Rust and the npm ecosystem for JS/TS.
///
/// # Provided APIs
///
/// - **Core Version Types**: [`SemVer`] / [`Version`], [`Prerelease`], [`BuildMetadata`]
/// - **Requirement & Comparator Engine**: [`VersionReq`], [`Comparator`], [`ComparatorList`], [`Op`]
/// - **Structured Diagnostics**: [`Error`], [`ErrorKind`], [`Position`]
/// - **Traits**: [`SemverDisplay`], [`SemverOrd`], [`SemverMatcher`]
/// - **npm `semver` Compatibility**: `satisfies`, `valid`, `compare`, `gt`, `gte`, `lt`, `lte`,
///   `eq`, `neq`, `major`, `minor`, `patch`, `clean`, `inc`, `maxSatisfying`, `minSatisfying`
/// - **Feature Gates**: `@cfg(feature = "std")` and `@cfg(feature = "serde")`

const FEATURE_STD: bool = true;
const FEATURE_SERDE: bool = true;

/// Indicates whether the `std` feature gate is enabled (mirroring `semver` `feature = "std"`).
@cfg(feature = "std")
pub const SEMVER_STD_ENABLED: bool = true;

/// Indicates `no_std` compilation mode when `std` feature is disabled.
@cfg(not(feature = "std"))
pub const SEMVER_NO_STD: bool = true;

/// Indicates whether `serde` string serialization helpers are enabled.
@cfg(feature = "serde")
pub const SEMVER_SERDE_ENABLED: bool = true;

/// Maximum number of comparators permitted in a single `VersionReq` (mirrors `parse.rs:393`).
pub const MAX_COMPARATORS: usize = 32;

import { isSpace, isDigit, isAlnum, trim, strEq } from "cap:ascii";
import { writeU64, writeStr } from "cap:fmt";
import { findByteInBytes, bytesEq } from "cap:bin";

fn svrIsIdentChar(c: u8): bool {
    return isAlnum(c) || c == 45;
}

fn svrIsWildcardStr(s: string): bool {
    return s.len == 1 && (s[0] == 42 || s[0] == 120 || s[0] == 88); // '*' | 'x' | 'X'
}

fn svrParseU32Strict(s: string): u32? {
    if (s.len == 0 || s.len > 9) {
        return null;
    }
    if (s.len > 1 && s[0] == 48) {
        return null; // Disallow leading zeros (SemVer 2.0.0)
    }
    let val: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isDigit(s[i])) {
            return null;
        }
        val = val * 10 + ((s[i] - 48) as u32);
    }
    return val;
}

fn svrIsAllDigits(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isDigit(s[i])) {
            return false;
        }
    }
    return true;
}

fn svrValidatePre(s: string): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i <= s.len) {
        const start = i;
        while (i < s.len && s[i] != 46) {
            if (!svrIsIdentChar(s[i])) {
                return false;
            }
            i += 1;
        }
        const seg = s[start..i];
        if (seg.len == 0) {
            return false;
        }
        if (svrIsAllDigits(seg) && seg.len > 1 && seg[0] == 48) {
            return false; // Numeric pre-release identifier cannot have leading zero
        }
        if (i >= s.len) {
            break;
        }
        i += 1;
    }
    return true;
}

fn svrValidateBuild(s: string): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i <= s.len) {
        const start = i;
        while (i < s.len && s[i] != 46) {
            if (!svrIsIdentChar(s[i])) {
                return false;
            }
            i += 1;
        }
        if (i == start) {
            return false;
        }
        if (i >= s.len) {
            break;
        }
        i += 1;
    }
    return true;
}

fn svrWriteByte(out: []u8, pos: usize, b: u8): usize {
    if (pos < out.len) {
        out[pos] = b;
        return pos + 1;
    }
    return pos;
}

/// **SemVer version** as defined by <https://semver.org>.
///
/// Shared by both npm `SemVer` and Rust `semver::Version` (zero-cost alias).
///
/// # Syntax
///
/// - Major, minor, and patch numbers are base-10 non-negative integers without
///   leading zeros (e.g., `1.0.119`; `1.01.00` is invalid).
/// - Optional pre-release identifier after `-` (see [`Prerelease`]).
/// - Optional build metadata after `+` (see [`BuildMetadata`]).
///
/// # Total Ordering
///
/// - Major, minor, and patch are compared numerically left to right.
/// - A pre-release version has lower precedence than a normal release with the
///   same `major.minor.patch` (`1.0.0-alpha.1 < 1.0.0`).
/// - Pre-release dot-separated identifiers: all-digit segments compare numerically,
///   alphanumeric/hyphen segments compare in ASCII sort order, and numeric segments
///   always have lower precedence than non-numeric segments.
/// - Precedence comparison (`cmpPrecedence` / `compareSemver`) ignores build metadata,
///   while total ordering (`cmpTotal`) also compares build metadata.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SemVer {
    /// Major version number.
    major: u32,
    /// Minor version number.
    minor: u32,
    /// Patch version number.
    patch: u32,
    /// Inline fixed-capacity buffer storing the pre-release identifier bytes.
    pre: [32]u8,
    /// Valid byte length of `pre`.
    pre_len: usize,
    /// Inline fixed-capacity buffer storing the build metadata bytes.
    build: [32]u8,
    /// Valid byte length of `build`.
    build_len: usize,
    /// `true` when this `SemVer` represents a successfully parsed or constructed version.
    valid: bool,

    /// Returns an invalid sentinel `SemVer` (`valid == false`).
    static fn invalid(): SemVer {
        return SemVer {
            major: 0,
            minor: 0,
            patch: 0,
            pre: undefined,
            pre_len: 0,
            build: undefined,
            build_len: 0,
            valid: false,
        };
    }

    /// Creates a `SemVer` with an empty pre-release and build metadata (`Version::new`).
    static fn make(maj: u32, min: u32, pat: u32): SemVer {
        return SemVer {
            major: maj,
            minor: min,
            patch: pat,
            pre: undefined,
            pre_len: 0,
            build: undefined,
            build_len: 0,
            valid: true,
        };
    }

    /// Parses a `SemVer` from string representation (`Version::parse`).
    static fn parse(s: string): SemVer {
        return parseSemver(s);
    }

    /// Returns the pre-release slice (`""` if absent).
    fn preStr(): []const u8 {
        return _.pre[0.._.pre_len];
    }

    /// Returns the build metadata slice (`""` if absent).
    fn buildStr(): []const u8 {
        return _.build[0.._.build_len];
    }

    /// Returns `true` if this version is valid and carries a non-empty pre-release tag.
    fn isPrerelease(): bool {
        return _.valid && _.pre_len > 0;
    }

    /// Compares major, minor, patch, and pre-release precedence, disregarding build metadata.
    ///
    /// Mirrors `Version::cmp_precedence(&self, other: &Self) -> Ordering`.
    fn cmpPrecedence(other: SemVer): i32 {
        return compareSemver(_, other);
    }

    /// Totally orders two versions including build metadata (`impl Ord for Version`).
    fn cmpTotal(other: SemVer): i32 {
        const prec = compareSemver(_, other);
        if (prec != 0) {
            return prec;
        }
        return svrCompareBuildMeta(_.build[0.._.build_len], other.build[0..other.build_len]);
    }

    /// Formats this version into `out`, returning the number of bytes written.
    fn writeTo(out: []u8): usize {
        return formatSemver(_, out);
    }
}

/// Rust `semver::Version` type alias (zero-cost alias of `SemVer`).
pub type Version = SemVer;

/// Parses a SemVer 2.0.0 string (optional leading `v` or `=`, optional `-pre`, optional `+build`).
pub fn parseSemver(s: string): SemVer {
    const trimmed = trim(s);
    if (trimmed.len == 0) {
        return SemVer.invalid();
    }

    let i: usize = 0;
    if (trimmed[i] == 61) { // '='
        i += 1;
    }
    if (i < trimmed.len && (trimmed[i] == 118 || trimmed[i] == 86)) { // 'v' | 'V'
        i += 1;
    }
    if (i >= trimmed.len) {
        return SemVer.invalid();
    }

    const b = trimmed.len;
    // Split off +build first, then -pre using 16-lane SIMD findByteInBytes
    let core_end = b;
    let build_start = b;
    let has_build = false;
    if (plus_pos := findByteInBytes(trimmed, 43, i)) {
        core_end = plus_pos;
        build_start = plus_pos + 1;
        has_build = true;
    }

    let num_end = core_end;
    let pre_start = core_end;
    let has_pre = false;
    if (dash_pos := findByteInBytes(trimmed[0..core_end], 45, i)) {
        num_end = dash_pos;
        pre_start = dash_pos + 1;
        has_pre = true;
    }

    // Parse major.minor.patch via SIMD dot scan
    const num_slice = trimmed[0..num_end];
    const dot1 = findByteInBytes(num_slice, 46, i) ?? num_end;
    if (dot1 >= num_end) {
        return SemVer.invalid();
    }
    const dot2 = findByteInBytes(num_slice, 46, dot1 + 1) ?? num_end;
    if (dot2 >= num_end) {
        return SemVer.invalid();
    }

    const maj_opt = svrParseU32Strict(trimmed[i..dot1]);
    const min_opt = svrParseU32Strict(trimmed[dot1 + 1..dot2]);
    const pat_opt = svrParseU32Strict(trimmed[dot2 + 1..num_end]);
    if (maj_opt == null || min_opt == null || pat_opt == null) {
        return SemVer.invalid();
    }

    let out = SemVer.make(maj_opt ?? 0, min_opt ?? 0, pat_opt ?? 0);
    if (has_pre) {
        const pre_s = trimmed[pre_start..core_end];
        if (!svrValidatePre(pre_s)) {
            return SemVer.invalid();
        }
        const pre_copy = if (pre_s.len < 32) pre_s.len else 32;
        if (pre_copy > 0) {
            @memcpy(out.pre[0..pre_copy], pre_s[0..pre_copy]);
        }
        out.pre_len = pre_copy;
    }
    if (has_build) {
        const bld_s = trimmed[build_start..b];
        if (!svrValidateBuild(bld_s)) {
            return SemVer.invalid();
        }
        const bld_copy = if (bld_s.len < 32) bld_s.len else 32;
        if (bld_copy > 0) {
            @memcpy(out.build[0..bld_copy], bld_s[0..bld_copy]);
        }
        out.build_len = bld_copy;
    }
    return out;
}

fn svrComparePreIdent(a: []const u8, b: []const u8): i32 {
    if (bytesEq(a, b)) {
        return 0;
    }
    const a_num = svrIsAllDigits(a);
    const b_num = svrIsAllDigits(b);
    if (a_num && b_num) {
        if (a.len < b.len) { return -1; }
        if (a.len > b.len) { return 1; }
        let i: usize = 0;
        while (i < a.len) : (i += 1) {
            if (a[i] < b[i]) { return -1; }
            if (a[i] > b[i]) { return 1; }
        }
        return 0;
    }
    if (a_num && !b_num) { return -1; } // SemVer §11.4.3
    if (!a_num && b_num) { return 1; }

    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) { return -1; }
        if (a[i] > b[i]) { return 1; }
    }
    if (a.len < b.len) { return -1; }
    if (a.len > b.len) { return 1; }
    return 0;
}

/// Compares two SemVer values strictly per SemVer 2.0.0 §11 (returns -1, 0, or 1).
pub fn compareSemver(a: SemVer, b: SemVer): i32 {
    if (a.major < b.major) { return -1; }
    if (a.major > b.major) { return 1; }
    if (a.minor < b.minor) { return -1; }
    if (a.minor > b.minor) { return 1; }
    if (a.patch < b.patch) { return -1; }
    if (a.patch > b.patch) { return 1; }

    if (a.pre_len == 0 && b.pre_len == 0) { return 0; }
    if (a.pre_len == 0 && b.pre_len > 0) { return 1; }
    if (a.pre_len > 0 && b.pre_len == 0) { return -1; }

    const a_pre = a.pre[0..a.pre_len];
    const b_pre = b.pre[0..b.pre_len];
    if (bytesEq(a_pre, b_pre)) { return 0; }

    let ia: usize = 0;
    let ib: usize = 0;
    while (ia < a.pre_len && ib < b.pre_len) {
        const sa = ia;
        ia = findByteInBytes(a_pre, 46, ia) ?? a.pre_len;
        const sb = ib;
        ib = findByteInBytes(b_pre, 46, ib) ?? b.pre_len;

        const cmp = svrComparePreIdent(a_pre[sa..ia], b_pre[sb..ib]);
        if (cmp != 0) {
            return cmp;
        }
        if (ia < a.pre_len && a_pre[ia] == 46) { ia += 1; }
        if (ib < b.pre_len && b_pre[ib] == 46) { ib += 1; }
    }

    if (ia < a.pre_len) { return 1; }
    if (ib < b.pre_len) { return -1; }
    return 0;
}

/// Partial version representation for range bounds (`1`, `1.2`, `1.x`, `1.2.3-rc.1`).
struct SvrPartial {
    major: u32,
    minor: u32,
    patch: u32,
    has_major: bool,
    has_minor: bool,
    has_patch: bool,
    pre: [32]u8,
    pre_len: usize,
    valid: bool,
}

fn svrParsePartial(raw: string): SvrPartial {
    let p = SvrPartial {
        major: 0,
        minor: 0,
        patch: 0,
        has_major: false,
        has_minor: false,
        has_patch: false,
        pre: undefined,
        pre_len: 0,
        valid: false,
    };

    const s = trim(raw);
    if (s.len == 0) { return p; }

    let i: usize = 0;
    if (s[i] == 118 || s[i] == 86) { i += 1; }
    if (i >= s.len) { return p; }

    const b = s.len;
    if (svrIsWildcardStr(s[i..b])) {
        p.valid = true;
        return p;
    }

    // Strip +build via 16-lane SIMD findByteInBytes
    const core_end = findByteInBytes(s, 43, i) ?? b;

    // Split -pre
    let num_end = core_end;
    let has_pre = false;
    let pre_start = core_end;
    if (dash_pos := findByteInBytes(s[0..core_end], 45, i)) {
        num_end = dash_pos;
        pre_start = dash_pos + 1;
        has_pre = true;
    }

    // Split by '.' into up to 3 parts via 16-lane SIMD findByteInBytes
    const num_slice = s[0..num_end];
    let seg_idx: usize = 0;
    let cur = i;
    while (cur <= num_end) {
        const s0 = cur;
        cur = findByteInBytes(num_slice, 46, cur) ?? num_end;
        const seg = s[s0..cur];
        if (seg.len == 0) { return p; }

        if (seg_idx == 0) {
            if (svrIsWildcardStr(seg)) {
                p.has_major = false;
            } else {
                if (v := svrParseU32Strict(seg)) {
                    p.major = v;
                    p.has_major = true;
                } else {
                    return p;
                }
            }
        } else if (seg_idx == 1) {
            if (svrIsWildcardStr(seg)) {
                p.has_minor = false;
            } else {
                if (!p.has_major) { return p; }
                if (v := svrParseU32Strict(seg)) {
                    p.minor = v;
                    p.has_minor = true;
                } else {
                    return p;
                }
            }
        } else if (seg_idx == 2) {
            if (svrIsWildcardStr(seg)) {
                p.has_patch = false;
            } else {
                if (!p.has_minor) { return p; }
                if (v := svrParseU32Strict(seg)) {
                    p.patch = v;
                    p.has_patch = true;
                } else {
                    return p;
                }
            }
        } else {
            return p;
        }

        seg_idx += 1;
        if (cur >= num_end) { break; }
        cur += 1;
    }

    if (has_pre) {
        if (!p.has_patch) { return p; }
        const pre_s = s[pre_start..core_end];
        if (!svrValidatePre(pre_s)) { return p; }
        const pre_copy = if (pre_s.len < 32) pre_s.len else 32;
        if (pre_copy > 0) {
            @memcpy(p.pre[0..pre_copy], pre_s[0..pre_copy]);
        }
        p.pre_len = pre_copy;
    }

    p.valid = true;
    return p;
}

fn svrPartialToSemver(p: SvrPartial): SemVer {
    let v = SemVer.make(
        if (p.has_major) p.major else 0,
        if (p.has_minor) p.minor else 0,
        if (p.has_patch) p.patch else 0,
    );
    if (p.pre_len > 0) {
        @memcpy(v.pre[0..p.pre_len], p.pre[0..p.pre_len]);
    }
    v.pre_len = p.pre_len;
    return v;
}

fn svrSameTuplePre(v: SemVer, p: SvrPartial): bool {
    return p.pre_len > 0
        && p.has_major && p.has_minor && p.has_patch
        && v.major == p.major && v.minor == p.minor && v.patch == p.patch;
}

struct SvrCompResult {
    matched: bool,
    allow_pre: bool,
}

fn svrMatchSingleComparator(v: SemVer, tok: string): SvrCompResult {
    const s = trim(tok);
    if (s.len == 0) {
        return SvrCompResult { matched: false, allow_pre: false };
    }

    // Identify operator prefix: >=, <=, >, <, =, ^, ~, or none
    let op: u8 = 0; // 0:none/eq, 1:>, 2:>=, 3:<, 4:<=, 5:^, 6:~
    let body_start: usize = 0;
    if (s.len >= 2 && s[0] == 62 && s[1] == 61) { op = 2; body_start = 2; }
    else if (s.len >= 2 && s[0] == 60 && s[1] == 61) { op = 4; body_start = 2; }
    else if (s[0] == 62) { op = 1; body_start = 1; }
    else if (s[0] == 60) { op = 3; body_start = 1; }
    else if (s[0] == 61) { op = 0; body_start = 1; }
    else if (s[0] == 94) { op = 5; body_start = 1; }
    else if (s[0] == 126) { op = 6; body_start = 1; }

    const p = svrParsePartial(s[body_start..s.len]);
    if (!p.valid) {
        return SvrCompResult { matched: false, allow_pre: false };
    }
    const allow = svrSameTuplePre(v, p);
    const low = svrPartialToSemver(p);

    // Caret ^
    if (op == 5) {
        if (!p.has_major) {
            return SvrCompResult { matched: true, allow_pre: allow };
        }
        let hi = SemVer.make(0, 0, 0);
        if (!p.has_minor) {
            hi = SemVer.make(p.major + 1, 0, 0);
        } else if (!p.has_patch) {
            if (p.major == 0) {
                hi = SemVer.make(0, p.minor + 1, 0);
            } else {
                hi = SemVer.make(p.major + 1, 0, 0);
            }
        } else {
            if (p.major > 0) {
                hi = SemVer.make(p.major + 1, 0, 0);
            } else if (p.minor > 0) {
                hi = SemVer.make(0, p.minor + 1, 0);
            } else {
                hi = SemVer.make(0, 0, p.patch + 1);
            }
        }
        return SvrCompResult {
            matched: compareSemver(v, low) >= 0 && compareSemver(v, hi) < 0,
            allow_pre: allow,
        };
    }

    // Tilde ~
    if (op == 6) {
        if (!p.has_major) {
            return SvrCompResult { matched: true, allow_pre: allow };
        }
        let hi = SemVer.make(0, 0, 0);
        if (!p.has_minor) {
            hi = SemVer.make(p.major + 1, 0, 0);
        } else {
            hi = SemVer.make(p.major, p.minor + 1, 0);
        }
        return SvrCompResult {
            matched: compareSemver(v, low) >= 0 && compareSemver(v, hi) < 0,
            allow_pre: allow,
        };
    }

    // Exact or X-range (no operator or '=')
    if (op == 0) {
        if (!p.has_major) {
            return SvrCompResult { matched: true, allow_pre: allow };
        }
        if (!p.has_minor) {
            const hi = SemVer.make(p.major + 1, 0, 0);
            return SvrCompResult {
                matched: compareSemver(v, low) >= 0 && compareSemver(v, hi) < 0,
                allow_pre: allow,
            };
        }
        if (!p.has_patch) {
            const hi = SemVer.make(p.major, p.minor + 1, 0);
            return SvrCompResult {
                matched: compareSemver(v, low) >= 0 && compareSemver(v, hi) < 0,
                allow_pre: allow,
            };
        }
        return SvrCompResult { matched: compareSemver(v, low) == 0, allow_pre: allow };
    }

    // Comparison operators >, >=, <, <=
    if (op == 1) { // '>'
        if (!p.has_major) { return SvrCompResult { matched: false, allow_pre: allow }; }
        if (!p.has_minor) {
            return SvrCompResult { matched: compareSemver(v, SemVer.make(p.major + 1, 0, 0)) >= 0, allow_pre: allow };
        }
        if (!p.has_patch) {
            return SvrCompResult { matched: compareSemver(v, SemVer.make(p.major, p.minor + 1, 0)) >= 0, allow_pre: allow };
        }
        return SvrCompResult { matched: compareSemver(v, low) > 0, allow_pre: allow };
    }
    if (op == 2) { // '>='
        if (!p.has_major) { return SvrCompResult { matched: true, allow_pre: allow }; }
        return SvrCompResult { matched: compareSemver(v, low) >= 0, allow_pre: allow };
    }
    if (op == 3) { // '<'
        if (!p.has_major) { return SvrCompResult { matched: false, allow_pre: allow }; }
        return SvrCompResult { matched: compareSemver(v, low) < 0, allow_pre: allow };
    }
    if (op == 4) { // '<='
        if (!p.has_major) { return SvrCompResult { matched: true, allow_pre: allow }; }
        if (!p.has_minor) {
            return SvrCompResult { matched: compareSemver(v, SemVer.make(p.major + 1, 0, 0)) < 0, allow_pre: allow };
        }
        if (!p.has_patch) {
            return SvrCompResult { matched: compareSemver(v, SemVer.make(p.major, p.minor + 1, 0)) < 0, allow_pre: allow };
        }
        return SvrCompResult { matched: compareSemver(v, low) <= 0, allow_pre: allow };
    }
    return SvrCompResult { matched: false, allow_pre: false };
}

fn svrIsBareOperator(tok: string): bool {
    if (tok.len == 1) {
        const c = tok[0];
        return c == 62 || c == 60 || c == 61 || c == 94 || c == 126;
    }
    if (tok.len == 2) {
        return (tok[0] == 62 && tok[1] == 61) || (tok[0] == 60 && tok[1] == 61);
    }
    return false;
}

/// Evaluates a single AND-clause (no `||` inside).
fn svrMatchClause(v: SemVer, clause: string): bool {
    const s = trim(clause);
    if (s.len == 0) {
        return v.pre_len == 0; // empty clause == '*'
    }

    // Check hyphen range: "<left> - <right>" via 16-lane SIMD '-' scan
    let hyphen_pos: usize = s.len;
    let k: usize = 1;
    while (k + 1 < s.len) {
        if (dash := findByteInBytes(s, 45, k)) {
            if (dash + 1 < s.len && isSpace(s[dash - 1]) && isSpace(s[dash + 1])) {
                hyphen_pos = dash;
                break;
            }
            k = dash + 1;
        } else {
            break;
        }
    }

    let allow_pre = false;
    if (hyphen_pos < s.len) {
        const left_p = svrParsePartial(s[0..hyphen_pos]);
        const right_p = svrParsePartial(s[hyphen_pos + 1..s.len]);
        if (!left_p.valid || !right_p.valid) {
            return false;
        }
        if (svrSameTuplePre(v, left_p) || svrSameTuplePre(v, right_p)) {
            allow_pre = true;
        }
        const low = svrPartialToSemver(left_p);
        if (compareSemver(v, low) < 0) {
            return false;
        }
        let hi_ok = true;
        if (right_p.has_major) {
            if (!right_p.has_minor) {
                hi_ok = compareSemver(v, SemVer.make(right_p.major + 1, 0, 0)) < 0;
            } else if (!right_p.has_patch) {
                hi_ok = compareSemver(v, SemVer.make(right_p.major, right_p.minor + 1, 0)) < 0;
            } else {
                hi_ok = compareSemver(v, svrPartialToSemver(right_p)) <= 0;
            }
        }
        if (!hi_ok) {
            return false;
        }
        if (v.pre_len > 0 && !allow_pre) {
            return false;
        }
        return true;
    }

    // Space-separated comparator intersection
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len && isSpace(s[i])) { i += 1; }
        if (i >= s.len) { break; }
        const t0 = i;
        while (i < s.len && !isSpace(s[i])) { i += 1; }
        const tok = s[t0..i];

        if (svrIsBareOperator(tok)) {
            while (i < s.len && isSpace(s[i])) { i += 1; }
            if (i >= s.len) { return false; }
            const v0 = i;
            while (i < s.len && !isSpace(s[i])) { i += 1; }
            let merged: [64]u8 = undefined;
            let mpos: usize = 0;
            mpos = writeStr(tok, merged[0..64], mpos);
            mpos = writeStr(s[v0..i], merged[0..64], mpos);
            const r = svrMatchSingleComparator(v, merged[0..mpos]);
            if (r.allow_pre) { allow_pre = true; }
            if (!r.matched) { return false; }
        } else {
            const r = svrMatchSingleComparator(v, tok);
            if (r.allow_pre) { allow_pre = true; }
            if (!r.matched) { return false; }
        }
    }

    if (v.pre_len > 0 && !allow_pre) {
        return false;
    }
    return true;
}

fn svrSatisfiesVer(v: SemVer, range: string): bool {
    if (!v.valid) {
        return false;
    }
    let i: usize = 0;
    let start: usize = 0;
    while (i <= range.len) {
        if (bar := findByteInBytes(range, 124, i)) {
            if (bar + 1 < range.len && range[bar + 1] == 124) {
                if (svrMatchClause(v, range[start..bar])) {
                    return true;
                }
                i = bar + 2;
                start = i;
                continue;
            }
            i = bar + 1;
            continue;
        }
        if (svrMatchClause(v, range[start..range.len])) {
            return true;
        }
        break;
    }
    return false;
}

fn svrValidateReqPart(part: string): bool {
    if (part.len == 0) { return false; }
    let body_start: usize = 0;
    if (part.len >= 2 && ((part[0] == 62 && part[1] == 61) || (part[0] == 60 && part[1] == 61))) {
        body_start = 2;
    } else if (part[0] == 62 || part[0] == 60 || part[0] == 61 || part[0] == 94 || part[0] == 126) {
        body_start = 1;
    }
    const p = svrParsePartial(part[body_start..part.len]);
    return p.valid;
}

fn svrMatchesVersionReq(v: SemVer, req: string): bool {
    if (!v.valid) { return false; }
    const trimmed = trim(req);
    if (trimmed.len == 0) { return false; }
    if (trimmed.len == 1 && trimmed[0] == 42) { return v.pre_len == 0; } // "*"

    let pos: usize = 0;
    let clause_count: usize = 0;
    while (pos <= trimmed.len) {
        const sep = findByteInBytes(trimmed, 44, pos) ?? trimmed.len;
        const part = trim(trimmed[pos..sep]);
        if (part.len > 0) {
            clause_count += 1;
            // Cargo default: bare version starting with digit implies caret '^' unless wildcard '*'
            let has_star = false;
            let k: usize = 0;
            while (k < part.len) : (k += 1) {
                if (part[k] == 42 || part[k] == 120 || part[k] == 88) {
                    has_star = true;
                    break;
                }
            }
            if (!has_star && isDigit(part[0])) {
                let buf: [64]u8 = undefined;
                if (part.len + 1 <= 64) {
                    buf[0] = 94; // '^'
                    @memcpy(buf[1..(part.len + 1)], part[0..part.len]);
                    if (!svrSatisfiesVer(v, buf[0..part.len + 1])) {
                        return false;
                    }
                } else {
                    return false;
                }
            } else {
                if (!svrSatisfiesVer(v, part)) {
                    return false;
                }
            }
        }
        if (sep >= trimmed.len) { break; }
        pos = sep + 1;
    }
    return clause_count > 0;
}

// ============================================================================
// Rust Cargo / crates.io `semver` API (`Version`, `VersionReq`, `parseVersion`, ...)
// ============================================================================

/// **SemVer version requirement** describing the intersection of some version
/// comparators, such as `>=1.2.3, <1.8`.
///
/// # Syntax
///
/// - Either `*` (meaning "any"), or one or more comma-separated comparators.
/// - A [`Comparator`] is an operator ([`Op`]) and a partial version, separated
///   by optional whitespace. For example `>=1.0.0` or `>=1.0`.
/// - Build metadata is syntactically permitted on partial versions, but is
///   completely ignored during matching.
/// - Whitespace is permitted around commas and around operators.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct VersionReq {
    /// Raw requirement specification string.
    raw: string,
    /// `true` when this requirement parsed without error.
    valid: bool,

    /// A `VersionReq` with no constraint on the version numbers it matches (`VersionReq::STAR`).
    ///
    /// Equivalent to `VersionReq.parse("*")`. Does not match pre-release versions.
    static fn star(): VersionReq {
        return VersionReq { raw: "*", valid: true };
    }

    /// Returns the default `VersionReq`, identical to `VersionReq.star()` (`impl Default`).
    static fn defaultReq(): VersionReq {
        return VersionReq.star();
    }

    /// Creates a `VersionReq` by parsing from string representation (`VersionReq::parse`).
    static fn parse(req: string): VersionReq {
        const trimmed = trim(req);
        if (trimmed.len == 0) {
            return VersionReq { raw: "", valid: false };
        }
        if (trimmed.len == 1 && trimmed[0] == 42) {
            return VersionReq { raw: trimmed, valid: true };
        }
        let pos: usize = 0;
        let clause_count: usize = 0;
        while (pos <= trimmed.len) {
            const sep = findByteInBytes(trimmed, 44, pos) ?? trimmed.len;
            const part = trim(trimmed[pos..sep]);
            if (part.len > 0) {
                if (!svrValidateReqPart(part)) {
                    return VersionReq { raw: "", valid: false };
                }
                clause_count += 1;
            }
            if (sep >= trimmed.len) { break; }
            pos = sep + 1;
        }
        if (clause_count == 0) {
            return VersionReq { raw: "", valid: false };
        }
        return VersionReq { raw: trimmed, valid: true };
    }

    fn matches(v: Version): bool {
        if (!_.valid) { return false; }
        return svrMatchesVersionReq(v, _.raw);
    }

    fn matchesStr(version_str: string): bool {
        if (!_.valid) { return false; }
        return svrMatchesVersionReq(parseSemver(version_str), _.raw);
    }
}

/// Parses a strict SemVer 2.0 version string (`semver::Version::parse`).
pub fn parseVersion(s: string): Version {
    return parseSemver(s);
}

/// Compares two `Version` values (-1, 0, 1) per SemVer 2.0 precedence rules.
pub fn compareVersions(a: Version, b: Version): i32 {
    return compareSemver(a, b);
}

/// Returns true if the version has a non-empty pre-release tag (e.g. `1.0.0-alpha.1`).
pub fn isPrerelease(v: Version): bool {
    return v.valid && v.pre_len > 0;
}

/// Evaluates a Cargo/Rust comma-separated `VersionReq` (e.g. `">=1.2.3, <1.8.0"`, `"^1.2"`, `"~1.2.3"`, `"1.2.*"`, `"*"`).
/// In Rust's `semver` crate, bare versions like `"1.2.3"` default to caret (`"^1.2.3"`).
pub fn matchesVersionReq(version_str: string, req: string): bool {
    return svrMatchesVersionReq(parseSemver(version_str), req);
}

/// Checks if `ver` is strictly compatible with `target` under Cargo caret semantics (`^target`).
pub fn isCaretCompatible(ver: string, target: string): bool {
    return matchesVersionReq(ver, target);
}

/// Formats `Version` into `out`, returning bytes written.
pub fn formatVersion(v: Version, out: []u8): usize {
    return formatSemver(v, out);
}

/// Increments major, minor, or patch version cleanly (Rust naming).
pub fn bumpMajor(v: Version): Version { return incMajor(v); }
pub fn bumpMinor(v: Version): Version { return incMinor(v); }
pub fn bumpPatch(v: Version): Version { return incPatch(v); }

// ============================================================================
// npm `semver` API (`satisfies`, `valid`, `gt`, `lt`, `compare`, `inc`, `maxSatisfying`, ...)
// ============================================================================

/// Evaluates whether `version` satisfies npm semver `range` (supports `||`, space AND, `^`, `~`, `*`/`x`, `-`, comparators).
pub fn satisfies(version: string, range: string): bool {
    return svrSatisfiesVer(parseSemver(version), range);
}

/// Returns true if `s` is a valid SemVer 2.0.0 string (npm `semver.valid`).
pub fn valid(s: string): bool {
    return parseSemver(s).valid;
}

/// Compares two SemVer strings (-1, 0, or 1; npm `semver.compare`).
pub fn compare(a: string, b: string): i32 {
    const va = parseSemver(a);
    const vb = parseSemver(b);
    if (!va.valid && !vb.valid) { return 0; }
    if (!va.valid) { return -1; }
    if (!vb.valid) { return 1; }
    return compareSemver(va, vb);
}

/// Returns true if `a > b` (npm `semver.gt`).
pub fn gt(a: string, b: string): bool {
    const va = parseSemver(a);
    const vb = parseSemver(b);
    return va.valid && vb.valid && compareSemver(va, vb) > 0;
}

/// Returns true if `a >= b` (npm `semver.gte`).
pub fn gte(a: string, b: string): bool {
    const va = parseSemver(a);
    const vb = parseSemver(b);
    return va.valid && vb.valid && compareSemver(va, vb) >= 0;
}

/// Returns true if `a < b` (npm `semver.lt`).
pub fn lt(a: string, b: string): bool {
    const va = parseSemver(a);
    const vb = parseSemver(b);
    return va.valid && vb.valid && compareSemver(va, vb) < 0;
}

/// Returns true if `a <= b` (npm `semver.lte`).
pub fn lte(a: string, b: string): bool {
    const va = parseSemver(a);
    const vb = parseSemver(b);
    return va.valid && vb.valid && compareSemver(va, vb) <= 0;
}

/// Returns true if `a == b` (npm `semver.eq`).
pub fn eq(a: string, b: string): bool {
    const va = parseSemver(a);
    const vb = parseSemver(b);
    return va.valid && vb.valid && compareSemver(va, vb) == 0;
}

/// Returns true if `a != b` (npm `semver.neq`).
pub fn neq(a: string, b: string): bool {
    const va = parseSemver(a);
    const vb = parseSemver(b);
    return va.valid && vb.valid && compareSemver(va, vb) != 0;
}

/// Returns the major version number, or `null` if invalid (npm `semver.major`).
pub fn major(s: string): u32? {
    const v = parseSemver(s);
    if (!v.valid) { return null; }
    return v.major;
}

/// Returns the minor version number, or `null` if invalid (npm `semver.minor`).
pub fn minor(s: string): u32? {
    const v = parseSemver(s);
    if (!v.valid) { return null; }
    return v.minor;
}

/// Returns the patch version number, or `null` if invalid (npm `semver.patch`).
pub fn patch(s: string): u32? {
    const v = parseSemver(s);
    if (!v.valid) { return null; }
    return v.patch;
}

/// Normalizes a version string (e.g. `" =v1.2.3 "` -> `"1.2.3"`) into `out`, returning bytes written.
pub fn clean(version: string, out: []u8): usize {
    const v = parseSemver(version);
    if (!v.valid) { return 0; }
    return formatSemver(v, out);
}

/// Increments a version string by `"major"`, `"minor"`, or `"patch"` into `out` (npm `semver.inc`), returning bytes written (0 on error).
pub fn inc(version: string, release: string, out: []u8): usize {
    const v = parseSemver(version);
    if (!v.valid) { return 0; }
    if (strEq(release, "major")) {
        return formatSemver(incMajor(v), out);
    }
    if (strEq(release, "minor")) {
        return formatSemver(incMinor(v), out);
    }
    if (strEq(release, "patch")) {
        return formatSemver(incPatch(v), out);
    }
    return 0;
}

/// Returns the index of the highest version in `versions` satisfying `range`, or -1 if none.
pub fn maxSatisfying(versions: []const string, range: string): i32 {
    let best_idx: i32 = -1;
    let best_ver = SemVer.invalid();
    let i: usize = 0;
    while (i < versions.len) : (i += 1) {
        const cur = parseSemver(versions[i]);
        if (svrSatisfiesVer(cur, range)) {
            if (best_idx < 0 || compareSemver(cur, best_ver) > 0) {
                best_idx = i as i32;
                best_ver = cur;
            }
        }
    }
    return best_idx;
}

/// Returns the index of the lowest version in `versions` satisfying `range`, or -1 if none.
pub fn minSatisfying(versions: []const string, range: string): i32 {
    let best_idx: i32 = -1;
    let best_ver = SemVer.invalid();
    let i: usize = 0;
    while (i < versions.len) : (i += 1) {
        const cur = parseSemver(versions[i]);
        if (svrSatisfiesVer(cur, range)) {
            if (best_idx < 0 || compareSemver(cur, best_ver) < 0) {
                best_idx = i as i32;
                best_ver = cur;
            }
        }
    }
    return best_idx;
}

pub fn incMajor(v: SemVer): SemVer {
    if (!v.valid) { return SemVer.invalid(); }
    if (v.pre_len > 0 && v.minor == 0 && v.patch == 0) {
        return SemVer.make(v.major, 0, 0);
    }
    return SemVer.make(v.major + 1, 0, 0);
}

pub fn incMinor(v: SemVer): SemVer {
    if (!v.valid) { return SemVer.invalid(); }
    if (v.pre_len > 0 && v.patch == 0) {
        return SemVer.make(v.major, v.minor, 0);
    }
    return SemVer.make(v.major, v.minor + 1, 0);
}

pub fn incPatch(v: SemVer): SemVer {
    if (!v.valid) { return SemVer.invalid(); }
    if (v.pre_len > 0) {
        return SemVer.make(v.major, v.minor, v.patch);
    }
    return SemVer.make(v.major, v.minor, v.patch + 1);
}

/// Formats `v` as `major.minor.patch[-pre][+build]` into `out`, returning bytes written.
pub fn formatSemver(v: SemVer, out: []u8): usize {
    if (!v.valid) {
        return 0;
    }
    let pos: usize = 0;
    pos = writeU64(v.major as u64, out, pos);
    pos = svrWriteByte(out, pos, 46);
    pos = writeU64(v.minor as u64, out, pos);
    pos = svrWriteByte(out, pos, 46);
    pos = writeU64(v.patch as u64, out, pos);
    if (v.pre_len > 0) {
        pos = svrWriteByte(out, pos, 45);
        pos = writeStr(v.pre[0..v.pre_len], out, pos);
    }
    if (v.build_len > 0) {
        pos = svrWriteByte(out, pos, 43);
        pos = writeStr(v.build[0..v.build_len], out, pos);
    }
    return pos;
}

// ============================================================================
// Rust `semver` v1.0.27 1:1 Parity Types:
// `Op`, `Position`, `ErrorKind`, `Error`, `Prerelease`, `BuildMetadata`,
// `Comparator`, `ComparatorList`, `SemverDisplay`, `SemverOrd`, `SemverMatcher`,
// and `@cfg(feature = "serde")` helpers.
// ============================================================================

/// SemVer comparison operator: `=`, `>`, `>=`, `<`, `<=`, `~`, `^`, `*`.
///
/// # Op.Exact
/// - `=I.J.K` — exactly the version `I.J.K`
/// - `=I.J` — equivalent to `>=I.J.0, <I.(J+1).0`
/// - `=I` — equivalent to `>=I.0.0, <(I+1).0.0`
///
/// # Op.Greater
/// - `>I.J.K`
/// - `>I.J` — equivalent to `>=I.(J+1).0`
/// - `>I` — equivalent to `>=(I+1).0.0`
///
/// # Op.GreaterEq
/// - `>=I.J.K`, `>=I.J`, `>=I`
///
/// # Op.Less
/// - `<I.J.K`, `<I.J`, `<I`
///
/// # Op.LessEq
/// - `<=I.J.K`, `<=I.J`, `<=I`
///
/// # Op.Tilde ("patch" updates)
/// - `~I.J.K` — equivalent to `>=I.J.K, <I.(J+1).0`
/// - `~I.J` — equivalent to `=I.J`
/// - `~I` — equivalent to `=I`
///
/// # Op.Caret ("compatible" updates; default operator)
/// - `^I.J.K` (for `I > 0`) — equivalent to `>=I.J.K, <(I+1).0.0`
/// - `^0.J.K` (for `J > 0`) — equivalent to `>=0.J.K, <0.(J+1).0`
/// - `^0.0.K` — equivalent to `=0.0.K`
///
/// # Op.Wildcard
/// - `I.J.*` — equivalent to `=I.J`
/// - `I.*` or `I.*.*` — equivalent to `=I`
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Op {
    /// Exact match operator (`=`).
    Exact,
    /// Strictly greater operator (`>`).
    Greater,
    /// Greater than or equal operator (`>=`).
    GreaterEq,
    /// Strictly less operator (`<`).
    Less,
    /// Less than or equal operator (`<=`).
    LessEq,
    /// Tilde patch-update operator (`~`).
    Tilde,
    /// Caret compatible-update operator (`^`, Cargo default).
    Caret,
    /// Wildcard operator (`*`, `x`, `X`).
    Wildcard,
}

/// Returns the default comparison operator (`Op.Caret`), mirroring `Op::DEFAULT`.
pub fn opDefault(): Op {
    return Op.Caret;
}

/// Returns the canonical string prefix for an `Op` (e.g. `">="`, `"^"`, `""` for wildcard).
pub fn opAsStr(op: Op): string {
    return match (op) {
        Op.Exact => "=",
        Op.Greater => ">",
        Op.GreaterEq => ">=",
        Op.Less => "<",
        Op.LessEq => "<=",
        Op.Tilde => "~",
        Op.Caret => "^",
        Op.Wildcard => "",
    };
}

/// Position within a SemVer version or comparator where a parse error occurred.
///
/// Mirrors `error::Position` in `semver-1.0.27/src/error.rs`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Position {
    /// Major version number component.
    Major,
    /// Minor version number component.
    Minor,
    /// Patch version number component.
    Patch,
    /// Pre-release identifier component.
    Pre,
    /// Build metadata component.
    Build,
}

/// Returns the human-readable display string for a `Position` (`impl Display for Position`).
pub fn positionAsStr(pos: Position): string {
    return match (pos) {
        Position.Major => "major version number",
        Position.Minor => "minor version number",
        Position.Patch => "patch version number",
        Position.Pre => "pre-release identifier",
        Position.Build => "build metadata",
    };
}

/// Discriminant for SemVer parse errors, mirroring `error::ErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorKind {
    /// No error (sentinel for ok results).
    None,
    /// Empty input string.
    Empty,
    /// Unexpected end of input while parsing a component.
    UnexpectedEnd,
    /// Unexpected character while parsing a component.
    UnexpectedChar,
    /// Unexpected character immediately following a component.
    UnexpectedCharAfter,
    /// Expected comma separator between comparators.
    ExpectedCommaFound,
    /// Numeric component contained a forbidden leading zero.
    LeadingZero,
    /// Numeric component exceeded `u64::MAX`.
    Overflow,
    /// Empty dot-separated segment in pre-release or build metadata.
    EmptySegment,
    /// Illegal character in pre-release or build metadata.
    IllegalCharacter,
    /// Wildcard comparator was combined with other comparators.
    WildcardNotTheOnlyComparator,
    /// Unexpected trailing characters after wildcard.
    UnexpectedAfterWildcard,
    /// More than `MAX_COMPARATORS` (32) comparators in a `VersionReq`.
    ExcessiveComparators,
}

/// Error parsing a SemVer version, comparator, pre-release, build metadata,
/// or version requirement.
///
/// Mirrors `semver::Error` in `semver-1.0.27/src/parse.rs` and `error.rs`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Error {
    /// Specific parse error category.
    pub kind: ErrorKind,
    /// Component position associated with the error.
    pub pos: Position,
    /// Offending byte/character when applicable (`0` otherwise).
    pub ch: u8,

    /// Constructs a new `Error` with `kind`, `pos`, and offending character `ch`.
    pub static fn new(kind: ErrorKind, pos: Position, ch: u8): Error {
        return Error { kind: kind, pos: pos, ch: ch };
    }

    /// Constructs an `ErrorKind.Empty` error.
    pub static fn empty(): Error {
        return Error { kind: ErrorKind.Empty, pos: Position.Major, ch: 0 };
    }

    /// Returns `true` when this value represents no error (`ErrorKind.None`).
    pub fn isOk(): bool {
        return _.kind == ErrorKind.None;
    }

    /// Formats the diagnostic message into `out`, returning bytes written.
    ///
    /// Mirrors `impl Display for Error` in `error.rs`.
    pub fn formatTo(out: []u8): usize {
        let pos_out: usize = 0;
        const pos_name = positionAsStr(_.pos);
        if (_.kind == ErrorKind.Empty) {
            return writeStr("empty string, expected a semver version", out, 0);
        }
        if (_.kind == ErrorKind.UnexpectedEnd) {
            pos_out = writeStr("unexpected end of input while parsing ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.UnexpectedChar) {
            pos_out = writeStr("unexpected character '", out, pos_out);
            pos_out = svrWriteQuotedChar(out, pos_out, _.ch);
            pos_out = writeStr("' while parsing ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.UnexpectedCharAfter) {
            pos_out = writeStr("unexpected character '", out, pos_out);
            pos_out = svrWriteQuotedChar(out, pos_out, _.ch);
            pos_out = writeStr("' after ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.ExpectedCommaFound) {
            pos_out = writeStr("expected comma after ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            pos_out = writeStr(", found '", out, pos_out);
            pos_out = svrWriteQuotedChar(out, pos_out, _.ch);
            pos_out = svrWriteByte(out, pos_out, 39);
            return pos_out;
        }
        if (_.kind == ErrorKind.LeadingZero) {
            pos_out = writeStr("invalid leading zero in ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.Overflow) {
            pos_out = writeStr("value of ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            pos_out = writeStr(" exceeds u64::MAX", out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.EmptySegment) {
            pos_out = writeStr("empty identifier segment in ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.IllegalCharacter) {
            pos_out = writeStr("unexpected character in ", out, pos_out);
            pos_out = writeStr(pos_name, out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.WildcardNotTheOnlyComparator) {
            pos_out = writeStr("wildcard req (", out, pos_out);
            pos_out = svrWriteByte(out, pos_out, _.ch);
            pos_out = writeStr(") must be the only comparator in the version req", out, pos_out);
            return pos_out;
        }
        if (_.kind == ErrorKind.UnexpectedAfterWildcard) {
            return writeStr("unexpected character after wildcard in version req", out, 0);
        }
        if (_.kind == ErrorKind.ExcessiveComparators) {
            return writeStr("excessive number of version comparators", out, 0);
        }
        return 0;
    }

    /// Formats the debug representation `Error("...")` into `out` (`impl Debug for Error`).
    pub fn debugTo(out: []u8): usize {
        let p: usize = 0;
        p = writeStr("Error(\"", out, p);
        p += _.formatTo(out[p..out.len]);
        p = writeStr("\")", out, p);
        return p;
    }
}

/// Writes a character with NUL rendered as `\0` (mirrors `QuotedChar` in `error.rs`).
fn svrWriteQuotedChar(out: []u8, pos: usize, ch: u8): usize {
    if (ch == 0) {
        return writeStr("\\0", out, pos);
    }
    return svrWriteByte(out, pos, ch);
}

/// Compares two build-metadata strings according to `impl Ord for BuildMetadata`
/// in `semver-1.0.27/src/impls.rs` (`0 < 00 < 1 < 01 < 001 < 2 < 10`).
fn svrCompareBuildIdent(a: []const u8, b: []const u8): i32 {
    const a_num = svrIsAllDigits(a);
    const b_num = svrIsAllDigits(b);
    if (a_num && b_num) {
        let az: usize = 0;
        while (az < a.len && a[az] == 48) : (az += 1) {}
        let bz: usize = 0;
        while (bz < b.len && b[bz] == 48) : (bz += 1) {}
        const aval = a[az..a.len];
        const bval = b[bz..b.len];
        if (aval.len != bval.len) {
            return if (aval.len < bval.len) { -1 } else { 1 };
        }
        let i: usize = 0;
        while (i < aval.len) : (i += 1) {
            if (aval[i] != bval[i]) {
                return if (aval[i] < bval[i]) { -1 } else { 1 };
            }
        }
        if (a.len != b.len) {
            return if (a.len < b.len) { -1 } else { 1 };
        }
        return 0;
    }
    if (a_num && !b_num) { return -1; }
    if (!a_num && b_num) { return 1; }
    const min_len = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] != b[i]) {
            return if (a[i] < b[i]) { -1 } else { 1 };
        }
    }
    if (a.len != b.len) {
        return if (a.len < b.len) { -1 } else { 1 };
    }
    return 0;
}

/// Compares two dot-separated build metadata slices (`impl Ord for BuildMetadata`).
fn svrCompareBuildMeta(a: []const u8, b: []const u8): i32 {
    if (a.len == 0 && b.len == 0) { return 0; }
    if (a.len == 0) { return -1; }
    if (b.len == 0) { return 1; }
    let pa: usize = 0;
    let pb: usize = 0;
    while (true) {
        const na = findByteInBytes(a, 46, pa) ?? a.len;
        const nb = findByteInBytes(b, 46, pb) ?? b.len;
        const cmp = svrCompareBuildIdent(a[pa..na], b[pb..nb]);
        if (cmp != 0) { return cmp; }
        const a_done = na >= a.len;
        const b_done = nb >= b.len;
        if (a_done && b_done) { return 0; }
        if (a_done) { return -1; }
        if (b_done) { return 1; }
        pa = na + 1;
        pb = nb + 1;
    }
}

/// Compares two dot-separated pre-release slices (`impl Ord for Prerelease`).
fn svrComparePreSlices(a: []const u8, b: []const u8): i32 {
    if (a.len == 0 && b.len == 0) { return 0; }
    if (a.len == 0) { return 1; }
    if (b.len == 0) { return -1; }
    let pa: usize = 0;
    let pb: usize = 0;
    while (true) {
        const na = findByteInBytes(a, 46, pa) ?? a.len;
        const nb = findByteInBytes(b, 46, pb) ?? b.len;
        const cmp = svrComparePreIdent(a[pa..na], b[pb..nb]);
        if (cmp != 0) { return cmp; }
        const a_done = na >= a.len;
        const b_done = nb >= b.len;
        if (a_done && b_done) { return 0; }
        if (a_done) { return -1; }
        if (b_done) { return 1; }
        pa = na + 1;
        pb = nb + 1;
    }
}

/// Optional pre-release identifier on a version string (comes after `-`, e.g. `1.0.0-alpha.1`).
///
/// # Syntax
///
/// Pre-release strings are a series of dot-separated identifiers comprising only
/// ASCII alphanumerics and hyphens (`0-9`, `A-Z`, `a-z`, `-`). Identifiers must
/// not be empty, and numeric identifiers must not include leading zeros.
///
/// # Total Ordering
///
/// Follows the SemVer 2.0.0 spec: an empty `Prerelease` (normal release) compares
/// greater than any non-empty pre-release.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Prerelease {
    /// Inline fixed-capacity storage for the pre-release identifier bytes.
    pub buf: [32]u8,
    /// Valid byte length of `buf`.
    pub len: usize,
    /// `true` when constructed from valid syntax (including `EMPTY`).
    pub valid: bool,

    /// Returns the empty pre-release identifier (`Prerelease::EMPTY`).
    pub static fn empty(): Prerelease {
        return Prerelease { buf: [0; 32], len: 0, valid: true };
    }

    /// Parses and validates a pre-release string (`Prerelease::new`).
    ///
    /// Empty string is accepted and returns `Prerelease.empty()`.
    pub static fn new(text: string): Prerelease? {
        if (text.len == 0) {
            return Prerelease.empty();
        }
        if (text.len > 32 || !svrValidatePre(text)) {
            return null;
        }
        let out = Prerelease { buf: [0; 32], len: text.len, valid: true };
        @memcpy(out.buf[0..text.len], text[0..text.len]);
        return out;
    }

    /// Returns the identifier bytes as a slice (`Prerelease::as_str`).
    pub fn asStr(): []const u8 {
        return _.buf[0.._.len];
    }

    /// Returns `true` if this pre-release identifier is empty (`Prerelease::is_empty`).
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Returns `true` if `self` and `other` have identical byte contents.
    pub fn eqPre(other: Prerelease): bool {
        return bytesEq(_.buf[0.._.len], other.buf[0..other.len]);
    }

    /// Compares two `Prerelease` values (`-1`, `0`, `1`) per SemVer 2.0.0 ordering.
    pub fn cmpPre(other: Prerelease): i32 {
        return svrComparePreSlices(_.buf[0.._.len], other.buf[0..other.len]);
    }

    /// Formats the pre-release string into `out`, returning bytes written.
    pub fn formatTo(out: []u8): usize {
        return writeStr(_.buf[0.._.len], out, 0);
    }

    /// Formats `Prerelease("...")` into `out` (`impl Debug for Prerelease`).
    pub fn debugTo(out: []u8): usize {
        let p: usize = 0;
        p = writeStr("Prerelease(\"", out, p);
        p = writeStr(_.buf[0.._.len], out, p);
        p = writeStr("\")", out, p);
        return p;
    }
}

/// Optional build metadata identifier (comes after `+`, e.g. `0.8.1+zstd.1.5.0`).
///
/// # Syntax
///
/// Build metadata is a series of dot-separated identifiers comprising only ASCII
/// alphanumerics and hyphens (`0-9`, `A-Z`, `a-z`, `-`). Identifiers must not be
/// empty. Leading zeros *are* allowed, unlike numeric pre-release identifiers.
///
/// # Total Ordering
///
/// Ignored when evaluating `VersionReq`, but defines a total order matching
/// `semver-1.0.27/src/impls.rs` (`0 < 00 < 1 < 01 < 001 < 2 < 10`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BuildMetadata {
    /// Inline fixed-capacity storage for the build metadata bytes.
    pub buf: [32]u8,
    /// Valid byte length of `buf`.
    pub len: usize,
    /// `true` when constructed from valid syntax (including `EMPTY`).
    pub valid: bool,

    /// Returns the empty build metadata (`BuildMetadata::EMPTY`).
    pub static fn empty(): BuildMetadata {
        return BuildMetadata { buf: [0; 32], len: 0, valid: true };
    }

    /// Parses and validates a build metadata string (`BuildMetadata::new`).
    ///
    /// Empty string is accepted and returns `BuildMetadata.empty()`.
    pub static fn new(text: string): BuildMetadata? {
        if (text.len == 0) {
            return BuildMetadata.empty();
        }
        if (text.len > 32 || !svrValidateBuild(text)) {
            return null;
        }
        let out = BuildMetadata { buf: [0; 32], len: text.len, valid: true };
        @memcpy(out.buf[0..text.len], text[0..text.len]);
        return out;
    }

    /// Returns the build metadata bytes as a slice (`BuildMetadata::as_str`).
    pub fn asStr(): []const u8 {
        return _.buf[0.._.len];
    }

    /// Returns `true` if this build metadata is empty (`BuildMetadata::is_empty`).
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Returns `true` if `self` and `other` have identical byte contents.
    pub fn eqBuild(other: BuildMetadata): bool {
        return bytesEq(_.buf[0.._.len], other.buf[0..other.len]);
    }

    /// Compares two `BuildMetadata` values (`-1`, `0`, `1`) per `semver-1.0.27` total order.
    pub fn cmpBuild(other: BuildMetadata): i32 {
        return svrCompareBuildMeta(_.buf[0.._.len], other.buf[0..other.len]);
    }

    /// Formats the build metadata string into `out`, returning bytes written.
    pub fn formatTo(out: []u8): usize {
        return writeStr(_.buf[0.._.len], out, 0);
    }

    /// Formats `BuildMetadata("...")` into `out` (`impl Debug for BuildMetadata`).
    pub fn debugTo(out: []u8): usize {
        let p: usize = 0;
        p = writeStr("BuildMetadata(\"", out, p);
        p = writeStr(_.buf[0.._.len], out, p);
        p = writeStr("\")", out, p);
        return p;
    }
}

/// A pair of comparison operator and partial version, such as `>=1.2`.
///
/// Forms one piece of a [`VersionReq`] / [`ComparatorList`]. Mirrors
/// `semver::Comparator` across `lib.rs`, `parse.rs`, `eval.rs`, and `display.rs`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Comparator {
    /// Comparison operator (`Exact`, `Greater`, `GreaterEq`, `Less`, `LessEq`, `Tilde`, `Caret`, `Wildcard`).
    pub op: Op,
    /// Required major version number.
    pub major: u64,
    /// Optional minor version number (`null` for `^1` or `1.*`).
    pub minor: u64?,
    /// Optional patch version number (only allowed if `minor` is non-null).
    pub patch: u64?,
    /// Optional pre-release identifier (only non-empty if `patch` is non-null).
    pub pre: Prerelease,
    /// `true` when this comparator was parsed or constructed validly.
    pub valid: bool,

    /// Returns an invalid sentinel `Comparator`.
    pub static fn invalid(): Comparator {
        return Comparator {
            op: Op.Caret,
            major: 0,
            minor: null,
            patch: null,
            pre: Prerelease.empty(),
            valid: false,
        };
    }

    /// Parses a single Cargo `Comparator` from `text` (`Comparator::parse`).
    pub static fn parse(text: string): Comparator {
        const t = trim(text);
        if (t.len == 0) {
            return Comparator.invalid();
        }
        let op: Op = Op.Caret;
        let idx: usize = 0;
        let default_op = false;
        if (t[0] == 61) {
            op = Op.Exact;
            idx = 1;
        } else if (t[0] == 62) {
            if (t.len >= 2 && t[1] == 61) {
                op = Op.GreaterEq;
                idx = 2;
            } else {
                op = Op.Greater;
                idx = 1;
            }
        } else if (t[0] == 60) {
            if (t.len >= 2 && t[1] == 61) {
                op = Op.LessEq;
                idx = 2;
            } else {
                op = Op.Less;
                idx = 1;
            }
        } else if (t[0] == 126) {
            op = Op.Tilde;
            idx = 1;
        } else if (t[0] == 94) {
            op = Op.Caret;
            idx = 1;
        } else {
            default_op = true;
        }

        const rest = trim(t[idx..t.len]);
        const p = svrParsePartial(rest);
        if (!p.valid || !p.has_major) {
            return Comparator.invalid();
        }
        if (default_op && (!p.has_minor || !p.has_patch) && (findByteInBytes(rest, 42, 0) != null || findByteInBytes(rest, 120, 0) != null || findByteInBytes(rest, 88, 0) != null)) {
            op = Op.Wildcard;
        }
        let pre_val = Prerelease.empty();
        if (p.pre_len > 0) {
            pre_val.len = p.pre_len;
            @memcpy(pre_val.buf[0..p.pre_len], p.pre[0..p.pre_len]);
        }
        const min_opt: u64? = if (p.has_minor) { p.minor as u64 } else { null };
        const pat_opt: u64? = if (p.has_patch) { p.patch as u64 } else { null };
        return Comparator {
            op: op,
            major: p.major as u64,
            minor: min_opt,
            patch: pat_opt,
            pre: pre_val,
            valid: true,
        };
    }

    /// Evaluates whether `ver` satisfies this single `Comparator` (`eval::matches_comparator`).
    pub fn matches(ver: Version): bool {
        if (!_.valid || !ver.valid) {
            return false;
        }
        if (!svrCmpMatchesImpl(_, ver)) {
            return false;
        }
        if (ver.pre_len == 0) {
            return true;
        }
        return svrCmpPreCompatible(_, ver);
    }

    /// Formats this comparator into `out`, returning bytes written (`impl Display for Comparator`).
    pub fn formatTo(out: []u8): usize {
        if (!_.valid) {
            return 0;
        }
        let p: usize = 0;
        p = writeStr(opAsStr(_.op), out, p);
        p = writeU64(_.major, out, p);
        if (min_v := _.minor) {
            p = svrWriteByte(out, p, 46);
            p = writeU64(min_v, out, p);
            if (pat_v := _.patch) {
                p = svrWriteByte(out, p, 46);
                p = writeU64(pat_v, out, p);
                if (!_.pre.isEmpty()) {
                    p = svrWriteByte(out, p, 45);
                    p = writeStr(_.pre.asStr(), out, p);
                }
            } else if (_.op == Op.Wildcard) {
                p = writeStr(".*", out, p);
            }
        } else if (_.op == Op.Wildcard) {
            p = writeStr(".*", out, p);
        }
        return p;
    }
}

/// Internal comparator evaluator matching `eval::matches_exact` in `semver-1.0.27/src/eval.rs`.
fn svrCmpMatchesExact(cmp: Comparator, ver: Version): bool {
    if ((ver.major as u64) != cmp.major) { return false; }
    if (min_v := cmp.minor) {
        if ((ver.minor as u64) != min_v) { return false; }
    }
    if (pat_v := cmp.patch) {
        if ((ver.patch as u64) != pat_v) { return false; }
    }
    return bytesEq(ver.pre[0..ver.pre_len], cmp.pre.asStr());
}

/// Internal comparator evaluator matching `eval::matches_greater` in `eval.rs`.
fn svrCmpMatchesGreater(cmp: Comparator, ver: Version): bool {
    if ((ver.major as u64) != cmp.major) {
        return (ver.major as u64) > cmp.major;
    }
    if (min_v := cmp.minor) {
        if ((ver.minor as u64) != min_v) {
            return (ver.minor as u64) > min_v;
        }
    } else {
        return false;
    }
    if (pat_v := cmp.patch) {
        if ((ver.patch as u64) != pat_v) {
            return (ver.patch as u64) > pat_v;
        }
    } else {
        return false;
    }
    return svrComparePreSlices(ver.pre[0..ver.pre_len], cmp.pre.asStr()) > 0;
}

/// Internal comparator evaluator matching `eval::matches_less` in `eval.rs`.
fn svrCmpMatchesLess(cmp: Comparator, ver: Version): bool {
    if ((ver.major as u64) != cmp.major) {
        return (ver.major as u64) < cmp.major;
    }
    if (min_v := cmp.minor) {
        if ((ver.minor as u64) != min_v) {
            return (ver.minor as u64) < min_v;
        }
    } else {
        return false;
    }
    if (pat_v := cmp.patch) {
        if ((ver.patch as u64) != pat_v) {
            return (ver.patch as u64) < pat_v;
        }
    } else {
        return false;
    }
    return svrComparePreSlices(ver.pre[0..ver.pre_len], cmp.pre.asStr()) < 0;
}

/// Internal comparator evaluator matching `eval::matches_tilde` in `eval.rs`.
fn svrCmpMatchesTilde(cmp: Comparator, ver: Version): bool {
    if ((ver.major as u64) != cmp.major) { return false; }
    if (min_v := cmp.minor) {
        if ((ver.minor as u64) != min_v) { return false; }
    }
    if (pat_v := cmp.patch) {
        if ((ver.patch as u64) != pat_v) {
            return (ver.patch as u64) > pat_v;
        }
    }
    return svrComparePreSlices(ver.pre[0..ver.pre_len], cmp.pre.asStr()) >= 0;
}

/// Internal comparator evaluator matching `eval::matches_caret` in `eval.rs`.
fn svrCmpMatchesCaret(cmp: Comparator, ver: Version): bool {
    if ((ver.major as u64) != cmp.major) { return false; }
    const min_v = cmp.minor ?? return true;
    const pat_v = cmp.patch ?? {
        if (cmp.major > 0) {
            return (ver.minor as u64) >= min_v;
        }
        return (ver.minor as u64) == min_v;
    };
    if (cmp.major > 0) {
        if ((ver.minor as u64) != min_v) {
            return (ver.minor as u64) > min_v;
        } else if ((ver.patch as u64) != pat_v) {
            return (ver.patch as u64) > pat_v;
        }
    } else if (min_v > 0) {
        if ((ver.minor as u64) != min_v) {
            return false;
        } else if ((ver.patch as u64) != pat_v) {
            return (ver.patch as u64) > pat_v;
        }
    } else if ((ver.minor as u64) != min_v || (ver.patch as u64) != pat_v) {
        return false;
    }
    return svrComparePreSlices(ver.pre[0..ver.pre_len], cmp.pre.asStr()) >= 0;
}

/// Dispatches comparator evaluation by operator (`eval::matches_impl`).
fn svrCmpMatchesImpl(cmp: Comparator, ver: Version): bool {
    return match (cmp.op) {
        Op.Exact => svrCmpMatchesExact(cmp, ver),
        Op.Wildcard => svrCmpMatchesExact(cmp, ver),
        Op.Greater => svrCmpMatchesGreater(cmp, ver),
        Op.GreaterEq => svrCmpMatchesExact(cmp, ver) || svrCmpMatchesGreater(cmp, ver),
        Op.Less => svrCmpMatchesLess(cmp, ver),
        Op.LessEq => svrCmpMatchesExact(cmp, ver) || svrCmpMatchesLess(cmp, ver),
        Op.Tilde => svrCmpMatchesTilde(cmp, ver),
        Op.Caret => svrCmpMatchesCaret(cmp, ver),
    };
}

/// Returns `true` if `cmp` explicitly targets the same `major.minor.patch` with a non-empty pre-release.
fn svrCmpPreCompatible(cmp: Comparator, ver: Version): bool {
    if (cmp.major != (ver.major as u64)) { return false; }
    const min_v = cmp.minor ?? return false;
    const pat_v = cmp.patch ?? return false;
    return min_v == (ver.minor as u64) && pat_v == (ver.patch as u64) && !cmp.pre.isEmpty();
}

/// Zero-heap parsed list of up to `MAX_COMPARATORS` (32) Cargo [`Comparator`]s.
///
/// Mirrors the structured `VersionReq { comparators: Vec<Comparator> }` representation
/// without heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ComparatorList {
    /// Fixed-capacity array of parsed comparators.
    pub items: [32]Comparator,
    /// Number of active comparators (`0` represents `*` / `VersionReq::STAR`).
    pub len: usize,
    /// `true` if parsing succeeded.
    pub valid: bool,

    /// Returns the `*` comparator list (`len == 0`, `valid == true`).
    pub static fn star(): ComparatorList {
        return ComparatorList {
            items: [Comparator.invalid(); 32],
            len: 0,
            valid: true,
        };
    }

    /// Parses a comma-separated Cargo `VersionReq` into a structured `ComparatorList`.
    pub static fn parse(text: string): ComparatorList {
        const trimmed = trim(text);
        if (trimmed.len == 0) {
            return ComparatorList { items: [Comparator.invalid(); 32], len: 0, valid: false };
        }
        if (svrIsWildcardStr(trimmed)) {
            return ComparatorList.star();
        }
        let list = ComparatorList { items: [Comparator.invalid(); 32], len: 0, valid: true };
        let pos: usize = 0;
        while (pos <= trimmed.len) {
            const sep = findByteInBytes(trimmed, 44, pos) ?? trimmed.len;
            const part = trim(trimmed[pos..sep]);
            if (part.len == 0) {
                list.valid = false;
                return list;
            }
            if (list.len >= MAX_COMPARATORS) {
                list.valid = false;
                return list;
            }
            const cmp = Comparator.parse(part);
            if (!cmp.valid) {
                list.valid = false;
                return list;
            }
            list.items[list.len] = cmp;
            list.len += 1;
            if (sep >= trimmed.len) { break; }
            pos = sep + 1;
        }
        return list;
    }

    /// Evaluates whether `ver` satisfies all comparators in this list (`eval::matches_req`).
    pub fn matches(ver: Version): bool {
        if (!_.valid || !ver.valid) { return false; }
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (!svrCmpMatchesImpl(_.items[i], ver)) {
                return false;
            }
        }
        if (ver.pre_len == 0) {
            return true;
        }
        i = 0;
        while (i < _.len) : (i += 1) {
            if (svrCmpPreCompatible(_.items[i], ver)) {
                return true;
            }
        }
        return false;
    }

    /// Formats the comparator list as `"*"` or `"c1, c2, ..."` (`impl Display for VersionReq`).
    pub fn formatTo(out: []u8): usize {
        if (!_.valid) { return 0; }
        if (_.len == 0) {
            return writeStr("*", out, 0);
        }
        let p: usize = 0;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (i > 0) {
                p = writeStr(", ", out, p);
            }
            p += _.items[i].formatTo(out[p..out.len]);
        }
        return p;
    }
}

// ============================================================================
// Traits & Impls (`SemverDisplay`, `SemverOrd`, `SemverMatcher`)
// ============================================================================

/// Formatting trait mirroring `core::fmt::Display` across SemVer types.
pub trait SemverDisplay {
    /// Writes the canonical SemVer display representation into `out`, returning bytes written.
    pub fn writeDisplay(out: []u8): usize;
}

impl SemverDisplay for SemVer {
    /// Formats `SemVer` as `major.minor.patch[-pre][+build]`.
    pub fn writeDisplay(out: []u8): usize {
        return formatSemver(_, out);
    }
}

impl SemverDisplay for VersionReq {
    /// Formats `VersionReq` raw requirement string into `out`.
    pub fn writeDisplay(out: []u8): usize {
        if (!_.valid) { return 0; }
        return writeStr(_.raw, out, 0);
    }
}

impl SemverDisplay for Comparator {
    /// Formats `Comparator` into `out`.
    pub fn writeDisplay(out: []u8): usize {
        return _.formatTo(out);
    }
}

impl SemverDisplay for ComparatorList {
    /// Formats `ComparatorList` into `out`.
    pub fn writeDisplay(out: []u8): usize {
        return _.formatTo(out);
    }
}

impl SemverDisplay for Prerelease {
    /// Formats `Prerelease` into `out`.
    pub fn writeDisplay(out: []u8): usize {
        return _.formatTo(out);
    }
}

impl SemverDisplay for BuildMetadata {
    /// Formats `BuildMetadata` into `out`.
    pub fn writeDisplay(out: []u8): usize {
        return _.formatTo(out);
    }
}

impl SemverDisplay for Error {
    /// Formats `Error` diagnostic message into `out`.
    pub fn writeDisplay(out: []u8): usize {
        return _.formatTo(out);
    }
}

/// Total ordering trait mirroring `core::cmp::Ord` across SemVer types.
pub trait SemverOrd {
    /// Compares `self` against `other`, returning `-1`, `0`, or `1`.
    pub fn cmpOrder(other: Self): i32;
}

impl SemverOrd for SemVer {
    /// Totally orders two `SemVer` values including build metadata.
    pub fn cmpOrder(other: SemVer): i32 {
        return _.cmpTotal(other);
    }
}

impl SemverOrd for Prerelease {
    /// Orders two `Prerelease` identifiers per SemVer 2.0.0 precedence.
    pub fn cmpOrder(other: Prerelease): i32 {
        return _.cmpPre(other);
    }
}

impl SemverOrd for BuildMetadata {
    /// Orders two `BuildMetadata` identifiers per `semver-1.0.27` total order.
    pub fn cmpOrder(other: BuildMetadata): i32 {
        return _.cmpBuild(other);
    }
}

/// Version-matching trait unified across `VersionReq`, `Comparator`, and `ComparatorList`.
pub trait SemverMatcher {
    /// Returns `true` if `v` satisfies this requirement or comparator.
    pub fn matchesVersion(v: Version): bool;
}

impl SemverMatcher for VersionReq {
    /// Evaluates `VersionReq` against `v`.
    pub fn matchesVersion(v: Version): bool {
        return _.matches(v);
    }
}

impl SemverMatcher for Comparator {
    /// Evaluates `Comparator` against `v`.
    pub fn matchesVersion(v: Version): bool {
        return _.matches(v);
    }
}

impl SemverMatcher for ComparatorList {
    /// Evaluates `ComparatorList` against `v`.
    pub fn matchesVersion(v: Version): bool {
        return _.matches(v);
    }
}

// ============================================================================
// Serde String Serialization Helpers (@cfg(feature = "serde"), `serde.rs` parity)
// ============================================================================

/// Serializes a `Version` to its canonical string representation into `out` (`serde::Serialize`).
@cfg(feature = "serde")
pub fn serializeVersion(v: Version, out: []u8): usize {
    return formatSemver(v, out);
}

/// Deserializes a `Version` from a string (`serde::Deserialize`).
@cfg(feature = "serde")
pub fn deserializeVersion(text: string): Version {
    return parseSemver(text);
}

/// Serializes a `VersionReq` to its canonical string representation into `out` (`serde::Serialize`).
@cfg(feature = "serde")
pub fn serializeVersionReq(req: VersionReq, out: []u8): usize {
    if (!req.valid) { return 0; }
    return writeStr(req.raw, out, 0);
}

/// Deserializes a `VersionReq` from a string (`serde::Deserialize`).
@cfg(feature = "serde")
pub fn deserializeVersionReq(text: string): VersionReq {
    return VersionReq.parse(text);
}

/// Serializes a `Comparator` to its canonical string representation into `out` (`serde::Serialize`).
@cfg(feature = "serde")
pub fn serializeComparator(cmp: Comparator, out: []u8): usize {
    return cmp.formatTo(out);
}

/// Deserializes a `Comparator` from a string (`serde::Deserialize`).
@cfg(feature = "serde")
pub fn deserializeComparator(text: string): Comparator {
    return Comparator.parse(text);
}

export {
    SemVer,
    Version,
    VersionReq,
    Op,
    Position,
    ErrorKind,
    Error,
    Prerelease,
    BuildMetadata,
    Comparator,
    ComparatorList,
    SemverDisplay,
    SemverOrd,
    SemverMatcher,
    MAX_COMPARATORS,
    opDefault,
    opAsStr,
    positionAsStr,
    parseSemver,
    parseVersion,
    compareSemver,
    compareVersions,
    isPrerelease,
    matchesVersionReq,
    isCaretCompatible,
    formatSemver,
    formatVersion,
    bumpMajor,
    bumpMinor,
    bumpPatch,
    satisfies,
    valid,
    compare,
    gt,
    gte,
    lt,
    lte,
    eq,
    neq,
    major,
    minor,
    patch,
    clean,
    inc,
    maxSatisfying,
    minSatisfying,
    incMajor,
    incMinor,
    incPatch,
};
