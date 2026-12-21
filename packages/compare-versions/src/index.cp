// Source: npm/compare-versions@6.1.1 (https://github.com/omichelsen/compare-versions, MIT) | Upstream LOC: 245 -> CP LOC: 277 (113.1%)

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const CompareError = error{ InvalidSemver, InvalidOperator, OutOfMemory };
pub const ALLOWED_OPERATORS: [6][]const u8 = [">", ">=", "=", "<=", "<", "!="];

pub fn parseCompareOperator(op: []const u8) -> !CompareOperator {
    if (std.mem.eql(u8, op, ">")) return CompareOperator.Gt;
    if (std.mem.eql(u8, op, ">=")) return CompareOperator.Gte;
    if (std.mem.eql(u8, op, "=")) return CompareOperator.Eq;
    if (std.mem.eql(u8, op, "<")) return CompareOperator.Lt;
    if (std.mem.eql(u8, op, "<=")) return CompareOperator.Lte;
    if (std.mem.eql(u8, op, "!=")) return CompareOperator.Neq;
    return CompareError.InvalidOperator;
}

pub enum CompareOperator {
    Gt, Gte, Eq, Lt, Lte, Neq,
    pub static fn fromString(op: []const u8) -> !CompareOperator { return parseCompareOperator(op); }
    pub fn toString() -> []const u8 {
        return switch (_) { .Gt => ">", .Gte => ">=", .Eq => "=", .Lt => "<", .Lte => "<=", .Neq => "!=" };
    }
    pub fn matches(res: i8) -> bool {
        return switch (_) { .Gt => res == 1, .Gte => res >= 0, .Eq => res == 0, .Lte => res <= 0, .Lt => res == -1, .Neq => res != 0 };
    }
}

pub struct ParsedSemver { pub major: []const u8, pub minor: ([]const u8)?, pub patch: ([]const u8)?, pub fourth: ([]const u8)?, pub prerelease: ([]const u8)? }

fn isIdentChar(c: u8) -> bool { return std.ascii.isAlphanumeric(c) or c == '-'; }
fn isPrefixChar(c: u8) -> bool { return std.mem.indexOfScalar(u8, "vV^~<>=", c) != null; }
fn isWildcardChar(c: u8) -> bool { return c == 'x' or c == 'X' or c == '*'; }
fn isWildcard(s: []const u8) -> bool { return s.len == 1 and isWildcardChar(s[0]); }

fn parseIdentList(s: []const u8, start: usize) -> usize? {
    if (start >= s.len or !isIdentChar(s[start])) return null;
    let i: usize = start;
    while (i < s.len and isIdentChar(s[i])) {
        while (i < s.len and isIdentChar(s[i])) { i += 1; }
        if (i < s.len and s[i] == '.') {
            if (i + 1 >= s.len or !isIdentChar(s[i + 1])) return null;
            i += 1;
        } else { break; }
    }
    return i;
}

fn parseNumOrWildcard(s: []const u8, start: usize) -> usize? {
    if (start >= s.len) return null;
    if (isWildcardChar(s[start])) return start + 1;
    if (!std.ascii.isDigit(s[start])) return null;
    let i: usize = start;
    while (i < s.len and std.ascii.isDigit(s[i])) { i += 1; }
    return i;
}

/// Match `semver` regex from `src/utils.ts`.
fn matchSemver(version: []const u8) -> ParsedSemver? {
    let i: usize = 0;
    while (i < version.len and isPrefixChar(version[i])) { i += 1; }
    if (i >= version.len or !std.ascii.isDigit(version[i])) return null;
    const major_start = i;
    while (i < version.len and std.ascii.isDigit(version[i])) { i += 1; }
    const major = version[major_start..i];
    let minor: ([]const u8)? = null; let patch: ([]const u8)? = null; let fourth: ([]const u8)? = null; let prerelease: ([]const u8)? = null;
    if (i < version.len) {
        if (version[i] != '.') return null;
        const minor_end = parseNumOrWildcard(version, i + 1) orelse return null;
        minor = version[i + 1 .. minor_end]; i = minor_end;
        if (i < version.len) {
            if (version[i] != '.') return null;
            const patch_end = parseNumOrWildcard(version, i + 1) orelse return null;
            patch = version[i + 1 .. patch_end]; i = patch_end;
            if (i < version.len and version[i] == '.') {
                const fourth_end = parseNumOrWildcard(version, i + 1) orelse return null;
                fourth = version[i + 1 .. fourth_end]; i = fourth_end;
            }
            if (i < version.len and version[i] == '-') {
                const pre_end = parseIdentList(version, i + 1) orelse return null;
                prerelease = version[i + 1 .. pre_end]; i = pre_end;
            }
            if (i < version.len and version[i] == '+') { i = parseIdentList(version, i + 1) orelse return null; }
        }
    }
    if (i != version.len) return null;
    return ParsedSemver{ .major = major, .minor = minor, .patch = patch, .fourth = fourth, .prerelease = prerelease };
}

