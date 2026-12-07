// Serialization & deserialization codecs for `EnumSet<T>` mirroring `enumset` serde support:
// JSON array of variant names, JSON integer bitmask, hex string, binary string, and LE bytes.

const std = @import("std");
import { EnumMeta } from "./traits.cp";
import { EnumSet } from "./impl_set.cp";

/// Serialization format mode mirroring `#[enumset(serialize_repr = ...)]`.
pub enum SerdeMode {
    /// Serialize as unsigned integer bitmask (e.g. `5`).
    Bitmask,
    /// Serialize as JSON array of variant names (e.g. `["Read","Execute"]`).
    ListOfNames,
    /// Serialize as lowercase hexadecimal bitmask string (e.g. `"0x05"`).
    HexString,
    /// Serialize as binary bitmask string (e.g. `"0b00101"`).
    BinaryString,
}

/// Errors returned by `enumset` serialization/deserialization helpers.
pub err SerdeError {
    BufferTooSmall,
    InvalidSyntax,
    UnknownVariant,
    InvalidBits,
    Overflow,
}

/// Formats `set` as a JSON array of quoted variant names (e.g. `["Read","Write"]`) into `buf`.
pub fn toJsonArray(comptime T: type, set: EnumSet<T>, buf: []u8): SerdeError![]const u8 {
    if (buf.len < 2) return SerdeError.BufferTooSmall;
    buf[0] = '[';
    let pos: usize = 1;
    let it = set.iter();
    let first = true;
    while (v := it.next()) {
        const name = EnumMeta(T).variantName(v);
        const extra: usize = (if (first) @as(usize, 0) else @as(usize, 1)) + name.len + 2;
        if (pos + extra + 1 > buf.len) return SerdeError.BufferTooSmall;
        if (!first) {
            buf[pos] = ',';
            pos += 1;
        }
        buf[pos] = '"';
        pos += 1;
        @memcpy(buf[pos..pos + name.len], name);
        pos += name.len;
        buf[pos] = '"';
        pos += 1;
        first = false;
    }
    buf[pos] = ']';
    pos += 1;
    return buf[0..pos];
}

/// Parses a JSON array of quoted variant names (e.g. `["Read", "Write"]`) into an `EnumSet<T>`.
pub fn fromJsonArray(comptime T: type, json: []const u8): SerdeError!EnumSet<T> {
    const trimmed = std.mem.trim(u8, json, " \t\r\n");
    if (trimmed.len < 2 or trimmed[0] != '[' or trimmed[trimmed.len - 1] != ']') {
        return SerdeError.InvalidSyntax;
    }
    let set = EnumSet(T).empty();
    const inner = std.mem.trim(u8, trimmed[1..trimmed.len - 1], " \t\r\n");
    if (inner.len == 0) return set;

    let i: usize = 0;
    while (i < inner.len) {
        while (i < inner.len and (inner[i] == ' ' or inner[i] == '\t' or inner[i] == '\r' or inner[i] == '\n')) {
            i += 1;
        }
        if (i >= inner.len or inner[i] != '"') return SerdeError.InvalidSyntax;
        i += 1;
        const name_start = i;
        while (i < inner.len and inner[i] != '"') {
            i += 1;
        }
        if (i >= inner.len) return SerdeError.InvalidSyntax;
        const name = inner[name_start..i];
        i += 1; // skip closing quote

        if (v := EnumMeta(T).fromName(name)) {
            * = set.insert(v);
        } else {
            return SerdeError.UnknownVariant;
        }

        while (i < inner.len and (inner[i] == ' ' or inner[i] == '\t' or inner[i] == '\r' or inner[i] == '\n')) {
            i += 1;
        }
        if (i < inner.len) {
            if (inner[i] != ',') return SerdeError.InvalidSyntax;
            i += 1;
        }
    }
    return set;
}

/// Formats `set` as a decimal integer bitmask string (for sets fitting in `u64`).
pub fn toJsonMask(comptime T: type, set: EnumSet<T>, buf: []u8): SerdeError![]const u8 {
    const bits = set.asU64Truncated();
    return std.fmt.bufPrint(buf, "{d}", .{ bits }) catch return SerdeError.BufferTooSmall;
}

/// Parses a decimal integer bitmask string into an `EnumSet<T>`.
/// When `deny_unknown` is true, returns `SerdeError.InvalidBits` if unknown bits are set.
pub fn fromJsonMask(comptime T: type, text: []const u8, deny_unknown: bool): SerdeError!EnumSet<T> {
    const trimmed = std.mem.trim(u8, text, " \t\r\n");
    if (trimmed.len == 0) return SerdeError.InvalidSyntax;
    const val = std.fmt.parseInt(u64, trimmed, 10) catch return SerdeError.InvalidSyntax;
    if (deny_unknown) {
        if (s := EnumSet(T).tryFromU64(val)) {
            return s;
        }
        return SerdeError.InvalidBits;
    }
    return EnumSet(T).fromU64Truncated(val);
}

/// Formats `set` as a lowercase hexadecimal string prefixed with `"0x"` into `buf`.
pub fn toHex(comptime T: type, set: EnumSet<T>, buf: []u8): SerdeError![]const u8 {
    const bits = set.asU64Truncated();
    return std.fmt.bufPrint(buf, "0x{x}", .{ bits }) catch return SerdeError.BufferTooSmall;
}

