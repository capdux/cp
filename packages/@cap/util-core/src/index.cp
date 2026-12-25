// Source: Absorbed from _ref/opencode/packages/util/src/** @ f31f18c8 | Synced: 2026-12-26
// CP-Adaptation: Reuses cap:col (OwnedBytes, ManagedVec, ManagedStringMap), cap:fs & cap:crypto replacing Node/Effect utils
// Upstream-Candidate: yes -> @cap/opencode-util-core
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations) for Dux / Capdux Container runtimes.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import * as capfs from "cap:fs";
import { sha1Raw, sha256Raw, randomUUIDInto, fillRandom } from "cap:crypto";

// ============================================================================
// Constants, Errors & Internal Helpers
// ============================================================================

pub const MAX_LINE_NUMBER: u32 = 1_000_000;
pub const DEFAULT_SAMPLED_CHECKSUM_LIMIT: usize = 500_000;
pub const SAMPLED_CHUNK_SIZE: usize = 4096;
pub const DEFAULT_FLOCK_STALE_MS: i64 = 60_000;
pub const DEFAULT_FLOCK_TIMEOUT_MS: i64 = 5 * 60_000;

pub err UtilCoreError {
    OutOfMemory,
    InvalidArgument,
    InvalidBase64,
    InvalidPath,
    LockBusy,
    LockNotOwned,
    QueueFull,
    IoFailed,
}

pub type OwnedBytesVec = ManagedVec<OwnedBytes>;
pub type SessionMentionVec = ManagedVec<SessionMentionMatch>;
type FlockEntryVec = ManagedVec<FlockEntry>;

fn asciiLower(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }
fn isAsciiAlpha(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
fn isAsciiDigit(c: u8): bool { return c >= '0' && c <= '9'; }
fn isAsciiAlphaNum(c: u8): bool { return isAsciiAlpha(c) || isAsciiDigit(c); }
fn isWordChar(c: u8): bool { return isAsciiAlphaNum(c) || c == '_'; }

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (asciiLower(a[i]) != asciiLower(b[i])) return false; }
    return true;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    return haystack.len >= prefix.len && eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len + 1;
    while (i < limit) : (i += 1) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn appendStr(out: *OwnedBytes, s: []const u8): void ! UtilCoreError {
    out.appendSlice(s) catch return UtilCoreError.OutOfMemory;
}

fn appendByte(out: *OwnedBytes, b: u8): void ! UtilCoreError {
    out.appendByte(b) catch return UtilCoreError.OutOfMemory;
}

fn appendU64(out: *OwnedBytes, val: u64): void ! UtilCoreError {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return UtilCoreError.InvalidArgument;
    try appendStr(out, s);
}

fn appendHexBytes(out: *OwnedBytes, bytes: []const u8): void ! UtilCoreError {
    const digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        try appendByte(out, digits[(bytes[i] >> 4) & 0x0f]);
        try appendByte(out, digits[bytes[i] & 0x0f]);
    }
}

fn cloneOwned(alloc: std.mem.Allocator, s: []const u8): OwnedBytes ! UtilCoreError {
    return OwnedBytes.fromSlice(alloc, s) catch return UtilCoreError.OutOfMemory;
}

pub fn deinitBytesVec(vec: *OwnedBytesVec) {
    let items = vec.asMutSlice();
    let i: usize = 0;
    while (i < items.len) : (i += 1) { items[i].deinit(); }
    vec.deinit();
}

// ============================================================================
// 1. Path, Machine Path & Line Range Utilities (path.ts)
// ============================================================================

pub fn getFilename(path: []const u8): []const u8 {
    if (path.len == 0) return "";
    let end = path.len;
    while (end > 0 && (path[end - 1] == '/' || path[end - 1] == '\\')) : (end -= 1) {}
    const trimmed = path[0..end];
    if (trimmed.len == 0) return "";
    let i = trimmed.len;
    while (i > 0) : (i -= 1) {
        if (trimmed[i - 1] == '/' || trimmed[i - 1] == '\\') return trimmed[i..];
    }
    return trimmed;
}

pub fn getDirectory(alloc: std.mem.Allocator, path: []const u8): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (path.len == 0) return out;
    let end = path.len;
    while (end > 0 && (path[end - 1] == '/' || path[end - 1] == '\\')) : (end -= 1) {}
    const trimmed = path[0..end];
    let last_sep: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        if (trimmed[i] == '/' || trimmed[i] == '\\') { last_sep = i; found = true; }
    }
    if (!found) { try appendByte(&out, '/'); return out; }
    let j: usize = 0;
    while (j < last_sep) : (j += 1) { try appendByte(&out, if (trimmed[j] == '\\') '/' else trimmed[j]); }
    try appendByte(&out, '/');
    return out;
}

pub fn getFilenameTruncated(alloc: std.mem.Allocator, path: []const u8, max_length: usize): OwnedBytes ! UtilCoreError {
    const filename = getFilename(path);
    if (filename.len <= max_length) return cloneOwned(alloc, filename);
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (max_length == 0) return out;
    let last_dot: usize = 0;
    let has_dot = false;
    let i: usize = 0;
    while (i < filename.len) : (i += 1) { if (filename[i] == '.') { last_dot = i; has_dot = true; } }
    const ext = if (has_dot && last_dot > 0) filename[last_dot..] else "";
    if (max_length <= ext.len + 1) {
        try appendStr(&out, filename[0 .. max_length - 1]);
        try appendStr(&out, "\xe2\x80\xa6");
        return out;
    }
    try appendStr(&out, filename[0 .. max_length - ext.len - 1]);
    try appendStr(&out, "\xe2\x80\xa6");
    try appendStr(&out, ext);
    return out;
}

pub fn truncateMiddle(alloc: std.mem.Allocator, text: []const u8, max_length: usize): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (max_length == 0) return out;
    if (text.len <= max_length) { try appendStr(&out, text); return out; }
    const available = max_length - 1;
    const start_len = (available + 1) / 2;
    const end_len = available / 2;
    try appendStr(&out, text[0..start_len]);
    try appendStr(&out, "\xe2\x80\xa6");
    if (end_len > 0) try appendStr(&out, text[text.len - end_len ..]);
    return out;
}

fn isDrivePrefix(s: []const u8): bool { return s.len == 2 && isAsciiAlpha(s[0]) && s[1] == ':'; }
fn isWindowsPath(s: []const u8): bool { return (s.len >= 2 && s[1] == ':') || (s.len >= 2 && s[0] == '\\' && s[1] == '\\'); }

pub fn comparablePath(alloc: std.mem.Allocator, path: []const u8): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    const win = isWindowsPath(path);
    let i: usize = 0;
    while (i < path.len) : (i += 1) { try appendByte(&out, if (win && path[i] == '\\') '/' else path[i]); }
    const slice = out.asSlice();
    let end = slice.len;
    while (end > 0 && slice[end - 1] == '/') : (end -= 1) {}
    if (end == 0 && slice.len > 0 && slice[0] == '/') {
        out.clear();
        try appendByte(&out, '/');
        return out;
    }
    if (end < slice.len) {
        let trimmed = try cloneOwned(alloc, slice[0..end]);
        errdefer trimmed.deinit();
        if (isDrivePrefix(trimmed.asSlice())) try appendByte(&trimmed, '/');
        out.deinit();
        return trimmed;
    }
    if (isDrivePrefix(out.asSlice())) try appendByte(&out, '/');
    return out;
}

pub fn comparablePathKey(alloc: std.mem.Allocator, path: []const u8): OwnedBytes ! UtilCoreError {
    let key = try comparablePath(alloc, path);
    errdefer key.deinit();
    const s = key.asSlice();
    const ci = (s.len >= 3 && isAsciiAlpha(s[0]) && s[1] == ':' && s[2] == '/') || (s.len >= 2 && s[0] == '/' && s[1] == '/');
    if (ci) {
        let mut_s = key.asMutSlice();
        let i: usize = 0;
        while (i < mut_s.len) : (i += 1) { mut_s[i] = asciiLower(mut_s[i]); }
    }
    return key;
}

