// nan::string_bytes — Exact port of nan_string_bytes.h (StringBytes::Size, StorageSize, Write, Encode)
const std = @import("std");
import { NanEncoding, nanDecode, nanDecodeBytesLength, nanEncode } from "./buffer_typedarray.cp";
import { utf8ToUtf16Length } from "./utf8_strings.cp";

/// Compute upper-bound storage size in bytes for decoding `str` with `enc` (`StringBytes::StorageSize`).
pub fn stringBytesStorageSize(s: []const u8, enc: NanEncoding): usize {
    return switch (enc) {
        .utf8 => s.len * 3,
        .ucs2 => utf8ToUtf16Length(s) * 2,
        .base64 => ((s.len + 3) / 4) * 3,
        .hex => s.len / 2,
        .ascii, .binary, .buffer => s.len,
    };
}

/// Compute exact decoded byte size for `s` under `enc` (`StringBytes::Size`).
pub fn stringBytesSize(s: []const u8, enc: NanEncoding): usize {
    return switch (enc) {
        .utf8 => s.len,
        .ucs2 => utf8ToUtf16Length(s) * 2,
        .base64, .hex => nanDecodeBytesLength(s, enc),
        .ascii, .binary, .buffer => s.len,
    };
}

/// Write decoded bytes of `s` under `enc` into `dst`, returning number of bytes written (`StringBytes::Write`).
pub fn stringBytesWrite(allocator: std.mem.Allocator, dst: []u8, s: []const u8, enc: NanEncoding): !usize {
    const decoded = try nanDecode(allocator, s, enc);
    defer { unsafe { allocator.free(decoded); } }
    let n = if (decoded.len < dst.len) decoded.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], decoded[0..n]);
    return n;
}

/// Encode raw bytes under `enc` into an owned string (`StringBytes::Encode`).
pub fn stringBytesEncode(allocator: std.mem.Allocator, raw: []const u8, enc: NanEncoding): ![]u8 {
    return try nanEncode(allocator, raw, enc);
}

/// Validate whether a byte string is valid hex input (even length, hex digits only).
pub fn isValidHexString(s: []const u8): bool {
    if ((s.len & 1) != 0) return false;
    for (b of s) {
        let ok = (b >= '0' and b <= '9') or (b >= 'a' and b <= 'f') or (b >= 'A' and b <= 'F');
        if (!ok) return false;
    }
    return true;
}

/// Validate whether a byte string contains only valid Base64 alphabet characters.
pub fn isValidBase64String(s: []const u8): bool {
    for (b of s) {
        let ok = (b >= 'A' and b <= 'Z') or (b >= 'a' and b <= 'z') or (b >= '0' and b <= '9') or b == '+' or b == '/' or b == '=' or b == '-' or b == '_';
        if (!ok) return false;
    }
    return true;
}

/// Parse a string encoding name (`"utf8"`, `"hex"`, `"base64"`, `"ascii"`, `"ucs2"`, `"latin1"`, `"binary"`).
pub fn parseEncodingName(name: []const u8): NanEncoding? {
    if (std.mem.eql(u8, name, "utf8") or std.mem.eql(u8, name, "utf-8")) return .utf8;
    if (std.mem.eql(u8, name, "ascii")) return .ascii;
    if (std.mem.eql(u8, name, "base64")) return .base64;
    if (std.mem.eql(u8, name, "hex")) return .hex;
    if (std.mem.eql(u8, name, "ucs2") or std.mem.eql(u8, name, "ucs-2") or std.mem.eql(u8, name, "utf16le")) return .ucs2;
    if (std.mem.eql(u8, name, "binary") or std.mem.eql(u8, name, "latin1")) return .binary;
    if (std.mem.eql(u8, name, "buffer")) return .buffer;
    return null;
}

/// Return canonical Node.js name for a `NanEncoding`.
pub fn encodingName(enc: NanEncoding): []const u8 {
    return switch (enc) {
        .ascii => "ascii",
        .utf8 => "utf8",
        .base64 => "base64",
        .ucs2 => "ucs2",
        .binary => "binary",
        .hex => "hex",
        .buffer => "buffer",
    };
}
