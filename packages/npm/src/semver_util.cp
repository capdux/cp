// Full SemVer 2.0 parser, comparator, range evaluator, incrementer, and coercer.
// Used throughout npm@12.2.3 (arborist, version, outdated, audit, query, engines).
const std = @import("std");
import { TinyStr, SmallStr, MedStr, isAsciiDigit, trimAscii } from "./types.cp";

pub const MAX_PRERELEASE_IDS: usize = 8;
pub const MAX_COMPARATORS_PER_SET: usize = 8;
pub const MAX_COMPARATOR_SETS: usize = 8;

pub enum ReleaseType {
    major,
    minor,
    patch,
    premajor,
    preminor,
    prepatch,
    prerelease,
}

pub fn parseReleaseType(s: []const u8): ReleaseType? {
    if (std.mem.eql(u8, s, "major")) return .major;
    if (std.mem.eql(u8, s, "minor")) return .minor;
    if (std.mem.eql(u8, s, "patch")) return .patch;
    if (std.mem.eql(u8, s, "premajor")) return .premajor;
    if (std.mem.eql(u8, s, "preminor")) return .preminor;
    if (std.mem.eql(u8, s, "prepatch")) return .prepatch;
    if (std.mem.eql(u8, s, "prerelease")) return .prerelease;
    return null;
}

pub struct PrereleaseId {
    pub is_numeric: bool = false,
    pub num: u64 = 0,
    pub text: TinyStr = TinyStr{},
}

pub struct SemVer {
    pub major: u64 = 0,
    pub minor: u64 = 0,
    pub patch: u64 = 0,
    pub prerelease: [MAX_PRERELEASE_IDS]PrereleaseId = std.mem.zeroes([MAX_PRERELEASE_IDS]PrereleaseId),
    pub prerelease_len: usize = 0,
    pub build: SmallStr = SmallStr{},
    pub valid: bool = false,

    pub static fn make(maj: u64, min: u64, pat: u64): SemVer {
        return SemVer{
            .major = maj,
            .minor = min,
            .patch = pat,
            .valid = true,
        };
    }

    pub fn hasPrerelease(): bool {
        return _.prerelease_len > 0;
    }

    pub fn format(out: *SmallStr) {
        out.clear();
        if (!_.valid) return;
        out.appendU64(_.major);
        out.appendByte('.');
        out.appendU64(_.minor);
        out.appendByte('.');
        out.appendU64(_.patch);
        if (_.prerelease_len > 0) {
            out.appendByte('-');
            let i: usize = 0;
            while (i < _.prerelease_len) {
                if (i > 0) out.appendByte('.');
                if (_.prerelease[i].is_numeric) {
                    out.appendU64(_.prerelease[i].num);
                } else {
                    out.append(_.prerelease[i].text.slice());
                }
                i += 1;
            }
        }
        if (!_.build.isEmpty()) {
            out.appendByte('+');
            out.append(_.build.slice());
        }
    }
}

fn parseUintStrict(s: []const u8): u64? {
    if (s.len == 0) return null;
    if (s.len > 1 and s[0] == '0') return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (!isAsciiDigit(s[i])) return null;
        const d: u64 = @as(u64, s[i] - '0');
        if (acc > (std.math.maxInt(u64) - d) / 10) return null;
        acc = acc * 10 + d;
        i += 1;
    }
    return acc;
}

fn parseUintLoose(s: []const u8): u64? {
    if (s.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (!isAsciiDigit(s[i])) return null;
        const d: u64 = @as(u64, s[i] - '0');
        if (acc > (std.math.maxInt(u64) - d) / 10) return null;
        acc = acc * 10 + d;
        i += 1;
    }
    return acc;
}

