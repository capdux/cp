// Hexadecimal encoding, decoding, validation, and literal parsing for alloy-primitives
// Ported from alloy-primitives/src/hex_literal.rs and const-hex integration
const std = @import("std");
import { AlloyErr, HexError } from "./errors.cp";

pub const HEX_DIGITS_LOWER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

pub const HEX_DIGITS_UPPER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
];

pub fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return null;
}

pub fn isHexDigit(c: u8): bool {
    return hexVal(c) != null;
}

pub fn stripHexPrefix(s: string): string {
    if (s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        return s[2..];
    }
    return s;
}

pub fn hasHexPrefix(s: string): bool {
    return s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
}

pub fn hexCheck(s: string): !void {
    const raw = stripHexPrefix(s);
    if ((raw.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    let i: usize = 0;
    while (i < raw.len) {
        if (!isHexDigit(raw[i])) {
            return AlloyErr.InvalidHexCharacter;
        }
        i += 1;
    }
}

pub fn hexCheckStrict(s: string): !void {
    if ((s.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    let i: usize = 0;
    while (i < s.len) {
        if (!isHexDigit(s[i])) {
            return AlloyErr.InvalidHexCharacter;
        }
        i += 1;
    }
}

pub fn hexCheckPrefixed(s: string): !void {
    if (!hasHexPrefix(s)) {
        return AlloyErr.InvalidHexCharacter;
    }
    return hexCheck(s[2..]);
}

pub fn hexEncodeToSlice(bytes: []const u8, out: []u8, upper: bool): ![]u8 {
    const needed = bytes.len * 2;
    if (out.len < needed) {
        return AlloyErr.InvalidHexLength;
    }
    const table = if (upper) HEX_DIGITS_UPPER else HEX_DIGITS_LOWER;
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        out[i * 2] = table[(b >> 4) as usize];
        out[i * 2 + 1] = table[(b & 0x0f) as usize];
        i += 1;
    }
    return out[0..needed];
}

pub fn hexEncodePrefixedToSlice(bytes: []const u8, out: []u8, upper: bool): ![]u8 {
    const needed = bytes.len * 2 + 2;
    if (out.len < needed) {
        return AlloyErr.InvalidHexLength;
    }
    out[0] = '0';
    out[1] = 'x';
    * = hexEncodeToSlice(bytes, out[2..], upper)?;
    return out[0..needed];
}

pub fn hexEncode(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, bytes.len * 2) }?;
    * = hexEncodeToSlice(bytes, out, false)?;
    return out;
}

pub fn hexEncodeUpper(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, bytes.len * 2) }?;
    * = hexEncodeToSlice(bytes, out, true)?;
    return out;
}

pub fn hexEncodePrefixed(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, bytes.len * 2 + 2) }?;
    * = hexEncodePrefixedToSlice(bytes, out, false)?;
    return out;
}

pub fn hexEncodePrefixedUpper(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, bytes.len * 2 + 2) }?;
    * = hexEncodePrefixedToSlice(bytes, out, true)?;
    return out;
}