pub fn validateAndParse(version: []const u8) -> !ParsedSemver {
    return matchSemver(version) orelse CompareError.InvalidSemver;
}

fn tryParseJsInt(v: []const u8) -> i64? {
    let i: usize = 0;
    while (i < v.len and std.ascii.isWhitespace(v[i])) { i += 1; }
    if (i >= v.len) return null;
    let neg = false;
    if (v[i] == '-') { neg = true; i += 1; } else if (v[i] == '+') { i += 1; }
    if (i >= v.len or !std.ascii.isDigit(v[i])) return null;
    let acc: i64 = 0;
    while (i < v.len and std.ascii.isDigit(v[i])) {
        acc = acc * 10 + @as(i64, @intCast(v[i] - '0'));
        i += 1;
    }
    return if (neg) -acc else acc;
}

fn compareStrings(a: []const u8, b: []const u8) -> i8 {
    if (isWildcard(a) or isWildcard(b)) return 0;
    const ap = tryParseJsInt(a);
    const bp = tryParseJsInt(b);
    if (av := ap) {
        if (bv := bp) {
            return if (av > bv) 1 else if (av < bv) -1 else 0;
        }
    }
    let buf_a: [32]u8 = undefined;
    let buf_b: [32]u8 = undefined;
    const sa = if (av := ap) (std.fmt.bufPrint(&buf_a, "{d}", .{av}) catch a) else a;
    const sb = if (bv := bp) (std.fmt.bufPrint(&buf_b, "{d}", .{bv}) catch b) else b;
    return switch (std.mem.order(u8, sa, sb)) { .lt => -1, .eq => 0, .gt => 1 };
}

pub fn compareSegments(a: []const []const u8, b: []const []const u8) -> i8 {
    const max_len = if (a.len > b.len) a.len else b.len;
    let i: usize = 0;
    while (i < max_len) {
        const sa = if (i < a.len and a[i].len > 0) a[i] else "0";
        const sb = if (i < b.len and b[i].len > 0) b[i] else "0";
        const r = compareStrings(sa, sb);
        if (r != 0) return r;
        i += 1;
    }
    return 0;
}

fn comparePrereleaseStrings(p1: []const u8, p2: []const u8) -> i8 {
    let it1 = std.mem.splitScalar(u8, p1, '.');
    let it2 = std.mem.splitScalar(u8, p2, '.');
    while (true) {
        const s1 = it1.next();
        const s2 = it2.next();
        if (s1 == null and s2 == null) return 0;
        const a_raw = s1 orelse "0";
        const b_raw = s2 orelse "0";
        const r = compareStrings(if (a_raw.len > 0) a_raw else "0", if (b_raw.len > 0) b_raw else "0");
        if (r != 0) return r;
    }
}

/// Compare semver version strings to find greater (`1`), equal (`0`), or lesser (`-1`).
pub fn compareVersions(v1: []const u8, v2: []const u8) -> !i8 {
    const n1 = try validateAndParse(v1);
    const n2 = try validateAndParse(v2);
    const segs1: [4][]const u8 = [n1.major, n1.minor orelse "0", n1.patch orelse "0", n1.fourth orelse "0"];
    const segs2: [4][]const u8 = [n2.major, n2.minor orelse "0", n2.patch orelse "0", n2.fourth orelse "0"];
    const r = compareSegments(&segs1, &segs2);
    if (r != 0) return r;
    if (p1 := n1.prerelease) {
        return if (p2 := n2.prerelease) comparePrereleaseStrings(p1, p2) else -1;
    }
    return if (n2.prerelease != null) 1 else 0;
}

pub fn compare(v1: []const u8, v2: []const u8, operator: []const u8) -> !bool {
    return compareOp(v1, v2, try parseCompareOperator(operator));
}

pub fn compareOp(v1: []const u8, v2: []const u8, operator: CompareOperator) -> !bool {
    return operator.matches(try compareVersions(v1, v2));
}