fn isValidIdentChar(c: u8): bool {
    return (c >= '0' and c <= '9') or (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '-';
}

/// Parses a strict or v-prefixed SemVer 2.0 string (e.g. "1.2.3", "v12.2.3-beta.1+build.4").
pub fn parseSemVer(raw: []const u8): SemVer? {
    let s = trimAscii(raw);
    if (s.len == 0) return null;
    if (s[0] == 'v' or s[0] == 'V' or s[0] == '=') {
        s = trimAscii(s[1..]);
    }
    if (s.len == 0) return null;

    let build_part: []const u8 = "";
    if (plus := std.mem.indexOfScalar(u8, s, '+')) {
        build_part = s[plus + 1 ..];
        s = s[0..plus];
        if (build_part.len == 0) return null;
    }

    let pre_part: []const u8 = "";
    if (dash := std.mem.indexOfScalar(u8, s, '-')) {
        pre_part = s[dash + 1 ..];
        s = s[0..dash];
        if (pre_part.len == 0) return null;
    }

    const dot1 = std.mem.indexOfScalar(u8, s, '.') orelse return null;
    const rest1 = s[dot1 + 1 ..];
    const dot2 = std.mem.indexOfScalar(u8, rest1, '.') orelse return null;
    const maj_s = s[0..dot1];
    const min_s = rest1[0..dot2];
    const pat_s = rest1[dot2 + 1 ..];

    const maj = parseUintStrict(maj_s) orelse return null;
    const min = parseUintStrict(min_s) orelse return null;
    const pat = parseUintStrict(pat_s) orelse return null;

    let sv = SemVer.make(maj, min, pat);

    if (pre_part.len > 0) {
        let start: usize = 0;
        while (start <= pre_part.len) {
            let end = start;
            while (end < pre_part.len and pre_part[end] != '.') {
                if (!isValidIdentChar(pre_part[end])) return null;
                end += 1;
            }
            const seg = pre_part[start..end];
            if (seg.len == 0) return null;
            if (sv.prerelease_len < MAX_PRERELEASE_IDS) {
                let id = PrereleaseId{};
                if (num := parseUintStrict(seg)) {
                    id.is_numeric = true;
                    id.num = num;
                } else {
                    // Reject all-digit segments with leading zeros
                    let all_digits = true;
                    let k: usize = 0;
                    while (k < seg.len) {
                        if (!isAsciiDigit(seg[k])) {
                            all_digits = false;
                            break;
                        }
                        k += 1;
                    }
                    if (all_digits and seg.len > 1 and seg[0] == '0') return null;
                    id.is_numeric = false;
                    id.text.set(seg);
                }
                sv.prerelease[sv.prerelease_len] = id;
                sv.prerelease_len += 1;
            }
            if (end == pre_part.len) break;
            start = end + 1;
        }
    }

    if (build_part.len > 0) {
        let k: usize = 0;
        while (k < build_part.len) {
            const ch = build_part[k];
            if (!isValidIdentChar(ch) and ch != '.') return null;
            k += 1;
        }
        sv.build.set(build_part);
    }

    return sv;
}

/// Checks if a string is a valid SemVer 2.0 version.
pub fn isValidSemVer(raw: []const u8): bool {
    return parseSemVer(raw) != null;
}

/// Coerces a loose version string (e.g. "v2", "1.4", "foo 3.2.1-beta") to a SemVer.
pub fn coerceSemVer(raw: []const u8): SemVer? {
    let i: usize = 0;
    while (i < raw.len and !isAsciiDigit(raw[i])) {
        i += 1;
    }
    if (i >= raw.len) return null;

    let parts: [3]u64 = std.mem.zeroes([3]u64);
    let part_idx: usize = 0;
    while (i < raw.len and part_idx < 3) {
        const start = i;
        while (i < raw.len and isAsciiDigit(raw[i])) {
            i += 1;
        }
        if (i == start) break;
        const val = parseUintLoose(raw[start..i]) orelse return null;
        parts[part_idx] = val;
        part_idx += 1;
        if (i < raw.len and raw[i] == '.') {
            i += 1;
        } else {
            break;
        }
    }
    if (part_idx == 0) return null;
    return SemVer.make(parts[0], parts[1], parts[2]);
}

/// Compares two SemVer values according to SemVer 2.0 precedence (-1, 0, +1).
pub fn compareSemVer(a: SemVer, b: SemVer): i8 {
    if (a.major != b.major) return if (a.major < b.major) -1 else 1;
    if (a.minor != b.minor) return if (a.minor < b.minor) -1 else 1;
    if (a.patch != b.patch) return if (a.patch < b.patch) -1 else 1;

    if (a.prerelease_len == 0 and b.prerelease_len == 0) return 0;
    if (a.prerelease_len == 0) return 1;
    if (b.prerelease_len == 0) return -1;

    const min_len = if (a.prerelease_len < b.prerelease_len) a.prerelease_len else b.prerelease_len;
    let i: usize = 0;
    while (i < min_len) {
        const pa = a.prerelease[i];
        const pb = b.prerelease[i];
        if (pa.is_numeric and pb.is_numeric) {
            if (pa.num != pb.num) return if (pa.num < pb.num) -1 else 1;
        } else if (pa.is_numeric != pb.is_numeric) {
            return if (pa.is_numeric) -1 else 1;
        } else {
            const ord = std.mem.order(u8, pa.text.slice(), pb.text.slice());
            if (ord == .lt) return -1;
            if (ord == .gt) return 1;
        }
        i += 1;
    }
    if (a.prerelease_len != b.prerelease_len) {
        return if (a.prerelease_len < b.prerelease_len) -1 else 1;
    }
    return 0;
}

/// Compares two version strings. Returns 0 if either is invalid.
pub fn compareSemVerStr(a_str: []const u8, b_str: []const u8): i8 {
    const a = parseSemVer(a_str) orelse return 0;
    const b = parseSemVer(b_str) orelse return 0;
    return compareSemVer(a, b);
}

/// Increments a SemVer according to release type and optional prerelease identifier.
pub fn incSemVer(v: SemVer, release: ReleaseType, preid: []const u8): SemVer {
    let out = SemVer{
        .major = v.major,
        .minor = v.minor,
        .patch = v.patch,
        .prerelease = v.prerelease,
        .prerelease_len = v.prerelease_len,
        .valid = v.valid,
    };
    switch (release) {
        .major => {
            if (out.minor != 0 or out.patch != 0 or out.prerelease_len == 0) {
                out.major += 1;
            }
            out.minor = 0;
            out.patch = 0;
            out.prerelease_len = 0;
        },
        .minor => {
            if (out.patch != 0 or out.prerelease_len == 0) {
                out.minor += 1;
            }
            out.patch = 0;
            out.prerelease_len = 0;
        },
        .patch => {
            if (out.prerelease_len == 0) {
                out.patch += 1;
            }
            out.prerelease_len = 0;
        },
        .premajor => {
            out.major += 1;
            out.minor = 0;
            out.patch = 0;
            setPrerelease(&out, preid, 0);
        },
        .preminor => {
            out.minor += 1;
            out.patch = 0;
            setPrerelease(&out, preid, 0);
        },
        .prepatch => {
            out.patch += 1;
            setPrerelease(&out, preid, 0);
        },
        .prerelease => {
            if (out.prerelease_len == 0) {
                out.patch += 1;
                setPrerelease(&out, preid, 0);
            } else {
                // Find rightmost numeric prerelease identifier and increment it
                let bumped = false;
                let idx = out.prerelease_len;
                while (idx > 0) {
                    idx -= 1;
                    if (out.prerelease[idx].is_numeric) {
                        out.prerelease[idx].num += 1;
                        bumped = true;
                        break;
                    }
                }
                if (!bumped and out.prerelease_len < MAX_PRERELEASE_IDS) {
                    out.prerelease[out.prerelease_len] = PrereleaseId{ .is_numeric = true, .num = 0 };
                    out.prerelease_len += 1;
                }
            }
        },
    }
    return out;
}

fn setPrerelease(v: *SemVer, preid: []const u8, start_num: u64) {
    v.prerelease_len = 0;
    if (preid.len > 0) {
        let p0 = PrereleaseId{};
        p0.is_numeric = false;
        p0.text.set(preid);
        v.prerelease[0] = p0;
        v.prerelease[1] = PrereleaseId{ .is_numeric = true, .num = start_num };
        v.prerelease_len = 2;
    } else {
        v.prerelease[0] = PrereleaseId{ .is_numeric = true, .num = start_num };
        v.prerelease_len = 1;
    }
}

/// Returns the difference level between two SemVer values ("major", "minor", "patch", "prerelease", etc.).
pub fn diffSemVer(a: SemVer, b: SemVer): ([]const u8)? {
    if (compareSemVer(a, b) == 0) return null;
    const has_pre = a.hasPrerelease() or b.hasPrerelease();
    if (a.major != b.major) return if (has_pre) "premajor" else "major";
    if (a.minor != b.minor) return if (has_pre) "preminor" else "minor";
    if (a.patch != b.patch) return if (has_pre) "prepatch" else "patch";
    return "prerelease";
}

// ============================================================================
// SemVer Range Parser & Evaluator
// ============================================================================

pub enum ComparatorOp {
    any,
    eq,
    lt,
    lte,
    gt,
    gte,
}

pub struct Comparator {
    pub op: ComparatorOp = .any,
    pub version: SemVer = SemVer{},

    pub fn testVersion(v: SemVer): bool {
        if (_.op == .any) return true;
        const cmp = compareSemVer(v, _.version);
        return switch (_.op) {
            .any => true,
            .eq => cmp == 0,
            .lt => cmp < 0,
            .lte => cmp <= 0,
            .gt => cmp > 0,
            .gte => cmp >= 0,
        };
    }
}

pub struct ComparatorSet {
    pub items: [MAX_COMPARATORS_PER_SET]Comparator = std.mem.zeroes([MAX_COMPARATORS_PER_SET]Comparator),
    pub len: usize = 0,

    pub fn add(*_, comp: Comparator): bool {
        if (_.len >= MAX_COMPARATORS_PER_SET) return false;
        _.items[_.len] = comp;
        _.len += 1;
        return true;
    }

    pub fn matches(v: SemVer, include_prerelease: bool): bool {
        if (_.len == 0) return true;
        let i: usize = 0;
        while (i < _.len) {
            if (!_.items[i].testVersion(v)) return false;
            i += 1;
        }
        // SemVer prerelease matching rule: if v has prerelease and not include_prerelease,
        // at least one comparator in the set must share the same [major, minor, patch] and have a prerelease.
        if (v.hasPrerelease() and !include_prerelease) {
            let allowed = false;
            let j: usize = 0;
            while (j < _.len) {
                const c = _.items[j];
                if (c.op != .any and c.version.hasPrerelease() and
                    c.version.major == v.major and
                    c.version.minor == v.minor and
                    c.version.patch == v.patch)
                {
                    allowed = true;
                    break;
                }
                j += 1;
            }
            if (!allowed) return false;
        }
        return true;
    }
}

pub struct SemVerRange {
    pub sets: [MAX_COMPARATOR_SETS]ComparatorSet = std.mem.zeroes([MAX_COMPARATOR_SETS]ComparatorSet),
    pub set_len: usize = 0,
    pub valid: bool = false,

    pub fn matches(v: SemVer, include_prerelease: bool): bool {
        if (!_.valid or _.set_len == 0) return false;
        let i: usize = 0;
        while (i < _.set_len) {
            if (_.sets[i].matches(v, include_prerelease)) return true;
            i += 1;
        }
        return false;
    }
}

struct PartialVer {
    major: u64? = null,
    minor: u64? = null,
    patch: u64? = null,
    pre: []const u8 = "",
    valid: bool = false,
}

fn isWildcard(s: []const u8): bool {
    return s.len == 0 or std.mem.eql(u8, s, "*") or std.mem.eql(u8, s, "x") or std.mem.eql(u8, s, "X");
}

fn parsePartialVer(raw: []const u8): PartialVer {
    let s = trimAscii(raw);
    if (s.len > 0 and (s[0] == 'v' or s[0] == 'V')) s = s[1..];
    if (s.len == 0 or std.mem.eql(u8, s, "*") or std.mem.eql(u8, s, "x") or std.mem.eql(u8, s, "X")) {
        return PartialVer{ .valid = true };
    }
    if (plus := std.mem.indexOfScalar(u8, s, '+')) {
        s = s[0..plus];
    }
    let pre: []const u8 = "";
    if (dash := std.mem.indexOfScalar(u8, s, '-')) {
        pre = s[dash + 1 ..];
        s = s[0..dash];
    }

    let pv = PartialVer{};
    let parts: [3][]const u8 = std.mem.zeroes([3][]const u8);
    let count: usize = 0;
    let start: usize = 0;
    while (start <= s.len and count < 3) {
        let end = start;
        while (end < s.len and s[end] != '.') {
            end += 1;
        }
        parts[count] = s[start..end];
        count += 1;
        if (end == s.len) break;
        start = end + 1;
    }
    if (count == 0) return pv;

    if (!isWildcard(parts[0])) {
        pv.major = parseUintLoose(parts[0]) orelse return pv;
    }
    if (count >= 2 and !isWildcard(parts[1])) {
        pv.minor = parseUintLoose(parts[1]) orelse return pv;
    }
    if (count >= 3 and !isWildcard(parts[2])) {
        pv.patch = parseUintLoose(parts[2]) orelse return pv;
    }
    pv.pre = pre;
    pv.valid = true;
    return pv;
}

fn partialToSemVer(pv: PartialVer): SemVer {
    let sv = SemVer.make(pv.major orelse 0, pv.minor orelse 0, pv.patch orelse 0);
    if (pv.pre.len > 0) {
        let full = SmallStr{};
        sv.format(&full);
        full.appendByte('-');
        full.append(pv.pre);
        if (parsed := parseSemVer(full.slice())) {
            return parsed;
        }
    }
    return sv;
}

fn expandTokenIntoSet(tok: []const u8, set: *ComparatorSet): bool {
    const s = trimAscii(tok);
    if (s.len == 0 or std.mem.eql(u8, s, "*") or std.mem.eql(u8, s, "x") or std.mem.eql(u8, s, "X")) {
        return set.add(Comparator{ .op = .any });
    }

    // Caret range: ^1.2.3, ^0.2.3, ^0.0.3, ^1.2, ^1
    if (s[0] == '^') {
        const pv = parsePartialVer(s[1..]);
        if (!pv.valid) return false;
        const maj = pv.major orelse return set.add(Comparator{ .op = .any });
        const lower = partialToSemVer(pv);
        if (!set.add(Comparator{ .op = .gte, .version = lower })) return false;
        let upper = SemVer.make(0, 0, 0);
        if (maj > 0) {
            upper = SemVer.make(maj + 1, 0, 0);
        } else if (min := pv.minor) {
            if (min > 0) {
                upper = SemVer.make(0, min + 1, 0);
            } else if (pat := pv.patch) {
                upper = SemVer.make(0, 0, pat + 1);
            } else {
                upper = SemVer.make(0, 1, 0);
            }
        } else {
            upper = SemVer.make(1, 0, 0);
        }
        return set.add(Comparator{ .op = .lt, .version = upper });
    }

    // Tilde range: ~1.2.3 -> >=1.2.3 <1.3.0; ~1 -> >=1.0.0 <2.0.0
    if (s[0] == '~') {
        let rest = s[1..];
        if (rest.len > 0 and rest[0] == '>') rest = rest[1..];
        const pv = parsePartialVer(rest);
        if (!pv.valid) return false;
        const maj = pv.major orelse return set.add(Comparator{ .op = .any });
        const lower = partialToSemVer(pv);
        if (!set.add(Comparator{ .op = .gte, .version = lower })) return false;
        let upper = SemVer.make(maj + 1, 0, 0);
        if (min := pv.minor) {
            upper = SemVer.make(maj, min + 1, 0);
        }
        return set.add(Comparator{ .op = .lt, .version = upper });
    }

    // Explicit comparison operators
    if (std.mem.startsWith(u8, s, ">=")) {
        const pv = parsePartialVer(s[2..]);
        if (!pv.valid) return false;
        return set.add(Comparator{ .op = .gte, .version = partialToSemVer(pv) });
    }
    if (std.mem.startsWith(u8, s, "<=")) {
        const pv = parsePartialVer(s[2..]);
        if (!pv.valid) return false;
        if (pv.major != null and pv.minor == null) {
            return set.add(Comparator{ .op = .lt, .version = SemVer.make((pv.major orelse 0) + 1, 0, 0) });
        }
        if (pv.major != null and pv.minor != null and pv.patch == null) {
            return set.add(Comparator{ .op = .lt, .version = SemVer.make(pv.major orelse 0, (pv.minor orelse 0) + 1, 0) });
        }
        return set.add(Comparator{ .op = .lte, .version = partialToSemVer(pv) });
    }
    if (s[0] == '>') {
        const pv = parsePartialVer(s[1..]);
        if (!pv.valid) return false;
        if (pv.major != null and pv.minor == null) {
            return set.add(Comparator{ .op = .gte, .version = SemVer.make((pv.major orelse 0) + 1, 0, 0) });
        }
        if (pv.major != null and pv.minor != null and pv.patch == null) {
            return set.add(Comparator{ .op = .gte, .version = SemVer.make(pv.major orelse 0, (pv.minor orelse 0) + 1, 0) });
        }
        return set.add(Comparator{ .op = .gt, .version = partialToSemVer(pv) });
    }
    if (s[0] == '<') {
        const pv = parsePartialVer(s[1..]);
        if (!pv.valid) return false;
        return set.add(Comparator{ .op = .lt, .version = partialToSemVer(pv) });
    }
    if (s[0] == '=') {
        const pv = parsePartialVer(s[1..]);
        if (!pv.valid) return false;
        return expandPlainPartial(pv, set);
    }

    const pv = parsePartialVer(s);
    if (!pv.valid) return false;
    return expandPlainPartial(pv, set);
}

fn expandPlainPartial(pv: PartialVer, set: *ComparatorSet): bool {
    const maj = pv.major orelse return set.add(Comparator{ .op = .any });
    if (pv.minor == null) {
        if (!set.add(Comparator{ .op = .gte, .version = SemVer.make(maj, 0, 0) })) return false;
        return set.add(Comparator{ .op = .lt, .version = SemVer.make(maj + 1, 0, 0) });
    }
    const min = pv.minor orelse 0;
    if (pv.patch == null) {
        if (!set.add(Comparator{ .op = .gte, .version = SemVer.make(maj, min, 0) })) return false;
        return set.add(Comparator{ .op = .lt, .version = SemVer.make(maj, min + 1, 0) });
    }
    return set.add(Comparator{ .op = .eq, .version = partialToSemVer(pv) });
}

fn parseComparatorSet(raw: []const u8): ComparatorSet? {
    const s = trimAscii(raw);
    let set = ComparatorSet{};
    if (s.len == 0 or std.mem.eql(u8, s, "*")) {
        * = set.add(Comparator{ .op = .any });
        return set;
    }

    // Handle hyphen range: "1.2.3 - 2.3.4"
    if (sep := std.mem.indexOf(u8, s, " - ")) {
        const left = trimAscii(s[0..sep]);
        const right = trimAscii(s[sep + 3 ..]);
        const pl = parsePartialVer(left);
        const pr = parsePartialVer(right);
        if (!pl.valid or !pr.valid) return null;
        if (!set.add(Comparator{ .op = .gte, .version = partialToSemVer(pl) })) return null;
        if (pr.major != null and pr.minor == null) {
            if (!set.add(Comparator{ .op = .lt, .version = SemVer.make((pr.major orelse 0) + 1, 0, 0) })) return null;
        } else if (pr.major != null and pr.minor != null and pr.patch == null) {
            if (!set.add(Comparator{ .op = .lt, .version = SemVer.make(pr.major orelse 0, (pr.minor orelse 0) + 1, 0) })) return null;
        } else {
            if (!set.add(Comparator{ .op = .lte, .version = partialToSemVer(pr) })) return null;
        }
        return set;
    }

    // Split whitespace-separated comparator tokens, merging standalone operators like ">= 1.0.0"
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len and (s[i] == ' ' or s[i] == '\t')) i += 1;
        if (i >= s.len) break;
        const start = i;
        while (i < s.len and s[i] != ' ' and s[i] != '\t') i += 1;
        const tok = s[start..i];
        if (std.mem.eql(u8, tok, ">") or std.mem.eql(u8, tok, ">=") or
            std.mem.eql(u8, tok, "<") or std.mem.eql(u8, tok, "<=") or
            std.mem.eql(u8, tok, "=") or std.mem.eql(u8, tok, "^") or std.mem.eql(u8, tok, "~"))
        {
            while (i < s.len and (s[i] == ' ' or s[i] == '\t')) i += 1;
            const vstart = i;
            while (i < s.len and s[i] != ' ' and s[i] != '\t') i += 1;
            let combined = SmallStr{};
            combined.append(tok);
            combined.append(s[vstart..i]);
            if (!expandTokenIntoSet(combined.slice(), &set)) return null;
        } else {
            if (!expandTokenIntoSet(tok, &set)) return null;
        }
    }
    if (set.len == 0) return null;
    return set;
}

