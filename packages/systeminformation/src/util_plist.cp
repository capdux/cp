// Apple XML plist parser, Semver comparator, container/image/drive sanitizers,
// hex-to-binary converter, line grepper, and 12h time parser.
// Ported from systeminformation/lib/util.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    isAsciiDigit,
    isAsciiHex,
    isAsciiAlpha,
    isAsciiAlnum,
    toInt,
    toI64,
    toU32,
} from "./util.cp";

// ============================================================================
// Apple XML `<plist>` Parser (mirrors `util.plistParser`)
// ============================================================================

/// Extracts the string value following `<key>target_key</key>` in Apple XML plist text.
/// Handles `<string>`, `<integer>`, `<real>`, `<date>`, `<true/>`, and `<false/>`.
pub fn plistGetValue(xml: []const u8, target_key: []const u8): []const u8 {
    let pos: usize = 0;
    while (pos < xml.len) {
        const k_open = std.mem.indexOf(u8, xml[pos..], "<key>") orelse return "";
        const k_start = pos + k_open + 5;
        const k_close = std.mem.indexOf(u8, xml[k_start..], "</key>") orelse return "";
        const key_name = trimSpaces(xml[k_start .. k_start + k_close]);
        pos = k_start + k_close + 6;

        if (!eqlIgnoreCase(key_name, target_key)) continue;

        // Skip whitespace to next tag
        while (pos < xml.len and (xml[pos] == ' ' or xml[pos] == '\t' or xml[pos] == '\r' or xml[pos] == '\n')) {
            pos += 1;
        }
        if (pos >= xml.len or xml[pos] != '<') return "";

        if (startsWithIgnoreCase(xml[pos..], "<true/>") or startsWithIgnoreCase(xml[pos..], "<true />")) {
            return "true";
        }
        if (startsWithIgnoreCase(xml[pos..], "<false/>") or startsWithIgnoreCase(xml[pos..], "<false />")) {
            return "false";
        }

        const tag_end = std.mem.indexOfScalar(u8, xml[pos..], '>') orelse return "";
        const val_start = pos + tag_end + 1;
        const next_lt = std.mem.indexOfScalar(u8, xml[val_start..], '<') orelse return "";
        return trimSpaces(xml[val_start .. val_start + next_lt]);
    }
    return "";
}

pub fn plistGetBool(xml: []const u8, target_key: []const u8): bool {
    const v = plistGetValue(xml, target_key);
    return eqlIgnoreCase(v, "true") or eqlIgnoreCase(v, "yes") or eqlIgnoreCase(v, "1");
}

pub fn plistGetI64(xml: []const u8, target_key: []const u8, fallback: i64): i64 {
    const v = plistGetValue(xml, target_key);
    if (v.len == 0) return fallback;
    return toI64(v, fallback);
}

// ============================================================================
// Semantic Version Comparator (mirrors `util.semverCompare`)
// ============================================================================

/// Compares two semantic version strings (e.g. `"5.33.32"` vs `"5.33.10"`).
/// Returns `-1` if `v1 < v2`, `0` if equal, `1` if `v1 > v2`.
pub fn semverCompare(v1: []const u8, v2: []const u8): i32 {
    const s1 = std.mem.trimStart(u8, trimSpaces(v1), "vV");
    const s2 = std.mem.trimStart(u8, trimSpaces(v2), "vV");

    let it1 = std.mem.splitScalar(u8, s1, '.');
    let it2 = std.mem.splitScalar(u8, s2, '.');

    let idx: usize = 0;
    while (idx < 4) : (idx += 1) {
        const p1 = it1.next() orelse "0";
        const p2 = it2.next() orelse "0";
        const n1 = toU32(p1, 0);
        const n2 = toU32(p2, 0);
        if (n1 < n2) return -1;
        if (n1 > n2) return 1;
    }
    return 0;
}

// ============================================================================
// Container ID, Image ID, Drive Letter & General Sanitizers
// ============================================================================

/// Sanitizes a Docker container ID (allows only hex chars, alnum, `-`, `_`).
pub fn sanitizeContainerId(s: []const u8, out: []u8): []const u8 {
    let pos: usize = 0;
    for (c of s) {
        if (pos >= out.len) break;
        if (isAsciiAlnum(c) or c == '-' or c == '_' or c == '.') {
            out[pos] = c;
            pos += 1;
        }
    }
    return out[0..pos];
}