pub fn containsDirectory(alloc: std.mem.Allocator, parent: []const u8, child: []const u8): bool ! UtilCoreError {
    let root = try comparablePathKey(alloc, parent);
    defer root.deinit();
    let target = try comparablePathKey(alloc, child);
    defer target.deinit();
    const rs = root.asSlice();
    const ts = target.asSlice();
    if (std.mem.eql(u8, ts, rs)) return true;
    if (rs.len > 0 && rs[rs.len - 1] == '/') return std.mem.startsWith(u8, ts, rs);
    return ts.len > rs.len && std.mem.startsWith(u8, ts, rs) && ts[rs.len] == '/';
}

pub fn sameDirectory(alloc: std.mem.Allocator, a: []const u8, b: []const u8): bool ! UtilCoreError {
    return (try containsDirectory(alloc, a, b)) && (try containsDirectory(alloc, b, a));
}

pub struct MachinePath {
    pub machine: []const u8,
    pub path: []const u8,
}

fn isValidMachineName(s: []const u8): bool {
    if (s.len < 2 || s.len > 63 || s[0] < 'a' || s[0] > 'z') return false;
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (!((c >= 'a' && c <= 'z') || isAsciiDigit(c) || c == '-')) return false;
    }
    return true;
}

fn isValidWorkspaceId(s: []const u8): bool {
    if (s.len <= 4 || !std.mem.startsWith(u8, s, "wrk_")) return false;
    let i: usize = 4;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (!(isAsciiAlphaNum(c) || c == '_' || c == '-')) return false;
    }
    return true;
}

pub fn parseMachinePath(text: []const u8): MachinePath? {
    const colon = std.mem.indexOfScalar(u8, text, ':') orelse return null;
    if (colon <= 1) return null;
    const machine = text[0..colon];
    const rest = text[colon + 1 ..];
    if (std.mem.eql(u8, machine, "local")) return null;
    if (rest.len >= 2 && (rest[0] == '/' || rest[0] == '\\') && (rest[1] == '/' || rest[1] == '\\')) return null;
    if (isValidWorkspaceId(machine)) {
        const ok = (rest.len >= 1 && rest[0] == '/') || (rest.len == 1 && rest[0] == '~') || (rest.len >= 2 && rest[0] == '~' && rest[1] == '/');
        if (!ok) return null;
        return MachinePath{ .machine = machine, .path = rest };
    }
    if (!isValidMachineName(machine)) return null;
    const ok = (rest.len >= 1 && rest[0] == '/') || (rest.len == 1 && rest[0] == '~') ||
        (rest.len >= 2 && rest[0] == '~' && (rest[1] == '/' || rest[1] == '\\')) ||
        (rest.len >= 3 && isAsciiAlpha(rest[0]) && rest[1] == ':' && (rest[2] == '/' || rest[2] == '\\'));
    if (!ok) return null;
    return MachinePath{ .machine = machine, .path = rest };
}

pub fn isMachinePath(text: []const u8): bool { return parseMachinePath(text) != null; }

fn appendPercentEncoded(out: *OwnedBytes, s: []const u8, space_as_plus: bool): void ! UtilCoreError {
    const hex = "0123456789ABCDEF";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (isAsciiAlphaNum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            try appendByte(out, c);
        } else if (space_as_plus && c == ' ') {
            try appendByte(out, '+');
        } else {
            try appendByte(out, '%');
            try appendByte(out, hex[(c >> 4) & 0x0f]);
            try appendByte(out, hex[c & 0x0f]);
        }
    }
}

pub fn machineFileURL(alloc: std.mem.Allocator, server: []const u8, text: []const u8, list_action: bool): OwnedBytes? ! UtilCoreError {
    const parsed = parseMachinePath(text) orelse return null;
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let srv_end = server.len;
    while (srv_end > 0 && server[srv_end - 1] == '/') : (srv_end -= 1) {}
    try appendStr(&out, server[0..srv_end]);
    try appendStr(&out, "/api/experimental/machine/file/");
    try appendStr(&out, if (list_action) "list" else "read");
    try appendStr(&out, "?path=");

    let full_path = OwnedBytes.init(alloc);
    defer full_path.deinit();
    try appendStr(&full_path, parsed.machine);
    try appendByte(&full_path, ':');
    const win_rest = (parsed.path.len >= 2 && isAsciiAlpha(parsed.path[0]) && parsed.path[1] == ':') ||
        (parsed.path.len >= 2 && parsed.path[0] == '~' && parsed.path[1] == '\\');
    let i: usize = 0;
    while (i < parsed.path.len) : (i += 1) {
        try appendByte(&full_path, if (win_rest && parsed.path[i] == '\\') '/' else parsed.path[i]);
    }
    try appendPercentEncoded(&out, full_path.asSlice(), true);
    return out;
}

pub fn encodeFilePath(alloc: std.mem.Allocator, filepath: []const u8): OwnedBytes ! UtilCoreError {
    let norm = OwnedBytes.init(alloc);
    defer norm.deinit();
    if (filepath.len >= 2 && isAsciiAlpha(filepath[0]) && filepath[1] == ':') try appendByte(&norm, '/');
    let i: usize = 0;
    while (i < filepath.len) : (i += 1) { try appendByte(&norm, if (filepath[i] == '\\') '/' else filepath[i]); }
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    const ns = norm.asSlice();
    let seg_start: usize = 0;
    let seg_idx: usize = 0;
    let pos: usize = 0;
    while (pos <= ns.len) : (pos += 1) {
        if (pos == ns.len || ns[pos] == '/') {
            const seg = ns[seg_start..pos];
            if (seg_idx > 0) try appendByte(&out, '/');
            if (seg_idx == 1 && isDrivePrefix(seg)) try appendStr(&out, seg)
            else try appendPercentEncoded(&out, seg, false);
            seg_start = pos + 1;
            seg_idx += 1;
        }
    }
    return out;
}

pub struct LineRange { pub start: u32, pub end: u32 }
pub struct PathLineSuffix { pub path: []const u8, pub selection: LineRange? }

fn parseUintRange(s: []const u8): u32? {
    if (s.len == 0 || s.len > 7) return null;
    let v: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isAsciiDigit(s[i])) return null;
        v = v * 10 + @as(u32, s[i] - '0');
        if (v > MAX_LINE_NUMBER) return null;
    }
    return if (v < 1) null else v;
}

fn parseHashRangeBody(body: []const u8): LineRange? {
    if (body.len < 2 || (body[0] != 'L' && body[0] != 'l')) return null;
    let p: usize = 1;
    const n1_start = p;
    while (p < body.len && isAsciiDigit(body[p])) : (p += 1) {}
    const first = parseUintRange(body[n1_start..p]) orelse return null;
    if (p < body.len && (body[p] == 'C' || body[p] == 'c')) {
        p += 1;
        const c1 = p;
        while (p < body.len && isAsciiDigit(body[p])) : (p += 1) {}
        if (p == c1) return null;
    }
    if (p == body.len) return LineRange{ .start = first, .end = first };
    if (body[p] != '-') return null;
    p += 1;
    if (p < body.len && (body[p] == 'L' || body[p] == 'l')) p += 1;
    const n2_start = p;
    while (p < body.len && isAsciiDigit(body[p])) : (p += 1) {}
    const second = parseUintRange(body[n2_start..p]) orelse return null;
    if (p < body.len && (body[p] == 'C' || body[p] == 'c')) {
        p += 1;
        const c2 = p;
        while (p < body.len && isAsciiDigit(body[p])) : (p += 1) {}
        if (p == c2) return null;
    }
    if (p != body.len) return null;
    return LineRange{ .start = if (first < second) first else second, .end = if (first > second) first else second };
}

pub fn isLineRangeHash(hash: []const u8): bool {
    return hash.len >= 3 && hash[0] == '#' && parseHashRangeBody(hash[1..]) != null;
}