/// Parses a full npm SemVer range string (with `||`, `^`, `~`, `x`, `*`, `-`, comparators).
pub fn parseRange(raw: []const u8): SemVerRange? {
    const s = trimAscii(raw);
    let range = SemVerRange{};
    if (s.len == 0 or std.mem.eql(u8, s, "*")) {
        let set = ComparatorSet{};
        * = set.add(Comparator{ .op = .any });
        range.sets[0] = set;
        range.set_len = 1;
        range.valid = true;
        return range;
    }

    let start: usize = 0;
    while (start <= s.len) {
        let end = s.len;
        if (bar := std.mem.indexOfPos(u8, s, start, "||")) {
            end = bar;
        }
        const chunk = trimAscii(s[start..end]);
        const set = parseComparatorSet(chunk) orelse return null;
        if (range.set_len < MAX_COMPARATOR_SETS) {
            range.sets[range.set_len] = set;
            range.set_len += 1;
        }
        if (end == s.len) break;
        start = end + 2;
    }
    if (range.set_len == 0) return null;
    range.valid = true;
    return range;
}

/// Checks whether a SemVer version string satisfies a range string.
pub fn satisfies(version_str: []const u8, range_str: []const u8): bool {
    const v = parseSemVer(version_str) orelse return false;
    const r = parseRange(range_str) orelse return false;
    return r.matches(v, false);
}