/// Sanitizes a Docker image ID/tag (allows alnum, `:`, `/`, `.`, `-`, `_`, `@`).
pub fn sanitizeImageId(s: []const u8, out: []u8): []const u8 {
    let pos: usize = 0;
    for (c of s) {
        if (pos >= out.len) break;
        if (isAsciiAlnum(c) or c == ':' or c == '/' or c == '.' or c == '-' or c == '_' or c == '@') {
            out[pos] = c;
            pos += 1;
        }
    }
    return out[0..pos];
}

/// Extracts and uppercases a single Windows drive letter (e.g. `"c:\\"` -> `'C'`), or `0` if invalid.
pub fn sanitizeDriveLetter(s: []const u8): u8 {
    const t = trimSpaces(s);
    if (t.len == 0) return 0;
    const c = t[0];
    if (c >= 'a' and c <= 'z') return c - 32;
    if (c >= 'A' and c <= 'Z') return c;
    return 0;
}

/// Prototype pollution key guard matching upstream `util.isProtoKey`.
pub fn isProtoKey(key: []const u8): bool {
    return eqlIgnoreCase(key, "__proto__") or
        eqlIgnoreCase(key, "constructor") or
        eqlIgnoreCase(key, "prototype");
}

// ============================================================================
// Hex-to-Binary, Split-By-Number, Grep, and 12-Hour Time Parsers
// ============================================================================

/// Converts a hexadecimal string into an ASCII binary string (4 bits per hex nibble).
pub fn hex2bin(hex: []const u8, out: []u8): []const u8 {
    let s = trimSpaces(hex);
    if (std.mem.startsWith(u8, s, "0x") or std.mem.startsWith(u8, s, "0X")) {
        s = s[2..];
    }
    let pos: usize = 0;
    for (c of s) {
        if (pos + 4 > out.len) break;
        const nibble: u4 = if (c >= '0' and c <= '9')
            @intCast(c - '0')
        else if (c >= 'a' and c <= 'f')
            @intCast(c - 'a' + 10)
        else if (c >= 'A' and c <= 'F')
            @intCast(c - 'A' + 10)
        else
            continue;
        out[pos + 0] = if ((nibble & 0x8) != 0) '1' else '0';
        out[pos + 1] = if ((nibble & 0x4) != 0) '1' else '0';
        out[pos + 2] = if ((nibble & 0x2) != 0) '1' else '0';
        out[pos + 3] = if ((nibble & 0x1) != 0) '1' else '0';
        pos += 4;
    }
    return out[0..pos];
}

pub struct SplitNumberParts {
    pub prefix: []const u8 = "",
    pub suffix: []const u8 = "",
}

/// Splits a string at the first numeric digit (mirrors `util.splitByNumber`).
pub fn splitByNumber(s: []const u8): SplitNumberParts {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (isAsciiDigit(s[i])) {
            return SplitNumberParts{
                .prefix = trimSpaces(s[0..i]),
                .suffix = trimSpaces(s[i..]),
            };
        }
    }
    return SplitNumberParts{ .prefix = trimSpaces(s), .suffix = "" };
}

/// Filters multi-line text, returning all lines containing `pattern` (case-insensitive).
pub fn grepLines(allocator: std.mem.Allocator, text: []const u8, pattern: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = std.mem.trimEnd(u8, raw, "\r");
        if (containsIgnoreCase(line, pattern)) {
            out.appendSlice(allocator, line)?;
            out.append(allocator, '\n')?;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Parses a 12-hour or 24-hour clock string (e.g. `"2:35:10 PM"` -> `"14:35:10"`).
pub fn parseTime12h(raw: []const u8, out: []u8): []const u8 {
    const s = trimSpaces(raw);
    if (s.len == 0) return "";
    const is_pm = containsIgnoreCase(s, "PM");
    const is_am = containsIgnoreCase(s, "AM");

    let parts: [3]u32 = std.mem.zeroes([3]u32);
    let idx: usize = 0;
    let it = std.mem.splitScalar(u8, s, ':');
    while (p := it.next()) {
        if (idx >= 3) break;
        parts[idx] = toU32(p, 0);
        idx += 1;
    }
    if (idx < 2) return "";

    let hour = parts[0];
    if (is_pm and hour < 12) hour += 12;
    if (is_am and hour == 12) hour = 0;
    const min = @min(parts[1], 59);
    const sec = @min(parts[2], 59);

    return std.fmt.bufPrint(out, "{d:0>2}:{d:0>2}:{d:0>2}", .{ hour % 24, min, sec }) catch "";
}