/// Parses a hexadecimal string (with optional `"0x"` / `"0X"` prefix) into an `EnumSet<T>`.
pub fn fromHex(comptime T: type, text: []const u8, deny_unknown: bool): SerdeError!EnumSet<T> {
    let s = std.mem.trim(u8, text, " \t\r\n");
    if (s.len >= 2 and s[0] == '0' and (s[1] == 'x' or s[1] == 'X')) {
        s = s[2..];
    }
    if (s.len == 0) return SerdeError.InvalidSyntax;
    const val = std.fmt.parseInt(u64, s, 16) catch return SerdeError.InvalidSyntax;
    if (deny_unknown) {
        if (res := EnumSet(T).tryFromU64(val)) {
            return res;
        }
        return SerdeError.InvalidBits;
    }
    return EnumSet(T).fromU64Truncated(val);
}

/// Formats `set` as a binary string prefixed with `"0b"` with width `VARIANT_COUNT` into `buf`.
pub fn toBinaryStr(comptime T: type, set: EnumSet<T>, buf: []u8): SerdeError![]const u8 {
    const n = EnumMeta(T).VARIANT_COUNT;
    if (buf.len < 2 + n) return SerdeError.BufferTooSmall;
    buf[0] = '0';
    buf[1] = 'b';
    let pos: usize = 2;
    let i: usize = n;
    while (i > 0) {
        i -= 1;
        const v = EnumMeta(T).fromBitIndex(i);
        buf[pos] = if (set.contains(v)) '1' else '0';
        pos += 1;
    }
    return buf[0..pos];
}

/// Parses a binary string (with optional `"0b"` / `"0B"` prefix) into an `EnumSet<T>`.
pub fn fromBinaryStr(comptime T: type, text: []const u8, deny_unknown: bool): SerdeError!EnumSet<T> {
    let s = std.mem.trim(u8, text, " \t\r\n");
    if (s.len >= 2 and s[0] == '0' and (s[1] == 'b' or s[1] == 'B')) {
        s = s[2..];
    }
    if (s.len == 0) return SerdeError.InvalidSyntax;
    let set = EnumSet(T).empty();
    let bit_idx: usize = 0;
    let i: usize = s.len;
    while (i > 0) {
        i -= 1;
        const ch = s[i];
        if (ch == '_') continue;
        if (ch == '1') {
            if (v := EnumMeta(T).tryFromBitIndex(bit_idx)) {
                * = set.insert(v);
            } else if (deny_unknown) {
                return SerdeError.InvalidBits;
            }
            bit_idx += 1;
        } else if (ch == '0') {
            bit_idx += 1;
        } else {
            return SerdeError.InvalidSyntax;
        }
    }
    return set;
}

/// Encodes `set` using the selected `SerdeMode` into `buf`.
pub fn serializeWithMode(comptime T: type, set: EnumSet<T>, mode: SerdeMode, buf: []u8): SerdeError![]const u8 {
    switch (mode) {
        .Bitmask => return try toJsonMask(T, set, buf),
        .ListOfNames => return try toJsonArray(T, set, buf),
        .HexString => return try toHex(T, set, buf),
        .BinaryString => return try toBinaryStr(T, set, buf),
    }
}

/// Decodes `text` using the selected `SerdeMode` into an `EnumSet<T>`.
pub fn deserializeWithMode(comptime T: type, text: []const u8, mode: SerdeMode, deny_unknown: bool): SerdeError!EnumSet<T> {
    switch (mode) {
        .Bitmask => return try fromJsonMask(T, text, deny_unknown),
        .ListOfNames => return try fromJsonArray(T, text),
        .HexString => return try fromHex(T, text, deny_unknown),
        .BinaryString => return try fromBinaryStr(T, text, deny_unknown),
    }
}

/// Encodes `set` as a compact little-endian byte slice (1, 2, 4, or 8 bytes depending on `VARIANT_COUNT`).
pub fn toCompactBytesLe(comptime T: type, set: EnumSet<T>, out: []u8): SerdeError!usize {
    const n_bytes = (EnumMeta(T).VARIANT_COUNT + 7) / 8;
    if (out.len < n_bytes) return SerdeError.BufferTooSmall;
    const bits = set.asU64Truncated();
    for (i of 0..n_bytes) {
        const shift: u6 = @intCast((i % 8) * 8);
        out[i] = @truncate(bits >> shift);
    }
    return n_bytes;
}

/// Decodes a compact little-endian byte slice into an `EnumSet<T>`.
pub fn fromCompactBytesLe(comptime T: type, bytes: []const u8, deny_unknown: bool): SerdeError!EnumSet<T> {
    let val: u64 = 0;
    const limit = if (bytes.len > 8) @as(usize, 8) else bytes.len;
    for (i of 0..limit) {
        const shift: u6 = @intCast(i * 8);
        val |= @as(u64, bytes[i]) << shift;
    }
    if (deny_unknown) {
        if (s := EnumSet(T).tryFromU64(val)) {
            return s;
        }
        return SerdeError.InvalidBits;
    }
    return EnumSet(T).fromU64Truncated(val);
}