fn parseColonRangeBody(body: []const u8): LineRange? {
    let s = body;
    if (s.len > 0 && s[s.len - 1] == ':') s = s[0 .. s.len - 1];
    if (s.len == 0) return null;
    let p: usize = 0;
    const n1_start = p;
    while (p < s.len && isAsciiDigit(s[p])) : (p += 1) {}
    const first = parseUintRange(s[n1_start..p]) orelse return null;
    if (p < s.len && s[p] == ':') {
        p += 1;
        const c1 = p;
        while (p < s.len && isAsciiDigit(s[p])) : (p += 1) {}
        if (p == c1) return null;
    }
    if (p == s.len) return LineRange{ .start = first, .end = first };
    if (s[p] != '-') return null;
    p += 1;
    const n2_start = p;
    while (p < s.len && isAsciiDigit(s[p])) : (p += 1) {}
    const second = parseUintRange(s[n2_start..p]) orelse return null;
    if (p < s.len && s[p] == ':') {
        p += 1;
        const c2 = p;
        while (p < s.len && isAsciiDigit(s[p])) : (p += 1) {}
        if (p == c2) return null;
    }
    if (p != s.len) return null;
    return LineRange{ .start = if (first < second) first else second, .end = if (first > second) first else second };
}

pub fn parsePathLineSuffix(input: []const u8): PathLineSuffix {
    if (hash_idx := std.mem.lastIndexOfScalar(u8, input, '#')) {
        if (range := parseHashRangeBody(input[hash_idx + 1 ..])) {
            return PathLineSuffix{ .path = input[0..hash_idx], .selection = range };
        }
    }
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        if (input[i] == ':') {
            const prefix = input[0..i];
            if (prefix.len == 1 && isAsciiAlpha(prefix[0])) continue;
            if (range := parseColonRangeBody(input[i + 1 ..])) {
                return PathLineSuffix{ .path = prefix, .selection = range };
            }
        }
    }
    return PathLineSuffix{ .path = input, .selection = null };
}

// ============================================================================
// 2. Glob & Wildcard Matching (glob.ts + wildcard)
// ============================================================================

fn matchCharClass(pattern: []const u8, p_start: usize, ch: u8): usize? {
    if (p_start >= pattern.len || pattern[p_start] != '[') return null;
    let p = p_start + 1;
    if (p >= pattern.len) return null;
    let negate = false;
    if (pattern[p] == '!' || pattern[p] == '^') { negate = true; p += 1; }
    let matched = false;
    while (p < pattern.len && pattern[p] != ']') : (p += 1) {
        if (p + 2 < pattern.len && pattern[p + 1] == '-' && pattern[p + 2] != ']') {
            if (ch >= pattern[p] && ch <= pattern[p + 2]) matched = true;
            p += 2;
        } else if (ch == pattern[p]) {
            matched = true;
        }
    }
    if (p >= pattern.len || pattern[p] != ']' || matched == negate) return null;
    return p + 1;
}

fn matchConcat(part1: []const u8, part2: []const u8, str: []const u8, dot: bool, seg_start: bool): bool {
    if (part1.len + part2.len > 512) return false;
    let buf: [512]u8 = [0; 512];
    @memcpy(buf[0..part1.len], part1);
    @memcpy(buf[part1.len .. part1.len + part2.len], part2);
    return globMatchImpl(buf[0 .. part1.len + part2.len], 0, str, 0, dot, seg_start);
}

fn globMatchImpl(pat: []const u8, pi_in: usize, str: []const u8, si_in: usize, dot: bool, seg_start: bool): bool {
    let pi = pi_in;
    let si = si_in;
    let at_seg_start = seg_start;
    while (pi < pat.len) {
        const pc = pat[pi];
        if (pc == '{') {
            let depth: usize = 0;
            let close: usize = pi;
            let found_close = false;
            while (close < pat.len) : (close += 1) {
                if (pat[close] == '{') depth += 1
                else if (pat[close] == '}') {
                    depth -= 1;
                    if (depth == 0) { found_close = true; break; }
                }
            }
            if (found_close) {
                const suffix = pat[close + 1 ..];
                let alt_start = pi + 1;
                let k = pi + 1;
                let inner_depth: usize = 0;
                while (k <= close) : (k += 1) {
                    if (k < close && pat[k] == '{') inner_depth += 1
                    else if (k < close && pat[k] == '}') inner_depth -= 1
                    else if (inner_depth == 0 && (k == close || pat[k] == ',')) {
                        if (matchConcat(pat[alt_start..k], suffix, str[si..], dot, at_seg_start)) return true;
                        alt_start = k + 1;
                    }
                }
                return false;
            }
        }
        if (pc == '*') {
            if (pi + 1 < pat.len && pat[pi + 1] == '*') {
                let next_pi = pi + 2;
                if (next_pi < pat.len && pat[next_pi] == '/') next_pi += 1;
                if (globMatchImpl(pat, next_pi, str, si, dot, at_seg_start)) return true;
                let cur = si;
                let cur_seg = at_seg_start;
                while (cur < str.len) : (cur += 1) {
                    if (!dot && cur_seg && str[cur] == '.') return false;
                    cur_seg = (str[cur] == '/');
                    if (globMatchImpl(pat, next_pi, str, cur + 1, dot, cur_seg)) return true;
                }
                return false;
            }
            if (!dot && at_seg_start && si < str.len && str[si] == '.') return false;
            let cur = si;
            while (true) {
                if (globMatchImpl(pat, pi + 1, str, cur, dot, false)) return true;
                if (cur >= str.len || str[cur] == '/') break;
                cur += 1;
            }
            return false;
        }
        if (si >= str.len) return false;
        if (pc == '?') {
            if (str[si] == '/' || (!dot && at_seg_start && str[si] == '.')) return false;
            pi += 1; si += 1; at_seg_start = false; continue;
        }
        if (pc == '[') {
            if (str[si] == '/' || (!dot && at_seg_start && str[si] == '.')) return false;
            pi = matchCharClass(pat, pi, str[si]) orelse return false;
            si += 1; at_seg_start = false; continue;
        }
        if (pc == '\\' && pi + 1 < pat.len) {
            pi += 1;
            if (pat[pi] != str[si]) return false;
            at_seg_start = (str[si] == '/');
            pi += 1; si += 1; continue;
        }
        if (pc != str[si]) return false;
        at_seg_start = (str[si] == '/');
        pi += 1; si += 1;
    }
    return si == str.len;
}

pub fn globMatch(pattern: []const u8, filepath: []const u8, dot: bool): bool {
    return globMatchImpl(pattern, 0, filepath, 0, dot, true);
}

pub fn wildcardMatch(pattern: []const u8, text: []const u8): bool {
    return globMatchImpl(pattern, 0, text, 0, true, true);
}

pub struct WildcardMatcher {
    pattern: OwnedBytes,
    dot: bool,

    pub static fn init(alloc: std.mem.Allocator, pattern: []const u8, dot: bool): WildcardMatcher ! UtilCoreError {
        return WildcardMatcher{ .pattern = try cloneOwned(alloc, pattern), .dot = dot };
    }
    pub fn deinit(*_) { _.pattern.deinit(); }
    pub fn match(filepath: []const u8): bool { return globMatch(_.pattern.asSlice(), filepath, _.dot); }
}

// ============================================================================
// 3. Encoding, Base64, Hash, Checksum, UUID, Slug & Prefixed ID
//    (encode.ts, base64.ts, hash.ts, uuid.ts)
// ============================================================================

const B64_STD = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const B64_URL = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

fn encodeBase64Table(alloc: std.mem.Allocator, data: []const u8, table: []const u8, pad: bool): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i + 3 <= data.len) : (i += 3) {
        const b0 = data[i]; const b1 = data[i + 1]; const b2 = data[i + 2];
        try appendByte(&out, table[b0 >> 2]);
        try appendByte(&out, table[((b0 & 0x03) << 4) | (b1 >> 4)]);
        try appendByte(&out, table[((b1 & 0x0f) << 2) | (b2 >> 6)]);
        try appendByte(&out, table[b2 & 0x3f]);
    }
    const rem = data.len - i;
    if (rem == 1) {
        const b0 = data[i];
        try appendByte(&out, table[b0 >> 2]);
        try appendByte(&out, table[(b0 & 0x03) << 4]);
        if (pad) { try appendByte(&out, '='); try appendByte(&out, '='); }
    } else if (rem == 2) {
        const b0 = data[i]; const b1 = data[i + 1];
        try appendByte(&out, table[b0 >> 2]);
        try appendByte(&out, table[((b0 & 0x03) << 4) | (b1 >> 4)]);
        try appendByte(&out, table[(b1 & 0x0f) << 2]);
        if (pad) try appendByte(&out, '=');
    }
    return out;
}