/// Checks whether a SemVer version string satisfies a range, optionally including prereleases.
pub fn satisfiesWithPre(version_str: []const u8, range_str: []const u8, include_pre: bool): bool {
    const v = parseSemVer(version_str) orelse return false;
    const r = parseRange(range_str) orelse return false;
    return r.matches(v, include_pre);
}

/// Returns whether a range string is syntactically valid.
pub fn isValidRange(range_str: []const u8): bool {
    return parseRange(range_str) != null;
}

/// Selects the highest version from `versions` satisfying `range_str`.
pub fn maxSatisfying(versions: []const []const u8, range_str: []const u8): ([]const u8)? {
    const r = parseRange(range_str) orelse return null;
    let best_idx: usize? = null;
    let best_ver = SemVer{};
    let i: usize = 0;
    while (i < versions.len) {
        if (v := parseSemVer(versions[i])) {
            if (r.matches(v, false)) {
                if (best_idx == null or compareSemVer(v, best_ver) > 0) {
                    best_idx = i;
                    best_ver = v;
                }
            }
        }
        i += 1;
    }
    if (idx := best_idx) return versions[idx];
    return null;
}

/// Selects the lowest version from `versions` satisfying `range_str`.
pub fn minSatisfying(versions: []const []const u8, range_str: []const u8): ([]const u8)? {
    const r = parseRange(range_str) orelse return null;
    let best_idx: usize? = null;
    let best_ver = SemVer{};
    let i: usize = 0;
    while (i < versions.len) {
        if (v := parseSemVer(versions[i])) {
            if (r.matches(v, false)) {
                if (best_idx == null or compareSemVer(v, best_ver) < 0) {
                    best_idx = i;
                    best_ver = v;
                }
            }
        }
        i += 1;
    }
    if (idx := best_idx) return versions[idx];
    return null;
}

