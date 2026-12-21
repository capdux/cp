// Helper utilities: JSON helpers, form-urlencoded codec, scope normalization, file I/O, PEM/DER helpers

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { hexCharUpper, hexVal, isSpace, strEq, trim } from "cap:ascii";
import { Base64Variant, decodeAlloc } from "cap:base64";
import { exists, readFileSync, writeFileSync } from "cap:fs";
import { OAuthErr } from "./error.cp";
import { ApplicationSecret, ConsoleApplicationSecret } from "./types.cp";

/// Key-value pair for `application/x-www-form-urlencoded` encoding/decoding.
pub struct FormPair {
    key: []const u8 = "",
    value: []const u8 = "",
}

/// Owned decoded key-value pair from `application/x-www-form-urlencoded`.
pub struct OwnedFormPair {
    key: []u8 = [],
    value: []u8 = [],

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.key = [];
        _.value = [];
    }
}

/// Joins a slice of strings with `separator` (matches upstream `helper::join`).
pub fn joinStrings(alloc: std.mem.Allocator, pieces: []const ([]const u8), separator: []const u8): ([]u8)! {
    if (pieces.len == 0) return unsafe { alloc.alloc(u8, 0) };
    let total: usize = separator.len * (pieces.len - 1);
    for (p of pieces) total += p.len;

    let out = unsafe { alloc.alloc(u8, total) }?;
    let pos: usize = 0;
    let idx: usize = 0;
    while (idx < pieces.len) : (idx += 1) {
        if (idx > 0 && separator.len > 0) {
            @memcpy(out[pos .. pos + separator.len], separator);
            pos += separator.len;
        }
        const p = pieces[idx];
        if (p.len > 0) {
            @memcpy(out[pos .. pos + p.len], p);
            pos += p.len;
        }
    }
    return out;
}

/// Normalizes a list of scopes by sorting lexicographically and deduplicating.
pub fn normalizeScopes(alloc: std.mem.Allocator, scopes: []const ([]const u8)): ([][]const u8)! {
    if (scopes.len == 0) return unsafe { alloc.alloc([]const u8, 0) };
    let tmp = unsafe { alloc.alloc([]const u8, scopes.len) }?;
    defer { unsafe { alloc.free(tmp); } }
    for (i of 0..scopes.len) tmp[i] = scopes[i];

    let a: usize = 1;
    while (a < tmp.len) : (a += 1) {
        const key = tmp[a];
        let b: usize = a;
        while (b > 0 && std.mem.order(u8, tmp[b - 1], key) == .gt) {
            tmp[b] = tmp[b - 1];
            b -= 1;
        }
        tmp[b] = key;
    }

    let w: usize = 1;
    let r: usize = 1;
    while (r < tmp.len) : (r += 1) {
        if (!strEq(tmp[r], tmp[w - 1])) {
            tmp[w] = tmp[r];
            w += 1;
        }
    }
    let result = unsafe { alloc.alloc([]const u8, w) }?;
    for (k of 0..w) result[k] = tmp[k];
    return result;
}

/// Returns true if byte `b` is unreserved in WHATWG `application/x-www-form-urlencoded`.
pub fn isFormUrlSafe(b: u8): bool {
    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9') ||
        b == '*' || b == '-' || b == '.' || b == '_';
}

/// Appends a single `application/x-www-form-urlencoded` encoded string to `out`.
pub fn appendFormEncoded(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): ! {
    for (b of s) {
        if (b == ' ') {
            out.append(alloc, '+')?;
        } else if (isFormUrlSafe(b)) {
            out.append(alloc, b)?;
        } else {
            out.append(alloc, '%')?;
            out.append(alloc, hexCharUpper(b >> 4))?;
            out.append(alloc, hexCharUpper(b & 0x0F))?;
        }
    }
}

/// Encodes key-value pairs as `application/x-www-form-urlencoded`.
pub fn formUrlEncodePairs(alloc: std.mem.Allocator, pairs: []const FormPair): ([]u8)! {
    let buf = OwnedBytes.init(alloc);
    for (idx of 0..pairs.len) {
        if (idx > 0) buf.appendByte('&')?;
        appendFormEncoded(alloc, *buf, pairs[idx].key)?;
        buf.appendByte('=')?;
        appendFormEncoded(alloc, *buf, pairs[idx].value)?;
    }
    return buf.toOwnedSlice();
}