fn decodeBase64Char(c: u8): u8? {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return null;
}

fn decodeBase64Any(alloc: std.mem.Allocator, value: []const u8): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let end = value.len;
    while (end > 0 && value[end - 1] == '=') : (end -= 1) {}
    const s = value[0..end];
    if (s.len % 4 == 1) return UtilCoreError.InvalidBase64;
    let i: usize = 0;
    while (i + 4 <= s.len) : (i += 4) {
        const v0 = decodeBase64Char(s[i]) orelse return UtilCoreError.InvalidBase64;
        const v1 = decodeBase64Char(s[i + 1]) orelse return UtilCoreError.InvalidBase64;
        const v2 = decodeBase64Char(s[i + 2]) orelse return UtilCoreError.InvalidBase64;
        const v3 = decodeBase64Char(s[i + 3]) orelse return UtilCoreError.InvalidBase64;
        try appendByte(&out, (v0 << 2) | (v1 >> 4));
        try appendByte(&out, ((v1 & 0x0f) << 4) | (v2 >> 2));
        try appendByte(&out, ((v2 & 0x03) << 6) | v3);
    }
    const rem = s.len - i;
    if (rem == 2) {
        const v0 = decodeBase64Char(s[i]) orelse return UtilCoreError.InvalidBase64;
        const v1 = decodeBase64Char(s[i + 1]) orelse return UtilCoreError.InvalidBase64;
        try appendByte(&out, (v0 << 2) | (v1 >> 4));
    } else if (rem == 3) {
        const v0 = decodeBase64Char(s[i]) orelse return UtilCoreError.InvalidBase64;
        const v1 = decodeBase64Char(s[i + 1]) orelse return UtilCoreError.InvalidBase64;
        const v2 = decodeBase64Char(s[i + 2]) orelse return UtilCoreError.InvalidBase64;
        try appendByte(&out, (v0 << 2) | (v1 >> 4));
        try appendByte(&out, ((v1 & 0x0f) << 4) | (v2 >> 2));
    }
    return out;
}

pub fn bytesToBase64(alloc: std.mem.Allocator, bytes: []const u8): OwnedBytes ! UtilCoreError { return encodeBase64Table(alloc, bytes, B64_STD, true); }
pub fn base64ToBytes(alloc: std.mem.Allocator, value: []const u8): OwnedBytes ! UtilCoreError { return decodeBase64Any(alloc, value); }
pub fn base64UrlEncode(alloc: std.mem.Allocator, value: []const u8): OwnedBytes ! UtilCoreError { return encodeBase64Table(alloc, value, B64_URL, false); }
pub fn base64UrlDecode(alloc: std.mem.Allocator, value: []const u8): OwnedBytes ! UtilCoreError { return decodeBase64Any(alloc, value); }

fn formatBase36(out: *OwnedBytes, val_in: u32): void ! UtilCoreError {
    const alphabet = "0123456789abcdefghijklmnopqrstuvwxyz";
    if (val_in == 0) { try appendByte(out, '0'); return; }
    let tmp: [16]u8 = [0; 16];
    let n: usize = 0;
    let v = val_in;
    while (v > 0) : (v /= 36) { tmp[n] = alphabet[v % 36]; n += 1; }
    let i = n;
    while (i > 0) : (i -= 1) { try appendByte(out, tmp[i - 1]); }
}

pub fn checksum(alloc: std.mem.Allocator, content: []const u8): OwnedBytes? ! UtilCoreError {
    if (content.len == 0) return null;
    let h: u32 = 0x811c9dc5;
    let i: usize = 0;
    while (i < content.len) : (i += 1) { h ^= @as(u32, content[i]); h = h *% 0x01000193; }
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try formatBase36(&out, h);
    return out;
}

pub fn sampledChecksum(alloc: std.mem.Allocator, content: []const u8, limit: usize): OwnedBytes? ! UtilCoreError {
    if (content.len == 0) return null;
    if (content.len <= limit) return checksum(alloc, content);
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try appendU64(&out, @as(u64, content.len));
    const points: [5]usize = [0, content.len / 4, content.len / 2, (content.len * 3) / 4, content.len];
    let pi: usize = 0;
    while (pi < 5) : (pi += 1) {
        try appendByte(&out, ':');
        const pt = points[pi];
        const half = SAMPLED_CHUNK_SIZE / 2;
        const max_start = if (content.len > SAMPLED_CHUNK_SIZE) content.len - SAMPLED_CHUNK_SIZE else 0;
        const raw_start = if (pt > half) pt - half else 0;
        const start = if (raw_start < max_start) raw_start else max_start;
        const end = if (start + SAMPLED_CHUNK_SIZE < content.len) start + SAMPLED_CHUNK_SIZE else content.len;
        let part_opt = try checksum(alloc, content[start..end]);
        if (part_opt != null) {
            let part = part_opt orelse unreachable;
            defer part.deinit();
            try appendStr(&out, part.asSlice());
        }
    }
    return out;
}

pub fn hashFast(alloc: std.mem.Allocator, input: []const u8): OwnedBytes ! UtilCoreError {
    let digest: [20]u8 = [0; 20];
    sha1Raw(&digest, input);
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try appendHexBytes(&out, &digest);
    return out;
}

pub fn hashSha256(alloc: std.mem.Allocator, input: []const u8): OwnedBytes ! UtilCoreError {
    let digest: [32]u8 = [0; 32];
    sha256Raw(&digest, input);
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try appendHexBytes(&out, &digest);
    return out;
}

pub fn uuidV4(alloc: std.mem.Allocator): OwnedBytes ! UtilCoreError {
    let buf: [36]u8 = [0; 36];
    randomUUIDInto(&buf);
    return cloneOwned(alloc, &buf);
}

pub fn slugify(alloc: std.mem.Allocator, input: []const u8): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let prev_dash = true;
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const c = input[i];
        if (isAsciiAlphaNum(c)) { try appendByte(&out, asciiLower(c)); prev_dash = false; }
        else if (!prev_dash) { try appendByte(&out, '-'); prev_dash = true; }
    }
    const s = out.asSlice();
    if (s.len > 0 && s[s.len - 1] == '-') {
        let trimmed = try cloneOwned(alloc, s[0 .. s.len - 1]);
        out.deinit();
        return trimmed;
    }
    return out;
}

pub fn generatePrefixedId(alloc: std.mem.Allocator, prefix: []const u8, timestamp_ms: u64): OwnedBytes ! UtilCoreError {
    const base62 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    const hex = "0123456789abcdef";
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try appendStr(&out, prefix);
    if (prefix.len > 0 && prefix[prefix.len - 1] != '_') try appendByte(&out, '_');
    let shift: u6 = 44;
    let i: usize = 0;
    while (i < 12) : (i += 1) {
        try appendByte(&out, hex[@as(usize, @intCast((timestamp_ms >> shift) & 0x0f))]);
        if (shift >= 4) shift -= 4;
    }
    let rnd: [14]u8 = [0; 14];
    fillRandom(&rnd);
    let r: usize = 0;
    while (r < 14) : (r += 1) { try appendByte(&out, base62[rnd[r] % 62]); }
    return out;
}

// ============================================================================
// 4. BOM & Text Boundary Utilities (bom.ts, text-boundary.ts)
// ============================================================================

const UTF8_BOM = "\xef\xbb\xbf";
pub struct BomSplit { pub bom: bool, pub text: []const u8 }

pub fn bomHas(content: []const u8): bool {
    return content.len >= 3 && content[0] == 0xef && content[1] == 0xbb && content[2] == 0xbf;
}

pub fn bomSplit(text: []const u8): BomSplit {
    let pos: usize = 0;
    while (pos + 3 <= text.len && text[pos] == 0xef && text[pos + 1] == 0xbb && text[pos + 2] == 0xbf) { pos += 3; }
    return BomSplit{ .bom = pos > 0, .text = text[pos..] };
}

pub fn bomJoin(alloc: std.mem.Allocator, text: []const u8, bom: bool): OwnedBytes ! UtilCoreError {
    const stripped = bomSplit(text).text;
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (bom) try appendStr(&out, UTF8_BOM);
    try appendStr(&out, stripped);
    return out;
}