pub fn hexDecodeToSlice(input: string, out: []u8): !usize {
    const raw = stripHexPrefix(input);
    if ((raw.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    const byte_len = raw.len / 2;
    if (out.len != byte_len) {
        return AlloyErr.InvalidHexLength;
    }
    let i: usize = 0;
    while (i < byte_len) {
        const hi = hexVal(raw[i * 2]) orelse return AlloyErr.InvalidHexCharacter;
        const lo = hexVal(raw[i * 2 + 1]) orelse return AlloyErr.InvalidHexCharacter;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return byte_len;
}

pub fn hexDecodeToSliceLoose(input: string, out: []u8): !usize {
    const raw = stripHexPrefix(input);
    if ((raw.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    const byte_len = raw.len / 2;
    if (out.len < byte_len) {
        return AlloyErr.InvalidHexLength;
    }
    let i: usize = 0;
    while (i < byte_len) {
        const hi = hexVal(raw[i * 2]) orelse return AlloyErr.InvalidHexCharacter;
        const lo = hexVal(raw[i * 2 + 1]) orelse return AlloyErr.InvalidHexCharacter;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return byte_len;
}

pub fn hexDecode(alloc: std.mem.Allocator, input: string): ![]u8 {
    const raw = stripHexPrefix(input);
    if ((raw.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    const byte_len = raw.len / 2;
    let out = unsafe { alloc.alloc(u8, byte_len) }?;
    errdefer { unsafe { alloc.free(out); } }
    let i: usize = 0;
    while (i < byte_len) {
        const hi = hexVal(raw[i * 2]) orelse return AlloyErr.InvalidHexCharacter;
        const lo = hexVal(raw[i * 2 + 1]) orelse return AlloyErr.InvalidHexCharacter;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return out;
}

pub fn hexDecodeStrict(alloc: std.mem.Allocator, input: string): ![]u8 {
    if ((input.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    const byte_len = input.len / 2;
    let out = unsafe { alloc.alloc(u8, byte_len) }?;
    errdefer { unsafe { alloc.free(out); } }
    let i: usize = 0;
    while (i < byte_len) {
        const hi = hexVal(input[i * 2]) orelse return AlloyErr.InvalidHexCharacter;
        const lo = hexVal(input[i * 2 + 1]) orelse return AlloyErr.InvalidHexCharacter;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return out;
}

// Parse hex literal allowing whitespace and underscores (matching alloy-primitives hex! macro)
pub fn parseHexLiteral(alloc: std.mem.Allocator, literal: string): ![]u8 {
    const raw = stripHexPrefix(literal);
    let cleaned: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    defer cleaned.deinit(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c == '_' || c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            i += 1;
            continue;
        }
        if (!isHexDigit(c)) {
            return AlloyErr.InvalidHexCharacter;
        }
        cleaned.append(alloc, c)?;
        i += 1;
    }
    if ((cleaned.items.len & 1) != 0) {
        return AlloyErr.OddLength;
    }
    const byte_len = cleaned.items.len / 2;
    let out = unsafe { alloc.alloc(u8, byte_len) }?;
    let j: usize = 0;
    while (j < byte_len) {
        const hi = hexVal(cleaned.items[j * 2]) orelse unreachable;
        const lo = hexVal(cleaned.items[j * 2 + 1]) orelse unreachable;
        out[j] = (hi << 4) | lo;
        j += 1;
    }
    return out;
}

// Decode left-padded hex string into fixed-size destination (e.g., "0x1a" into 32 bytes)
pub fn hexDecodeLeftPadded(input: string, out: []u8): !void {
    const raw = stripHexPrefix(input);
    if (raw.len > out.len * 2) {
        return AlloyErr.InvalidHexLength;
    }
    let k: usize = 0;
    while (k < out.len) {
        out[k] = 0;
        k += 1;
    }
    if (raw.len == 0) {
        return;
    }
    let out_idx = out.len;
    let pos = raw.len;
    while (pos > 0) {
        out_idx -= 1;
        const lo = hexVal(raw[pos - 1]) orelse return AlloyErr.InvalidHexCharacter;
        pos -= 1;
        let hi: u8 = 0;
        if (pos > 0) {
            hi = hexVal(raw[pos - 1]) orelse return AlloyErr.InvalidHexCharacter;
            pos -= 1;
        }
        out[out_idx] = (hi << 4) | lo;
    }
}

// Format hex string with optional 0x prefix, skipping leading zeros (Ethereum JSON-RPC Quantity format)
pub fn hexEncodeQuantity(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let start: usize = 0;
    while (start < bytes.len && bytes[start] == 0) {
        start += 1;
    }
    if (start == bytes.len) {
        let z = unsafe { alloc.alloc(u8, 3) }?;
        z[0] = '0';
        z[1] = 'x';
        z[2] = '0';
        return z;
    }
    const first = bytes[start];
    const skip_high = (first >> 4) == 0;
    const rem_bytes = bytes.len - start;
    const hex_chars = rem_bytes * 2 - (if (skip_high) 1 as usize else 0 as usize);
    let out = unsafe { alloc.alloc(u8, 2 + hex_chars) }?;
    out[0] = '0';
    out[1] = 'x';
    let pos: usize = 2;
    if (skip_high) {
        out[pos] = HEX_DIGITS_LOWER[(first & 0x0f) as usize];
        pos += 1;
    } else {
        out[pos] = HEX_DIGITS_LOWER[(first >> 4) as usize];
        out[pos + 1] = HEX_DIGITS_LOWER[(first & 0x0f) as usize];
        pos += 2;
    }
    let i = start + 1;
    while (i < bytes.len) {
        out[pos] = HEX_DIGITS_LOWER[(bytes[i] >> 4) as usize];
        out[pos + 1] = HEX_DIGITS_LOWER[(bytes[i] & 0x0f) as usize];
        pos += 2;
        i += 1;
    }
    return out;
}

pub fn hexDecodeQuantity(alloc: std.mem.Allocator, input: string): ![]u8 {
    if (!hasHexPrefix(input)) {
        return AlloyErr.InvalidHexCharacter;
    }
    const raw = input[2..];
    if (raw.len == 0) {
        return AlloyErr.InvalidHexLength;
    }
    if (raw.len > 1 && raw[0] == '0') {
        return AlloyErr.InvalidHexCharacter;
    }
    const byte_len = (raw.len + 1) / 2;
    let out = unsafe { alloc.alloc(u8, byte_len) }?;
    errdefer { unsafe { alloc.free(out); } }
    hexDecodeLeftPadded(raw, out)?;
    return out;
}

pub fn hexEncodeTruncated(alloc: std.mem.Allocator, bytes: []const u8, max_bytes: usize): ![]u8 {
    if (bytes.len <= max_bytes) {
        return hexEncodePrefixed(alloc, bytes);
    }
    const half = max_bytes / 2;
    const head = hexEncode(alloc, bytes[0..half])?;
    defer { unsafe { alloc.free(head); } }
    const tail = hexEncode(alloc, bytes[(bytes.len - half)..])?;
    defer { unsafe { alloc.free(tail); } }
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "0x")?;
    out.appendSlice(alloc, head)?;
    out.appendSlice(alloc, "..")?;
    out.appendSlice(alloc, tail)?;
    return out.toOwnedSlice(alloc);
}

pub fn validateHexWithError(s: string, require_prefix: bool): HexError? {
    let raw = s;
    if (require_prefix) {
        if (!hasHexPrefix(s)) {
            return HexError.missingPrefix();
        }
        raw = s[2..];
    } else if (hasHexPrefix(s)) {
        raw = s[2..];
    }
    if ((raw.len & 1) != 0) {
        return HexError.oddLength(raw.len);
    }
    let i: usize = 0;
    while (i < raw.len) {
        if (!isHexDigit(raw[i])) {
            return HexError.invalidChar(raw[i], i);
        }
        i += 1;
    }
    return null;
}

pub struct HexBuffer {
    pub data: [132]u8 = [0; 132];
    pub len: usize = 0;

    pub fn asStr(): string {
        return _.data[0.._.len];
    }

    pub static fn formatBytes(bytes: []const u8, prefixed: bool, upper: bool): !HexBuffer {
        const needed = bytes.len * 2 + (if (prefixed) 2 as usize else 0 as usize);
        if (needed > 132) {
            return AlloyErr.InvalidHexLength;
        }
        let hb = HexBuffer{};
        hb.len = needed;
        if (prefixed) {
            * = hexEncodePrefixedToSlice(bytes, hb.data[0..needed], upper)?;
        } else {
            * = hexEncodeToSlice(bytes, hb.data[0..needed], upper)?;
        }
        return hb;
    }
}
