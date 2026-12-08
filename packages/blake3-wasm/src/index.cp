// Source: npm/blake3-wasm@3.0.0 (https://github.com/connor4312/blake3, MIT) | Upstream LOC: 153 -> CP LOC: 172 (112.4%)
import { Blake3, blake3, blake3Raw } from "cap:crypto";
import { Base64 } from "cap:encoding";
const std = @import("std");

pub const DEFAULT_HASH_LENGTH: usize = 32;
pub const KEY_LENGTH: usize = 32;

pub enum DigestEncoding {
    Raw,
    Hex,
    Base64,
}

pub err Blake3Error {
    InvalidKeyLength,
    HasherDisposed,
}

pub struct DigestOptions {
    pub length: usize = DEFAULT_HASH_LENGTH,
}

let g_loaded: bool = true;

/// No-op native loader matching blake3-wasm's async load() contract.
pub fn load(): bool {
    g_loaded = true;
    return true;
}

pub fn isLoaded(): bool {
    return g_loaded;
}

pub struct NodeHash {
    hasher: std.crypto.hash.Blake3,
    disposed: bool = false,

    pub fn update(*_, data: []const u8): !*NodeHash {
        if (_.disposed) return error.HasherDisposed;
        _.hasher.update(data);
        return _;
    }

    pub fn updateHex(*_, allocator: std.mem.Allocator, hex_str: []const u8): !*NodeHash {
        if (_.disposed) return error.HasherDisposed;
        if (hex_str.len % 2 != 0) return error.InvalidKeyLength;
        let buf = try allocator.alloc(u8, hex_str.len / 2);
        defer allocator.free(buf);
        * = std.fmt.hexToBytes(buf, hex_str) catch return error.InvalidKeyLength;
        _.hasher.update(buf);
        return _;
    }

    pub fn digestInto(*_, out: []u8): !void {
        if (_.disposed) return error.HasherDisposed;
        let copy = _.hasher;
        copy.final(out);
    }

    pub fn digest(*_, allocator: std.mem.Allocator, opts: DigestOptions): ![]u8 {
        if (_.disposed) return error.HasherDisposed;
        let out = try allocator.alloc(u8, opts.length);
        let copy = _.hasher;
        copy.final(out);
        return out;
    }

    pub fn digestEncoded(*_, allocator: std.mem.Allocator, encoding: DigestEncoding, opts: DigestOptions): ![]u8 {
        const raw = try _.digest(allocator, opts);
        if (encoding == DigestEncoding.Raw) return raw;
        defer allocator.free(raw);
        if (encoding == DigestEncoding.Hex) {
            return try encodeHexAlloc(allocator, raw);
        }
        return try Base64.encodeAlloc(allocator, raw);
    }

    pub fn dispose(*_) {
        _.disposed = true;
    }

    pub fn isDisposed(): bool {
        return _.disposed;
    }
}

pub fn createHash(): NodeHash {
    let h: std.crypto.hash.Blake3 = undefined;
    zig {
        h = std.crypto.hash.Blake3.init(.{});
    }
    return NodeHash { hasher: h, disposed: false };
}

pub fn createKeyed(key: []const u8): !NodeHash {
    if (key.len != KEY_LENGTH) return error.InvalidKeyLength;
    let k: [32]u8 = undefined;
    @memcpy(&k, key[0..32]);
    let h: std.crypto.hash.Blake3 = undefined;
    zig {
        h = std.crypto.hash.Blake3.init(.{ .key = k });
    }
    return NodeHash { hasher: h, disposed: false };
}

pub fn createDeriveKey(context: []const u8): NodeHash {
    let h: std.crypto.hash.Blake3 = undefined;
    zig {
        h = std.crypto.hash.Blake3.initKdf(context, .{});
    }
    return NodeHash { hasher: h, disposed: false };
}

pub fn hashInto(input: []const u8, out: []u8) {
    blake3Raw(out, input);
}

pub fn hash(allocator: std.mem.Allocator, input: []const u8, opts: DigestOptions): ![]u8 {
    let out = try allocator.alloc(u8, opts.length);
    blake3Raw(out, input);
    return out;
}

pub fn hashHex(input: []const u8): string {
    return blake3(input);
}

pub fn keyedHashInto(key: []const u8, input: []const u8, out: []u8): !void {
    let hasher = try createKeyed(key);
    * = try hasher.update(input);
    try hasher.digestInto(out);
    hasher.dispose();
}

pub fn keyedHash(allocator: std.mem.Allocator, key: []const u8, input: []const u8, opts: DigestOptions): ![]u8 {
    let hasher = try createKeyed(key);
    defer hasher.dispose();
    * = try hasher.update(input);
    return try hasher.digest(allocator, opts);
}

pub fn keyedHashHex(key: []const u8, input: []const u8): string? {
    return Blake3.keyed(key, input);
}

pub fn deriveKeyInto(context: []const u8, material: []const u8, out: []u8) {
    let hasher = createDeriveKey(context);
    * = hasher.update(material) catch unreachable;
    hasher.digestInto(out) catch unreachable;
    hasher.dispose();
}

pub fn deriveKey(allocator: std.mem.Allocator, context: []const u8, material: []const u8, opts: DigestOptions): ![]u8 {
    let hasher = createDeriveKey(context);
    defer hasher.dispose();
    * = try hasher.update(material);
    return try hasher.digest(allocator, opts);
}

fn encodeHexAlloc(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    const hex_chars = "0123456789abcdef";
    let out = try allocator.alloc(u8, bytes.len * 2);
    let i: usize = 0;
    while (i < bytes.len) {
        out[i * 2] = hex_chars[bytes[i] >> 4];
        out[i * 2 + 1] = hex_chars[bytes[i] & 0x0f];
        i += 1;
    }
    return out;
}