pub fn bomSyncBytes(alloc: std.mem.Allocator, content: []const u8, bom: bool): OwnedBytes? ! UtilCoreError {
    const current = bomSplit(content);
    const ok = if (bom) (content.len == current.text.len + 3 && bomHas(content)) else !current.bom;
    if (ok) return null;
    return try bomJoin(alloc, current.text, bom);
}

fn isUtf8Continuation(b: u8): bool { return (b & 0xc0) == 0x80; }

pub fn textBoundaryHead(text: []const u8, limit: usize): []const u8 {
    if (text.len <= limit) return text;
    if (limit == 0) return "";
    let cut = limit;
    while (cut > 0 && isUtf8Continuation(text[cut])) : (cut -= 1) {}
    return text[0..cut];
}

pub fn textBoundaryTail(text: []const u8, limit: usize): []const u8 {
    if (text.len <= limit) return text;
    if (limit == 0) return "";
    let start = text.len - limit;
    while (start < text.len && isUtf8Continuation(text[start])) : (start += 1) {}
    return text[start..];
}

// ============================================================================
// 5. Binary Search & Sorted Insert (binary.ts)
// ============================================================================

pub struct BinarySearchResult { pub found: bool, pub index: usize }

pub fn binarySearchStrings(items: []const OwnedBytes, target: []const u8): BinarySearchResult {
    let left: usize = 0;
    let right: usize = items.len;
    while (left < right) {
        const mid = left + (right - left) / 2;
        const ord = std.mem.order(u8, items[mid].asSlice(), target);
        if (ord == .eq) return BinarySearchResult{ .found = true, .index = mid };
        if (ord == .lt) left = mid + 1 else right = mid;
    }
    return BinarySearchResult{ .found = false, .index = left };
}

pub fn binaryInsertString(alloc: std.mem.Allocator, vec: *OwnedBytesVec, item: []const u8): usize ! UtilCoreError {
    const res = binarySearchStrings(vec.asSlice(), item);
    let owned = try cloneOwned(alloc, item);
    errdefer owned.deinit();
    vec.push(owned) catch return UtilCoreError.OutOfMemory;
    let slice = vec.asMutSlice();
    let i = slice.len - 1;
    while (i > res.index) : (i -= 1) {
        const tmp = slice[i];
        slice[i] = slice[i - 1];
        slice[i - 1] = tmp;
    }
    return res.index;
}

// ============================================================================
// 6. Duration, Retry, Timeout, Flock & Bounded Queue (duration.ts, retry.ts, flock.ts)
// ============================================================================

pub fn formatDuration(alloc: std.mem.Allocator, ms: u64): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let buf: [64]u8 = [0; 64];
    if (ms < 1000) {
        const s = std.fmt.bufPrint(&buf, "{d}ms", .{ms}) catch return UtilCoreError.InvalidArgument;
        try appendStr(&out, s);
        return out;
    }
    if (ms < 60_000) {
        const tenths = (ms + 50) / 100;
        const s = std.fmt.bufPrint(&buf, "{d}.{d}s", .{ tenths / 10, tenths % 10 }) catch return UtilCoreError.InvalidArgument;
        try appendStr(&out, s);
        return out;
    }
    if (ms < 3_600_000) {
        const s = std.fmt.bufPrint(&buf, "{d}m {d}s", .{ ms / 60_000, (ms % 60_000) / 1000 }) catch return UtilCoreError.InvalidArgument;
        try appendStr(&out, s);
        return out;
    }
    if (ms < 86_400_000) {
        const s = std.fmt.bufPrint(&buf, "{d}h {d}m", .{ ms / 3_600_000, (ms % 3_600_000) / 60_000 }) catch return UtilCoreError.InvalidArgument;
        try appendStr(&out, s);
        return out;
    }
    const s = std.fmt.bufPrint(&buf, "{d}d {d}h", .{ ms / 86_400_000, (ms % 86_400_000) / 3_600_000 }) catch return UtilCoreError.InvalidArgument;
    try appendStr(&out, s);
    return out;
}

pub fn isTransientErrorMessage(msg: []const u8): bool {
    if (msg.len == 0) return false;
    const patterns: [9][]const u8 = [
        "load failed", "network connection was lost", "network request failed",
        "failed to fetch", "econnreset", "econnrefused", "epipe", "etimedout", "socket hang up",
    ];
    let i: usize = 0;
    while (i < patterns.len) : (i += 1) { if (containsIgnoreCase(msg, patterns[i])) return true; }
    return false;
}

pub struct RetryPolicy {
    pub attempts: u32,
    pub delay_ms: u64,
    pub factor: u32,
    pub max_delay_ms: u64,

    pub static fn defaultPolicy(): RetryPolicy {
        return RetryPolicy{ .attempts = 3, .delay_ms = 500, .factor = 2, .max_delay_ms = 10_000 };
    }

    pub fn computeDelayMs(attempt: u32): u64 {
        let d = _.delay_ms;
        let i: u32 = 0;
        while (i < attempt) : (i += 1) {
            if (d >= _.max_delay_ms) return _.max_delay_ms;
            d = d *| @as(u64, _.factor);
        }
        return if (d > _.max_delay_ms) _.max_delay_ms else d;
    }

    pub fn shouldRetry(attempt: u32, err_msg: []const u8): bool {
        return (attempt + 1 < _.attempts) && isTransientErrorMessage(err_msg);
    }
}

pub struct Deadline {
    pub start_ms: i64,
    pub timeout_ms: i64,

    pub static fn init(start_ms: i64, timeout_ms: i64): Deadline {
        return Deadline{ .start_ms = start_ms, .timeout_ms = timeout_ms };
    }
    pub fn isExpired(now_ms: i64): bool { return (now_ms - _.start_ms) >= _.timeout_ms; }
    pub fn remainingMs(now_ms: i64): i64 {
        const elapsed = now_ms - _.start_ms;
        return if (elapsed >= _.timeout_ms) 0 else _.timeout_ms - elapsed;
    }
}

struct FlockEntry {
    key: OwnedBytes,
    token: OwnedBytes,
    expires_at_ms: i64,
    fn deinit(*_) { _.key.deinit(); _.token.deinit(); }
}

pub struct FlockRegistry {
    alloc: std.mem.Allocator,
    entries: FlockEntryVec,
    stale_ms: i64,

    pub static fn init(alloc: std.mem.Allocator, stale_ms: i64): FlockRegistry {
        return FlockRegistry{
            .alloc = alloc,
            .entries = FlockEntryVec.init(alloc),
            .stale_ms = if (stale_ms > 0) stale_ms else DEFAULT_FLOCK_STALE_MS,
        };
    }

    pub fn deinit(*_) {
        let items = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) { items[i].deinit(); }
        _.entries.deinit();
    }

    pub fn tryAcquire(*_, key: []const u8, now_ms: i64): OwnedBytes ! UtilCoreError {
        let items = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].key.asSlice(), key)) {
                if (now_ms < items[i].expires_at_ms) return UtilCoreError.LockBusy;
                let tok = try uuidV4(_.alloc);
                errdefer tok.deinit();
                let tok_copy = try cloneOwned(_.alloc, tok.asSlice());
                items[i].token.deinit();
                items[i].token = tok_copy;
                items[i].expires_at_ms = now_ms + _.stale_ms;
                return tok;
            }
        }
        let tok = try uuidV4(_.alloc);
        errdefer tok.deinit();
        let entry = FlockEntry{
            .key = try cloneOwned(_.alloc, key),
            .token = try cloneOwned(_.alloc, tok.asSlice()),
            .expires_at_ms = now_ms + _.stale_ms,
        };
        _.entries.push(entry) catch {
            entry.deinit();
            return UtilCoreError.OutOfMemory;
        };
        return tok;
    }

    pub fn renew(*_, key: []const u8, token: []const u8, now_ms: i64): void ! UtilCoreError {
        let items = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].key.asSlice(), key)) {
                if (!std.mem.eql(u8, items[i].token.asSlice(), token)) return UtilCoreError.LockNotOwned;
                items[i].expires_at_ms = now_ms + _.stale_ms;
                return;
            }
        }
        return UtilCoreError.LockNotOwned;
    }

    pub fn release(*_, key: []const u8, token: []const u8): void ! UtilCoreError {
        let items = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].key.asSlice(), key)) {
                if (!std.mem.eql(u8, items[i].token.asSlice(), token)) return UtilCoreError.LockNotOwned;
                items[i].deinit();
                const last = items.len - 1;
                if (i != last) items[i] = items[last];
                * = _.entries.pop();
                return;
            }
        }
        return UtilCoreError.LockNotOwned;
    }

    pub fn activeCount(now_ms: i64): usize {
        const items = _.entries.asSlice();
        let count: usize = 0;
        let i: usize = 0;
        while (i < items.len) : (i += 1) { if (now_ms < items[i].expires_at_ms) count += 1; }
        return count;
    }
}