fn cleanRangeWhitespace(allocator: std.mem.Allocator, range: []const u8) -> ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < range.len) {
        if (range[i] == '<' or range[i] == '>' or range[i] == '=') {
            while (i < range.len and (range[i] == '<' or range[i] == '>' or range[i] == '=')) {
                try out.appendByte(range[i]);
                i += 1;
            }
            while (i < range.len and std.ascii.isWhitespace(range[i])) { i += 1; }
        } else {
            try out.appendByte(range[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice();
}

/// Match npm semver version range (`||`, hyphen, AND comparators, `^`, `~`, wildcards, operators).
pub fn satisfies(allocator: std.mem.Allocator, version: []const u8, range: []const u8) -> !bool {
    const cleaned = try cleanRangeWhitespace(allocator, range);
    defer { unsafe { allocator.free(cleaned); } }

    if (std.mem.indexOf(u8, cleaned, "||") != null) {
        let it = std.mem.splitSequence(u8, cleaned, "||");
        while (part := it.next()) { if (try satisfies(allocator, version, part)) return true; }
        return false;
    }
    if (sep_idx := std.mem.indexOf(u8, cleaned, " - ")) {
        const combined = try std.fmt.allocPrint(allocator, ">={s} <={s}", .{ cleaned[0..sep_idx], cleaned[sep_idx + 3 ..] });
        defer { unsafe { allocator.free(combined); } }
        return satisfies(allocator, version, combined);
    }
    if (std.mem.indexOfScalar(u8, cleaned, ' ') != null) {
        let it = std.mem.tokenizeAny(u8, std.mem.trim(u8, cleaned, " \t\n\r"), " \t\n\r");
        let saw_any = false;
        while (part := it.next()) {
            saw_any = true;
            if (!(try satisfies(allocator, version, part))) return false;
        }
        if (saw_any) return true;
    }

    let op_end: usize = 0;
    while (op_end < cleaned.len and std.mem.indexOfScalar(u8, "<>=~^", cleaned[op_end]) != null) { op_end += 1; }
    const op = if (op_end > 0) cleaned[0..op_end] else "=";
    if (!std.mem.eql(u8, op, "^") and !std.mem.eql(u8, op, "~")) { return compare(version, cleaned, op); }

    const pv = try validateAndParse(version);
    const pr = try validateAndParse(cleaned);
    const v: [3][]const u8 = [pv.major, pv.minor orelse "0", pv.patch orelse "0"];
    const r: [3][]const u8 = [pr.major, pr.minor orelse "x", pr.patch orelse "x"];
    if (rp := pr.prerelease) {
        const vp = pv.prerelease orelse return false;
        if (compareSegments(&v, &r) != 0 or comparePrereleaseStrings(vp, rp) == -1) return false;
    }
    let non_zero: usize = 0;
    for (idx of 0..3) { if (!std.mem.eql(u8, r[idx], "0")) { non_zero = @as(usize, @intCast(idx)) + 1; break; } }
    const split_i: usize = if (std.mem.eql(u8, op, "~")) 2 else if (non_zero > 1) non_zero else 1;
    return compareSegments(v[0..split_i], r[0..split_i]) == 0 and compareSegments(v[split_i..3], r[split_i..3]) != -1;
}

pub fn validate(version: []const u8) -> bool {
    return version.len > 0 and (version[0] == 'v' or std.ascii.isDigit(version[0])) and matchSemver(version) != null;
}

fn parseStrictNum(s: []const u8, start: usize) -> usize? {
    if (start >= s.len or !std.ascii.isDigit(s[start])) return null;
    if (s[start] == '0') return start + 1;
    let i: usize = start + 1;
    while (i < s.len and std.ascii.isDigit(s[i])) { i += 1; }
    return i;
}

fn parseStrictPrereleaseIdent(s: []const u8, start: usize) -> usize? {
    if (start >= s.len or !isIdentChar(s[start])) return null;
    let i: usize = start;
    let has_non_digit = false;
    while (i < s.len and isIdentChar(s[i])) {
        if (!std.ascii.isDigit(s[i])) has_non_digit = true;
        i += 1;
    }
    if (!has_non_digit and i - start > 1 and s[start] == '0') return null;
    return i;
}

/// Validate semver version strings strictly per semver.org 2.0.0.
pub fn validateStrict(version: []const u8) -> bool {
    let i: usize = parseStrictNum(version, 0) orelse return false;
    if (i >= version.len or version[i] != '.') return false;
    i = parseStrictNum(version, i + 1) orelse return false;
    if (i >= version.len or version[i] != '.') return false;
    i = parseStrictNum(version, i + 1) orelse return false;
    if (i < version.len and version[i] == '-') {
        i += 1;
        while (true) {
            i = parseStrictPrereleaseIdent(version, i) orelse return false;
            if (i < version.len and version[i] == '.') { i += 1; } else { break; }
        }
    }
    if (i < version.len and version[i] == '+') { i = parseIdentList(version, i + 1) orelse return false; }
    return i == version.len;
}
