// devalue/src/base64.cp — Base64 ArrayBuffer codec (1:1 port of src/base64.js)

const std = @import("std");

const B64_ALPHABET: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// Error set for Base64 decoding inside `devalue`.
pub const Base64Err = error{
    InvalidBase64,
    OutOfMemory,
};

fn decodeChar(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return (c - 'a') + 26;
    if (c >= '0' && c <= '9') return (c - '0') + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    if (c == '=') return 64;
    return 255;
}

/// Encode raw bytes (`ArrayBuffer`) into a standard Base64 string.
/// Mirrors `encode_native` / `encode_buffer` / `encode_legacy`.
pub fn encode64(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    if (bytes.len == 0) {
        return try allocator.alloc(u8, 0);
    }

    const outLen = ((bytes.len + 2) / 3) * 4;
    let out = try allocator.alloc(u8, outLen);
    errdefer allocator.free(out);

    let i: usize = 0;
    let j: usize = 0;
    while (i < bytes.len) {
        const b0: u32 = @as(u32, bytes[i]);
        i += 1;
        const has1 = i < bytes.len;
        const b1: u32 = if (has1) @as(u32, bytes[i]) else 0;
        if (has1) i += 1;
        const has2 = i < bytes.len;
        const b2: u32 = if (has2) @as(u32, bytes[i]) else 0;
        if (has2) i += 1;

        const triple: u32 = (b0 << 16) | (b1 << 8) | b2;
        out[j] = B64_ALPHABET[@as(usize, @intCast((triple >> 18) & 63))];
        out[j + 1] = B64_ALPHABET[@as(usize, @intCast((triple >> 12) & 63))];
        out[j + 2] = if (has1) B64_ALPHABET[@as(usize, @intCast((triple >> 6) & 63))] else '=';
        out[j + 3] = if (has2) B64_ALPHABET[@as(usize, @intCast(triple & 63))] else '=';
        j += 4;
    }

    return out;
}

/// Decode a standard Base64 string into raw bytes (`ArrayBuffer`).
/// Mirrors `decode_native` / `decode_buffer` / `decode_legacy`.
pub fn decode64(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 {
    let cleaned = std.ArrayList(u8).empty;
    defer cleaned.deinit(allocator);

    for (ch of base64) {
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') continue;
        try cleaned.append(allocator, ch);
    }

    const s = cleaned.items;
    if (s.len == 0) {
        return try allocator.alloc(u8, 0);
    }
    if ((s.len % 4) != 0) {
        return Base64Err.InvalidBase64;
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < s.len) : (i += 4) {
        const v0 = decodeChar(s[i]);
        const v1 = decodeChar(s[i + 1]);
        const v2 = decodeChar(s[i + 2]);
        const v3 = decodeChar(s[i + 3]);

        if (v0 >= 64 || v1 >= 64 || v2 > 64 || v3 > 64) {
            return Base64Err.InvalidBase64;
        }

        const triple: u32 = (@as(u32, v0) << 18) |
            (@as(u32, v1) << 12) |
            (@as(u32, if (v2 == 64) 0 else v2) << 6) |
            @as(u32, if (v3 == 64) 0 else v3);

        try out.append(allocator, @as(u8, @intCast((triple >> 16) & 0xFF)));
        if (v2 != 64) {
            try out.append(allocator, @as(u8, @intCast((triple >> 8) & 0xFF)));
        }
        if (v3 != 64) {
            try out.append(allocator, @as(u8, @intCast(triple & 0xFF)));
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Baseline 2025 alias for `encode64`.
pub fn encodeNative(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    return try encode64(allocator, bytes);
}

/// Baseline 2025 alias for `decode64`.
pub fn decodeNative(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 {
    return try decode64(allocator, base64);
}

/// Node Buffer alias for `encode64`.
pub fn encodeBuffer(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    return try encode64(allocator, bytes);
}

/// Node Buffer alias for `decode64`.
pub fn decodeBuffer(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 {
    return try decode64(allocator, base64);
}

/// Legacy runtime alias for `encode64`.
pub fn encodeLegacy(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    return try encode64(allocator, bytes);
}

/// Legacy runtime alias for `decode64`.
pub fn decodeLegacy(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 {
    return try decode64(allocator, base64);
}