pub struct BoundedQueue {
    alloc: std.mem.Allocator,
    items: OwnedBytesVec,
    capacity: usize,

    pub static fn init(alloc: std.mem.Allocator, capacity: usize): BoundedQueue {
        return BoundedQueue{ .alloc = alloc, .items = OwnedBytesVec.init(alloc), .capacity = capacity };
    }
    pub fn deinit(*_) { deinitBytesVec(&_.items); }
    pub fn len(): usize { return _.items.len; }
    pub fn peek(): ([]const u8)? { return if (_.items.len == 0) null else _.items.asSlice()[0].asSlice(); }

    pub fn push(*_, item: []const u8): void ! UtilCoreError {
        if (_.items.len >= _.capacity) return UtilCoreError.QueueFull;
        let owned = try cloneOwned(_.alloc, item);
        errdefer owned.deinit();
        _.items.push(owned) catch return UtilCoreError.OutOfMemory;
    }

    pub fn pop(*_): OwnedBytes? {
        if (_.items.len == 0) return null;
        let slice = _.items.asMutSlice();
        const first = slice[0];
        let i: usize = 1;
        while (i < slice.len) : (i += 1) { slice[i - 1] = slice[i]; }
        * = _.items.pop();
        return first;
    }
}

// ============================================================================
// 7. Filesystem & Global Paths (fs-util.ts, global.ts)
// ============================================================================

pub struct GlobalPaths {
    pub home: OwnedBytes,
    pub data: OwnedBytes,
    pub cache: OwnedBytes,
    pub config: OwnedBytes,
    pub state: OwnedBytes,
    pub tmp: OwnedBytes,
    pub bin: OwnedBytes,
    pub log: OwnedBytes,
    pub repos: OwnedBytes,

    pub fn deinit(*_) {
        _.home.deinit(); _.data.deinit(); _.cache.deinit(); _.config.deinit();
        _.state.deinit(); _.tmp.deinit(); _.bin.deinit(); _.log.deinit(); _.repos.deinit();
    }
}

fn joinTwo(alloc: std.mem.Allocator, a: []const u8, b: []const u8): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let end = a.len;
    while (end > 1 && a[end - 1] == '/') : (end -= 1) {}
    try appendStr(&out, a[0..end]);
    if (end > 0 && a[end - 1] != '/' && b.len > 0 && b[0] != '/') try appendByte(&out, '/');
    try appendStr(&out, b);
    return out;
}

pub fn resolveGlobalPaths(alloc: std.mem.Allocator, app_name: []const u8, home_dir: []const u8, config_override: ([]const u8)?): GlobalPaths ! UtilCoreError {
    const app = if (app_name.len > 0) app_name else "opencode";
    const base_home = if (home_dir.len > 0) home_dir else "/tmp";
    let local_share = try joinTwo(alloc, base_home, ".local/share"); defer local_share.deinit();
    let local_state = try joinTwo(alloc, base_home, ".local/state"); defer local_state.deinit();
    let dot_cache = try joinTwo(alloc, base_home, ".cache"); defer dot_cache.deinit();
    let dot_config = try joinTwo(alloc, base_home, ".config"); defer dot_config.deinit();

    let home = try cloneOwned(alloc, base_home); errdefer home.deinit();
    let data = try joinTwo(alloc, local_share.asSlice(), app); errdefer data.deinit();
    let cache = try joinTwo(alloc, dot_cache.asSlice(), app); errdefer cache.deinit();
    let config = if (ov := config_override) try cloneOwned(alloc, ov) else try joinTwo(alloc, dot_config.asSlice(), app);
    errdefer config.deinit();
    let state = try joinTwo(alloc, local_state.asSlice(), app); errdefer state.deinit();
    let tmp = try joinTwo(alloc, capfs.tempDir(), app); errdefer tmp.deinit();
    let bin = try joinTwo(alloc, cache.asSlice(), "bin"); errdefer bin.deinit();
    let log = try joinTwo(alloc, data.asSlice(), "log"); errdefer log.deinit();
    let repos = try joinTwo(alloc, data.asSlice(), "repos"); errdefer repos.deinit();
    return GlobalPaths{ .home = home, .data = data, .cache = cache, .config = config, .state = state, .tmp = tmp, .bin = bin, .log = log, .repos = repos };
}

pub fn fsExistsSafe(path: []const u8): bool { return path.len > 0 && capfs.exists(path); }
pub fn fsIsDir(path: []const u8): bool { return path.len > 0 && capfs.isDirectory(path); }
pub fn fsIsFile(path: []const u8): bool { return path.len > 0 && capfs.exists(path) && !capfs.isDirectory(path); }

pub fn fsEnsureDir(path: []const u8) {
    if (path.len == 0 || capfs.exists(path)) return;
    let i: usize = 1;
    while (i < path.len) : (i += 1) {
        if (path[i] == '/') {
            const sub = path[0..i];
            if (sub.len > 0 && !capfs.exists(sub)) capfs.mkdir(sub);
        }
    }
    if (!capfs.exists(path)) capfs.mkdir(path);
}

pub fn fsWriteWithDirs(alloc: std.mem.Allocator, path: []const u8, content: []const u8): void ! UtilCoreError {
    if (path.len == 0) return UtilCoreError.InvalidPath;
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        if (idx > 0) fsEnsureDir(path[0..idx]);
    }
    * = alloc;
    capfs.writeFileSync(path, content);
}

pub fn fsReadFileSafe(alloc: std.mem.Allocator, path: []const u8): OwnedBytes? ! UtilCoreError {
    if (!fsIsFile(path)) return null;
    return try cloneOwned(alloc, capfs.readFileSync(path));
}

pub fn fsIsIgnoredDir(name: []const u8): bool {
    return std.mem.eql(u8, name, "node_modules") || std.mem.eql(u8, name, ".git") ||
        std.mem.eql(u8, name, ".venv") || std.mem.eql(u8, name, "venv") || std.mem.eql(u8, name, "__pycache__");
}

pub fn fsContains(alloc: std.mem.Allocator, parent: []const u8, child: []const u8): bool ! UtilCoreError {
    return containsDirectory(alloc, parent, child);
}

pub fn fsOverlaps(alloc: std.mem.Allocator, a: []const u8, b: []const u8): bool ! UtilCoreError {
    return (try containsDirectory(alloc, a, b)) || (try containsDirectory(alloc, b, a));
}

pub fn fsFindUp(alloc: std.mem.Allocator, target: []const u8, start_dir: []const u8, stop_dir: ([]const u8)?, first_only: bool): OwnedBytesVec ! UtilCoreError {
    let results = OwnedBytesVec.init(alloc);
    errdefer deinitBytesVec(&results);
    let current = try comparablePath(alloc, start_dir);
    defer current.deinit();
    while (current.asSlice().len > 0) {
        let candidate = try joinTwo(alloc, current.asSlice(), target);
        if (fsExistsSafe(candidate.asSlice())) {
            results.push(candidate) catch { candidate.deinit(); return UtilCoreError.OutOfMemory; };
            if (first_only) return results;
        } else {
            candidate.deinit();
        }
        if (stop := stop_dir) { if (try sameDirectory(alloc, stop, current.asSlice())) break; }
        const cur = current.asSlice();
        if (std.mem.eql(u8, cur, "/")) break;
        const slash = std.mem.lastIndexOfScalar(u8, cur, '/') orelse break;
        const parent_slice = if (slash == 0) "/" else cur[0..slash];
        if (std.mem.eql(u8, parent_slice, cur)) break;
        let next_cur = try cloneOwned(alloc, parent_slice);
        current.deinit();
        current = next_cur;
    }
    return results;
}