/// Decodes a single `application/x-www-form-urlencoded` component (`+` -> space, `%XX` -> byte).
pub fn formUrlDecodeComponent(alloc: std.mem.Allocator, input: []const u8): ([]u8)! {
    let buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b == '+') {
            buf.appendByte(' ')?;
            i += 1;
        } else if (b == '%' && i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null && lo != null) {
                buf.appendByte((hi.? << 4) | lo.?)?;
                i += 3;
            } else {
                buf.appendByte(b)?;
                i += 1;
            }
        } else {
            buf.appendByte(b)?;
            i += 1;
        }
    }
    return buf.toOwnedSlice();
}

/// Parses an `application/x-www-form-urlencoded` query/body string into owned key-value pairs.
pub fn formUrlDecodePairs(alloc: std.mem.Allocator, query: []const u8): ([]OwnedFormPair)! {
    let list = std.ArrayList(OwnedFormPair).empty;
    errdefer { for (*p of list.items) p.deinit(alloc); list.deinit(alloc); }
    if (query.len == 0) return list.toOwnedSlice(alloc);

    let start: usize = 0;
    while (start <= query.len) {
        let end: usize = start;
        while (end < query.len && query[end] != '&') : (end += 1) {}
        const seg = query[start..end];
        if (seg.len > 0) {
            let eq_pos: usize? = null;
            let j: usize = 0;
            while (j < seg.len) : (j += 1) {
                if (seg[j] == '=') { eq_pos = j; break; }
            }
            const raw_k = if (eq := eq_pos) seg[0..eq] else seg;
            const raw_v = if (eq := eq_pos) seg[eq + 1 ..] else "";
            const k = formUrlDecodeComponent(alloc, raw_k)?;
            errdefer { unsafe { alloc.free(k); } }
            const v = formUrlDecodeComponent(alloc, raw_v)?;
            list.append(alloc, OwnedFormPair{ key: k, value: v })?;
        }
        if (end >= query.len) break;
        start = end + 1;
    }
    return list.toOwnedSlice(alloc);
}

/// Percent-encodes a string using the upstream `QUERY_SET` (controls + space, `"`, `#`, `<`, `>`).
pub fn percentEncodeQuerySet(alloc: std.mem.Allocator, input: []const u8): ([]u8)! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);
    for (b of input) {
        if (b <= 0x1F || b >= 0x7F || b == ' ' || b == '"' || b == '#' || b == '<' || b == '>') {
            buf.append(alloc, '%')?;
            buf.append(alloc, hexCharUpper(b >> 4))?;
            buf.append(alloc, hexCharUpper(b & 0x0F))?;
        } else {
            buf.append(alloc, b)?;
        }
    }
    return buf.toOwnedSlice(alloc);
}

pub fn parseJsonValue(alloc: std.mem.Allocator, json_bytes: []const u8): std.json.Value! {
    return std.json.parseFromSliceLeaky(std.json.Value, alloc, json_bytes, .{}) catch return OAuthErr.JsonError;
}

pub fn jsonGetField(val: std.json.Value, key: []const u8): std.json.Value? {
    return switch (val) {
        .object obj => obj.get(key),
        else => null,
    };
}

pub fn jsonGetString(val: std.json.Value, key: []const u8): ([]const u8)? {
    const field = jsonGetField(val, key) ?? return null;
    return switch (field) {
        .string s => s,
        else => null,
    };
}

pub fn jsonGetI64(val: std.json.Value, key: []const u8): i64? {
    const field = jsonGetField(val, key) ?? return null;
    return switch (field) {
        .integer n => n,
        .float f => @as(i64, @intFromFloat(f)),
        else => null,
    };
}

pub fn jsonGetBool(val: std.json.Value, key: []const u8): bool? {
    const field = jsonGetField(val, key) ?? return null;
    return switch (field) {
        .bool b => b,
        else => null,
    };
}

