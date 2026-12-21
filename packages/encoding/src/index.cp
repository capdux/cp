// Source: npm/encoding@0.1.14 (https://github.com/andris9/encoding, MIT) | Upstream LOC: 83 -> CP LOC: 90 (108.4%)
const std = @import("std");
import { Charset, parseCharset, decodeToUtf8, encodeFromUtf8 } from "../../iconv-lite/src/index.cp";

fn isDigits(s: string): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

fn stripOptSep(s: string): string {
    if (s.len > 0 && (s[0] == '-' || s[0] == '_')) return s[1..];
    return s;
}

fn fmtPrefixed(alloc: std.mem.Allocator, prefix: string, digits: string): !string {
    let out = try unsafe { alloc.alloc(u8, prefix.len + digits.len) };
    @memcpy(out[0..prefix.len], prefix);
    @memcpy(out[prefix.len..], digits);
    return out;
}

pub fn checkEncoding(alloc: std.mem.Allocator, name: string): !string {
    const trimmed = std.mem.trim(u8, name, " \t\r\n");
    let up = try unsafe { alloc.alloc(u8, trimmed.len) };
    for (i of 0..trimmed.len) {
        const c = trimmed[i];
        up[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
    }
    if (std.mem.startsWith(u8, up, "LATIN")) {
        const rest = stripOptSep(up[5..]);
        if (isDigits(rest)) { defer unsafe { alloc.free(up); } return try fmtPrefixed(alloc, "ISO-8859-", rest); }
    }
    if (std.mem.startsWith(u8, up, "WINDOWS")) {
        const rest = stripOptSep(up[7..]);
        if (isDigits(rest)) { defer unsafe { alloc.free(up); } return try fmtPrefixed(alloc, "WINDOWS-", rest); }
    } else if (std.mem.startsWith(u8, up, "WIN")) {
        const rest = stripOptSep(up[3..]);
        if (isDigits(rest)) { defer unsafe { alloc.free(up); } return try fmtPrefixed(alloc, "WINDOWS-", rest); }
    }
    if (std.mem.startsWith(u8, up, "UTF")) {
        const rest = stripOptSep(up[3..]);
        if (isDigits(rest)) { defer unsafe { alloc.free(up); } return try fmtPrefixed(alloc, "UTF-", rest); }
    }
    if (std.mem.eql(u8, up, "KS_C_5601-1987")) {
        unsafe { alloc.free(up); }
        return try unsafe { alloc.dupe(u8, "CP949") };
    }
    if (std.mem.eql(u8, up, "US-ASCII") || std.mem.eql(u8, up, "US_ASCII") || std.mem.eql(u8, up, "USASCII")) {
        unsafe { alloc.free(up); }
        return try unsafe { alloc.dupe(u8, "ASCII") };
    }
    return up;
}

pub fn convertIconvLite(alloc: std.mem.Allocator, input: []const u8, to: string, from_enc: string): ![]u8 {
    const from_cs = parseCharset(from_enc);
    const to_cs = parseCharset(to);
    if (from_cs == .Unknown || to_cs == .Unknown) return try unsafe { alloc.dupe(u8, input) };
    if (to_cs == .Utf8) {
        let buf = try unsafe { alloc.alloc(u8, input.len * 4 + 4) };
        defer { unsafe { alloc.free(buf); } }
        const n = decodeToUtf8(input, from_cs, false, buf);
        return try unsafe { alloc.dupe(u8, buf[0..n]) };
    }
    if (from_cs == .Utf8) {
        let buf = try unsafe { alloc.alloc(u8, input.len * 4 + 4) };
        defer { unsafe { alloc.free(buf); } }
        const n = encodeFromUtf8(input, to_cs, false, buf);
        return try unsafe { alloc.dupe(u8, buf[0..n]) };
    }
    let mid = try unsafe { alloc.alloc(u8, input.len * 4 + 4) };
    defer { unsafe { alloc.free(mid); } }
    const mn = decodeToUtf8(input, from_cs, false, mid);
    let out = try unsafe { alloc.alloc(u8, mn * 4 + 4) };
    defer { unsafe { alloc.free(out); } }
    const on = encodeFromUtf8(mid[0..mn], to_cs, false, out);
    return try unsafe { alloc.dupe(u8, out[0..on]) };
}

pub fn convert(alloc: std.mem.Allocator, input: []const u8, to: string, from_enc: string): ![]u8 {
    const f = try checkEncoding(alloc, if (from_enc.len == 0) "UTF-8" else from_enc);
    defer { unsafe { alloc.free(f); } }
    const t = try checkEncoding(alloc, if (to.len == 0) "UTF-8" else to);
    defer { unsafe { alloc.free(t); } }
    if (std.mem.eql(u8, f, t)) return try unsafe { alloc.dupe(u8, input) };
    return try convertIconvLite(alloc, input, t, f);
}