// ============================================================================
// 8. Artifact, Media, Session Mention, Title Fallback, Execute Output, Record & Git URL
// ============================================================================

pub enum ArtifactKind { Image, Svg, Audio, Video, Pdf, Html, Markdown, Mermaid, Table, Font, Document, Spreadsheet, Presentation, Text }

fn fileExtensionLower(path: []const u8, buf: *[16]u8): []const u8 {
    const name = getFilename(path);
    const dot = std.mem.lastIndexOfScalar(u8, name, '.') orelse return "";
    if (dot == 0 || dot + 1 >= name.len) return "";
    const ext = name[dot + 1 ..];
    if (ext.len > 16) return "";
    let i: usize = 0;
    while (i < ext.len) : (i += 1) { buf[i] = asciiLower(ext[i]); }
    return buf[0..ext.len];
}

pub fn artifactMime(path: []const u8): ([]const u8)? {
    let buf: [16]u8 = [0; 16];
    const ext = fileExtensionLower(path, &buf);
    if (ext.len == 0) return null;
    if (std.mem.eql(u8, ext, "png")) return "image/png";
    if (std.mem.eql(u8, ext, "jpg") || std.mem.eql(u8, ext, "jpeg")) return "image/jpeg";
    if (std.mem.eql(u8, ext, "gif")) return "image/gif";
    if (std.mem.eql(u8, ext, "webp")) return "image/webp";
    if (std.mem.eql(u8, ext, "avif")) return "image/avif";
    if (std.mem.eql(u8, ext, "bmp")) return "image/bmp";
    if (std.mem.eql(u8, ext, "ico")) return "image/x-icon";
    if (std.mem.eql(u8, ext, "tif") || std.mem.eql(u8, ext, "tiff")) return "image/tiff";
    if (std.mem.eql(u8, ext, "heic")) return "image/heic";
    if (std.mem.eql(u8, ext, "svg")) return "image/svg+xml";
    if (std.mem.eql(u8, ext, "mp3")) return "audio/mpeg";
    if (std.mem.eql(u8, ext, "wav")) return "audio/wav";
    if (std.mem.eql(u8, ext, "ogg") || std.mem.eql(u8, ext, "oga") || std.mem.eql(u8, ext, "opus")) return "audio/ogg";
    if (std.mem.eql(u8, ext, "m4a")) return "audio/mp4";
    if (std.mem.eql(u8, ext, "aac")) return "audio/aac";
    if (std.mem.eql(u8, ext, "flac")) return "audio/flac";
    if (std.mem.eql(u8, ext, "weba")) return "audio/webm";
    if (std.mem.eql(u8, ext, "mp4") || std.mem.eql(u8, ext, "m4v")) return "video/mp4";
    if (std.mem.eql(u8, ext, "webm")) return "video/webm";
    if (std.mem.eql(u8, ext, "mov")) return "video/quicktime";
    if (std.mem.eql(u8, ext, "ogv")) return "video/ogg";
    if (std.mem.eql(u8, ext, "mkv")) return "video/x-matroska";
    if (std.mem.eql(u8, ext, "pdf")) return "application/pdf";
    if (std.mem.eql(u8, ext, "html") || std.mem.eql(u8, ext, "htm")) return "text/html";
    if (std.mem.eql(u8, ext, "md") || std.mem.eql(u8, ext, "markdown") || std.mem.eql(u8, ext, "mdx")) return "text/markdown";
    if (std.mem.eql(u8, ext, "mmd") || std.mem.eql(u8, ext, "mermaid")) return "text/vnd.mermaid";
    if (std.mem.eql(u8, ext, "csv")) return "text/csv";
    if (std.mem.eql(u8, ext, "tsv")) return "text/tab-separated-values";
    if (std.mem.eql(u8, ext, "ttf")) return "font/ttf";
    if (std.mem.eql(u8, ext, "otf")) return "font/otf";
    if (std.mem.eql(u8, ext, "woff")) return "font/woff";
    if (std.mem.eql(u8, ext, "woff2")) return "font/woff2";
    if (std.mem.eql(u8, ext, "docx")) return "application/vnd.openxmlformats-officedocument.wordprocessingml.document";
    if (std.mem.eql(u8, ext, "xlsx")) return "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet";
    if (std.mem.eql(u8, ext, "pptx")) return "application/vnd.openxmlformats-officedocument.presentationml.presentation";
    return null;
}

pub fn artifactKind(path: []const u8): ArtifactKind {
    const mime = artifactMime(path) orelse return ArtifactKind.Text;
    if (std.mem.eql(u8, mime, "image/svg+xml")) return ArtifactKind.Svg;
    if (std.mem.eql(u8, mime, "application/pdf")) return ArtifactKind.Pdf;
    if (std.mem.eql(u8, mime, "text/html")) return ArtifactKind.Html;
    if (std.mem.eql(u8, mime, "text/markdown")) return ArtifactKind.Markdown;
    if (std.mem.eql(u8, mime, "text/vnd.mermaid")) return ArtifactKind.Mermaid;
    if (std.mem.eql(u8, mime, "text/csv") || std.mem.eql(u8, mime, "text/tab-separated-values")) return ArtifactKind.Table;
    if (std.mem.startsWith(u8, mime, "image/")) return ArtifactKind.Image;
    if (std.mem.startsWith(u8, mime, "audio/")) return ArtifactKind.Audio;
    if (std.mem.startsWith(u8, mime, "font/")) return ArtifactKind.Font;
    if (std.mem.eql(u8, mime, "application/vnd.openxmlformats-officedocument.wordprocessingml.document")) return ArtifactKind.Document;
    if (std.mem.eql(u8, mime, "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet")) return ArtifactKind.Spreadsheet;
    if (std.mem.eql(u8, mime, "application/vnd.openxmlformats-officedocument.presentationml.presentation")) return ArtifactKind.Presentation;
    return ArtifactKind.Video;
}

pub enum AssetType { Image, Video, Audio, Document }

pub fn assetMime(name: []const u8): ([]const u8)? {
    let buf: [16]u8 = [0; 16];
    const ext = fileExtensionLower(name, &buf);
    if (ext.len == 0) return null;
    if (std.mem.eql(u8, ext, "heif")) return "image/heif";
    if (std.mem.eql(u8, ext, "avi")) return "video/x-msvideo";
    if (std.mem.eql(u8, ext, "aif") || std.mem.eql(u8, ext, "aiff")) return "audio/aiff";
    if (std.mem.eql(u8, ext, "caf")) return "audio/x-caf";
    if (std.mem.eql(u8, ext, "doc")) return "application/msword";
    if (std.mem.eql(u8, ext, "epub")) return "application/epub+zip";
    if (std.mem.eql(u8, ext, "ppt")) return "application/vnd.ms-powerpoint";
    if (std.mem.eql(u8, ext, "xls")) return "application/vnd.ms-excel";
    if (std.mem.eql(u8, ext, "rtf")) return "application/rtf";
    if (std.mem.eql(u8, ext, "zip")) return "application/zip";
    const m = artifactMime(name) orelse return null;
    if (std.mem.startsWith(u8, m, "image/") || std.mem.startsWith(u8, m, "video/") ||
        std.mem.startsWith(u8, m, "audio/") || std.mem.startsWith(u8, m, "application/")) return m;
    return null;
}

pub fn assetType(mime: []const u8, name: ([]const u8)?): AssetType? {
    const semi = std.mem.indexOfScalar(u8, mime, ';') orelse mime.len;
    const base = std.mem.trim(u8, mime[0..semi], " \t\r\n");
    if (startsWithIgnoreCase(base, "image/")) return AssetType.Image;
    if (startsWithIgnoreCase(base, "video/")) return AssetType.Video;
    if (startsWithIgnoreCase(base, "audio/")) return AssetType.Audio;
    if (startsWithIgnoreCase(base, "application/pdf") || startsWithIgnoreCase(base, "application/zip") ||
        startsWithIgnoreCase(base, "application/msword") || startsWithIgnoreCase(base, "application/rtf") ||
        startsWithIgnoreCase(base, "application/vnd.") || eqlIgnoreCase(base, "text/rtf")) return AssetType.Document;
    if (base.len > 0 && !eqlIgnoreCase(base, "application/octet-stream")) return null;
    const n = name orelse return null;
    const sniffed = assetMime(n) orelse return null;
    return assetType(sniffed, null);
}