/// Appends a JSON-escaped, double-quoted string to `out`.
pub fn appendJsonEscapedString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): ! {
    out.append(alloc, '"')?;
    for (b of s) {
        switch (b) {
            '"' => out.appendSlice(alloc, "\\\"")?,
            '\\' => out.appendSlice(alloc, "\\\\")?,
            '\n' => out.appendSlice(alloc, "\\n")?,
            '\r' => out.appendSlice(alloc, "\\r")?,
            '\t' => out.appendSlice(alloc, "\\t")?,
            0x08 => out.appendSlice(alloc, "\\b")?,
            0x0C => out.appendSlice(alloc, "\\f")?,
            else => {
                if (b < 0x20) {
                    out.appendSlice(alloc, "\\u00")?;
                    out.append(alloc, hexCharUpper(b >> 4))?;
                    out.append(alloc, hexCharUpper(b & 0x0F))?;
                } else {
                    out.append(alloc, b)?;
                }
            },
        }
    }
    out.append(alloc, '"')?;
}

/// Appends a signed 64-bit decimal integer to `out`.
pub fn appendInt64(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: i64): ! {
    let tmp: [32]u8 = undefined;
    let v: u64 = if (val < 0) (0 -% val) as u64 else val as u64;
    if (val < 0) out.append(alloc, '-')?;
    if (v == 0) { out.append(alloc, '0')?; return; }
    let idx: usize = 0;
    while (v > 0) {
        tmp[idx] = '0' + ((v % 10) as u8);
        v /= 10;
        idx += 1;
    }
    while (idx > 0) {
        idx -= 1;
        out.append(alloc, tmp[idx])?;
    }
}

/// Parses an ApplicationSecret from Google Console JSON bytes (`{"installed":...}` or `{"web":...}`).
pub fn parseApplicationSecret(alloc: std.mem.Allocator, secret_bytes: []const u8): ApplicationSecret! {
    let console = ConsoleApplicationSecret.fromJson(alloc, secret_bytes)?;
    return console.intoApplicationSecret(alloc);
}

/// Reads an ApplicationSecret from a JSON file on disk.
pub fn readApplicationSecret(alloc: std.mem.Allocator, path: []const u8): ApplicationSecret! {
    const data = readFileBytes(alloc, path)?;
    defer { unsafe { alloc.free(data); } }
    return parseApplicationSecret(alloc, data);
}

/// Reads a file from disk into an owned byte buffer via `cap:fs`.
pub fn readFileBytes(alloc: std.mem.Allocator, path: []const u8): ([]u8)! {
    if (!exists(path)) return OAuthErr.LowLevelError;
    const raw = readFileSync(path);
    return unsafe { alloc.dupe(u8, raw) };
}

/// Writes bytes to a file on disk via `cap:fs`.
pub fn writeFileBytes(path: []const u8, data: []const u8): ! {
    writeFileSync(path, data);
}

/// Decoded PEM private key metadata.
pub struct DecodedPemKey {
    label: []u8 = [],
    der: []u8 = [],

    fn isPkcs8(): bool { return strEq(_.label, "PRIVATE KEY"); }
    fn isPkcs1Rsa(): bool { return strEq(_.label, "RSA PRIVATE KEY"); }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.label.len > 0) unsafe { alloc.free(_.label); }
        if (_.der.len > 0) unsafe { alloc.free(_.der); }
        _.label = [];
        _.der = [];
    }
}

/// Returns current UTC Unix timestamp in seconds via POSIX `time(NULL)`.
pub fn nowUnixSec(): i64 {
    return @as(i64, @intCast(std.c.time(null)));
}