/// Computes an approximate minimum version that could satisfy `range_str`.
pub fn minVersion(range_str: []const u8): SemVer? {
    const r = parseRange(range_str) orelse return null;
    let best: SemVer? = null;
    let s_idx: usize = 0;
    while (s_idx < r.set_len) {
        let candidate = SemVer.make(0, 0, 0);
        const set = r.sets[s_idx];
        let c_idx: usize = 0;
        while (c_idx < set.len) {
            const c = set.items[c_idx];
            if (c.op == .eq or c.op == .gte) {
                if (compareSemVer(c.version, candidate) > 0) candidate = c.version;
            } else if (c.op == .gt) {
                let bumped = c.version;
                bumped.patch += 1;
                if (compareSemVer(bumped, candidate) > 0) candidate = bumped;
            }
            c_idx += 1;
        }
        if (set.matches(candidate, true)) {
            if (b := best) {
                if (compareSemVer(candidate, b) < 0) best = candidate;
            } else {
                best = candidate;
            }
        }
        s_idx += 1;
    }
    return best;
}

/// Checks whether two ranges intersect (share at least one satisfying version).
pub fn rangesIntersect(range_a: []const u8, range_b: []const u8): bool {
    const ra = parseRange(range_a) orelse return false;
    const rb = parseRange(range_b) orelse return false;
    // Test candidate boundary points from both ranges
    if (va := minVersion(range_a)) {
        if (rb.matches(va, true)) return true;
    }
    if (vb := minVersion(range_b)) {
        if (ra.matches(vb, true)) return true;
    }
    let i: usize = 0;
    while (i < ra.set_len) {
        let j: usize = 0;
        while (j < ra.sets[i].len) {
            const v = ra.sets[i].items[j].version;
            if (v.valid and ra.matches(v, true) and rb.matches(v, true)) return true;
            j += 1;
        }
        i += 1;
    }
    let k: usize = 0;
    while (k < rb.set_len) {
        let m: usize = 0;
        while (m < rb.sets[k].len) {
            const v = rb.sets[k].items[m].version;
            if (v.valid and ra.matches(v, true) and rb.matches(v, true)) return true;
            m += 1;
        }
        k += 1;
    }
    return false;
}