pub struct SessionMentionMatch { pub id: []const u8, pub text: []const u8, pub start: usize, pub end: usize }

fn isMentionPrevForbidden(c: u8): bool { return isWordChar(c) || c == '/' || c == ':' || c == '@' || c == '-'; }
fn isMentionNextForbidden(c: u8): bool { return isWordChar(c) || c == '/' || c == '-'; }

pub fn findSessionMentions(alloc: std.mem.Allocator, text: []const u8): SessionMentionVec ! UtilCoreError {
    let matches = SessionMentionVec.init(alloc);
    errdefer matches.deinit();
    let i: usize = 0;
    while (i + 30 <= text.len) : (i += 1) {
        const m_start = i;
        let id_start = i;
        if (i + 39 <= text.len && std.mem.eql(u8, text[i .. i + 9], "@session:")) id_start = i + 9;
        if (id_start + 30 > text.len || !std.mem.eql(u8, text[id_start .. id_start + 4], "ses_")) continue;
        if (m_start > 0 && isMentionPrevForbidden(text[m_start - 1])) continue;
        let valid = true;
        let k: usize = 0;
        while (k < 26) : (k += 1) { if (!isAsciiAlphaNum(text[id_start + 4 + k])) { valid = false; break; } }
        if (!valid) continue;
        const m_end = id_start + 30;
        if (m_end < text.len && isMentionNextForbidden(text[m_end])) continue;
        matches.push(SessionMentionMatch{ .id = text[id_start..m_end], .text = text[m_start..m_end], .start = m_start, .end = m_end }) catch return UtilCoreError.OutOfMemory;
        i = m_end - 1;
    }
    return matches;
}

pub fn parseSessionMention(alloc: std.mem.Allocator, text: []const u8): ([]const u8)? ! UtilCoreError {
    let matches = try findSessionMentions(alloc, text);
    defer matches.deinit();
    if (matches.len == 0) return null;
    const first = matches.asSlice()[0];
    return if (first.start == 0 && first.end == text.len) first.id else null;
}

pub fn parseSessionID(alloc: std.mem.Allocator, text: []const u8): ([]const u8)? ! UtilCoreError {
    const trimmed = std.mem.trim(u8, text, " \t\r\n");
    if (trimmed.len == 0) return null;
    if (id := try parseSessionMention(alloc, trimmed)) return id;
    if (trimmed.len > 20 && std.mem.startsWith(u8, trimmed, "ses_")) {
        let i: usize = 0;
        while (i < trimmed.len) : (i += 1) {
            const c = trimmed[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') return null;
        }
        return trimmed;
    }
    return null;
}

pub fn serializeSessionMention(alloc: std.mem.Allocator, id: []const u8): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try appendStr(&out, "@session:");
    try appendStr(&out, id);
    return out;
}

fn isIsoTimestampSuffix(s: []const u8): bool {
    return s.len == 24 && isAsciiDigit(s[0]) && isAsciiDigit(s[1]) && isAsciiDigit(s[2]) && isAsciiDigit(s[3]) &&
        s[4] == '-' && isAsciiDigit(s[5]) && isAsciiDigit(s[6]) && s[7] == '-' && isAsciiDigit(s[8]) && isAsciiDigit(s[9]) &&
        s[10] == 'T' && isAsciiDigit(s[11]) && isAsciiDigit(s[12]) && s[13] == ':' && isAsciiDigit(s[14]) && isAsciiDigit(s[15]) &&
        s[16] == ':' && isAsciiDigit(s[17]) && isAsciiDigit(s[18]) && s[19] == '.' && isAsciiDigit(s[20]) && isAsciiDigit(s[21]) &&
        isAsciiDigit(s[22]) && s[23] == 'Z';
}

pub fn isFallbackTitle(title: ([]const u8)?): bool {
    const t = title orelse return true;
    if (std.mem.startsWith(u8, t, "New session - ")) return isIsoTimestampSuffix(t[14..]);
    if (std.mem.startsWith(u8, t, "Child session - ")) return isIsoTimestampSuffix(t[16..]);
    return false;
}

pub fn sessionDisplayLabel(title: ([]const u8)?, has_parent: bool): []const u8 {
    const t = title orelse return if (has_parent) "Child session" else "New session";
    if (std.mem.startsWith(u8, t, "New session - ") && isIsoTimestampSuffix(t[14..])) return "New session";
    if (std.mem.startsWith(u8, t, "Child session - ") && isIsoTimestampSuffix(t[16..])) return "Child session";
    return t;
}

pub fn formatFallbackTitle(alloc: std.mem.Allocator, is_child: bool, iso_ts: []const u8): OwnedBytes ! UtilCoreError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try appendStr(&out, if (is_child) "Child session - " else "New session - ");
    try appendStr(&out, iso_ts);
    return out;
}

pub struct ExecuteOutputSplit { pub result: []const u8, pub rest: ([]const u8)?, pub looks_like_json: bool }

pub fn splitExecuteOutput(output: []const u8): ExecuteOutputSplit {
    const warn_idx = std.mem.indexOf(u8, output, "\n\nWarnings:\n");
    const log_idx = std.mem.indexOf(u8, output, "\n\nLogs:\n");
    let cut: usize? = null;
    if (warn_idx != null && log_idx != null) {
        const w = warn_idx orelse 0;
        const l = log_idx orelse 0;
        cut = if (w < l) w else l;
    } else if (warn_idx != null) { cut = warn_idx; }
    else if (log_idx != null) { cut = log_idx; }
    const result = if (c := cut) output[0..c] else output;
    const rest = if (c := cut) std.mem.trim(u8, output[c..], " \t\r\n") else null;
    const tr = std.mem.trim(u8, result, " \t\r\n");
    const looks_json = (tr.len >= 2 && tr[0] == '{' && tr[tr.len - 1] == '}') || (tr.len >= 2 && tr[0] == '[' && tr[tr.len - 1] == ']');
    return ExecuteOutputSplit{ .result = result, .rest = rest, .looks_like_json = looks_json };
}

pub fn isJsonRecord(json_text: []const u8): bool {
    const tr = std.mem.trim(u8, json_text, " \t\r\n");
    return tr.len >= 2 && tr[0] == '{' && tr[tr.len - 1] == '}';
}

pub struct GitUrlParts { pub scheme: []const u8, pub host: []const u8, pub owner: []const u8, pub repo: []const u8 }

fn splitGitOwnerRepo(scheme: []const u8, host: []const u8, raw_path: []const u8): GitUrlParts? {
    if (host.len == 0) return null;
    let path = raw_path;
    while (path.len > 0 && path[path.len - 1] == '/') : (path = path[0 .. path.len - 1]) {}
    if (std.mem.endsWith(u8, path, ".git")) path = path[0 .. path.len - 4];
    const slash = std.mem.indexOfScalar(u8, path, '/') orelse return null;
    const owner = path[0..slash];
    const repo = path[slash + 1 ..];
    if (owner.len == 0 || repo.len == 0) return null;
    return GitUrlParts{ .scheme = scheme, .host = host, .owner = owner, .repo = repo };
}

pub fn parseGitUrl(url: []const u8): GitUrlParts? {
    const trimmed = std.mem.trim(u8, url, " \t\r\n");
    if (trimmed.len == 0) return null;
    if (idx := std.mem.indexOf(u8, trimmed, "://")) {
        const scheme = trimmed[0..idx];
        let rest = trimmed[idx + 3 ..];
        if (at_idx := std.mem.indexOfScalar(u8, rest, '@')) rest = rest[at_idx + 1 ..];
        const slash = std.mem.indexOfScalar(u8, rest, '/') orelse return null;
        return splitGitOwnerRepo(scheme, rest[0..slash], rest[slash + 1 ..]);
    }
    const at_idx = std.mem.indexOfScalar(u8, trimmed, '@') orelse return null;
    const after_at = trimmed[at_idx + 1 ..];
    const colon = std.mem.indexOfScalar(u8, after_at, ':') orelse return null;
    return splitGitOwnerRepo("ssh", after_at[0..colon], after_at[colon + 1 ..]);
}