fn daysFromCivil(year_in: i64, month: u8, day: u8): i64 {
    const y: i64 = if (month <= 2) (year_in - 1) else year_in;
    const era: i64 = @divFloor(y, 400);
    const yoe: i64 = y - era * 400;
    const m: i64 = @as(i64, month);
    const doy: i64 = @divFloor(153 * (if (m > 2) (m - 3) else (m + 9)) + 2, 5) + @as(i64, day) - 1;
    const doe: i64 = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

fn parseTwoDigits(s: []const u8, pos: usize): u8? {
    if (pos + 2 > s.len) return null;
    const a = s[pos];
    const b = s[pos + 1];
    if (a < '0' || a > '9' || b < '0' || b > '9') return null;
    return (a - '0') * 10 + (b - '0');
}

/// Parses an RFC 3339 UTC/offset timestamp (e.g. `"2030-01-01T00:00:00Z"`) into UTC Unix seconds.
pub fn parseRfc3339UnixSec(s: []const u8): i64? {
    if (s.len < 20) return null;
    if (s[4] != '-' || s[7] != '-' || s[13] != ':' || s[16] != ':') return null;
    if (s[10] != 'T' && s[10] != 't' && s[10] != ' ') return null;
    const y_hi = parseTwoDigits(s, 0) ?? return null;
    const y_lo = parseTwoDigits(s, 2) ?? return null;
    const year: i64 = @as(i64, y_hi) * 100 + @as(i64, y_lo);
    const month = parseTwoDigits(s, 5) ?? return null;
    const day = parseTwoDigits(s, 8) ?? return null;
    const hour = parseTwoDigits(s, 11) ?? return null;
    const minute = parseTwoDigits(s, 14) ?? return null;
    const second = parseTwoDigits(s, 17) ?? return null;
    if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 60) return null;

    let pos: usize = 19;
    if (pos < s.len && s[pos] == '.') {
        pos += 1;
        while (pos < s.len && s[pos] >= '0' && s[pos] <= '9') : (pos += 1) {}
    }
    if (pos >= s.len) return null;

    let offset_sec: i64 = 0;
    if (s[pos] == 'Z' || s[pos] == 'z') {
        if (pos + 1 != s.len) return null;
    } else if (s[pos] == '+' || s[pos] == '-') {
        if (pos + 6 != s.len || s[pos + 3] != ':') return null;
        const tz_h = parseTwoDigits(s, pos + 1) ?? return null;
        const tz_m = parseTwoDigits(s, pos + 4) ?? return null;
        if (tz_h > 23 || tz_m > 59) return null;
        const mag: i64 = (@as(i64, tz_h) * 60 + @as(i64, tz_m)) * 60;
        offset_sec = if (s[pos] == '+') mag else (0 - mag);
    } else {
        return null;
    }

    const days = daysFromCivil(year, month, day);
    return days * 86400 + @as(i64, hour) * 3600 + @as(i64, minute) * 60 + @as(i64, second) - offset_sec;
}

/// Decodes a PEM-encoded private key block using `cap:base64`.
pub fn parsePemPrivateKey(alloc: std.mem.Allocator, pem_text: []const u8): DecodedPemKey! {
    const trimmed = trim(pem_text);
    const begin_prefix = "-----BEGIN ";
    const dashes = "-----";
    const end_prefix = "-----END ";

    const begin_idx = std.mem.indexOf(u8, trimmed, begin_prefix) ?? return OAuthErr.SigningError;
    const label_start = begin_idx + begin_prefix.len;
    const label_end_rel = std.mem.indexOf(u8, trimmed[label_start..], dashes) ?? return OAuthErr.SigningError;
    if (label_end_rel == 0) return OAuthErr.SigningError;
    const label = trimmed[label_start .. label_start + label_end_rel];
    if (!strEq(label, "PRIVATE KEY") && !strEq(label, "RSA PRIVATE KEY")) {
        return OAuthErr.SigningError;
    }

    const body_start = label_start + label_end_rel + dashes.len;
    const end_rel = std.mem.indexOf(u8, trimmed[body_start..], end_prefix) ?? return OAuthErr.SigningError;
    const raw_body = trimmed[body_start .. body_start + end_rel];

    // Strip ASCII whitespace from base64 body before decoding.
    let clean_b64 = OwnedBytes.init(alloc);
    for (b of raw_body) {
        if (!isSpace(b)) clean_b64.appendByte(b)?;
    }
    if (clean_b64.items.len == 0) return OAuthErr.SigningError;

    const der = decodeAlloc(alloc, clean_b64.items, Base64Variant.Standard) catch return OAuthErr.SigningError;
    errdefer { unsafe { alloc.free(der); } }
    const label_copy = unsafe { alloc.dupe(u8, label) }?;
    return DecodedPemKey{ label: label_copy, der: der };
}
