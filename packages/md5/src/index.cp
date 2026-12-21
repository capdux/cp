// Source: npm/md5@2.3.0 (https://github.com/pvorb/node-md5, BSD-3-Clause) | Upstream LOC: 160 -> CP LOC: 171 (106.9%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { md5Raw, Hash, HashAlgorithm } from "cap:crypto";

pub const BLOCK_SIZE: usize = 64;
pub const DIGEST_SIZE: usize = 16;
pub const HEX_SIZE: usize = 32;

pub enum Encoding {
    Utf8,
    Binary,
}

pub struct Md5Options {
    pub asBytes: bool = false,
    pub asString: bool = false,
    pub encoding: Encoding = Encoding.Utf8,
}

pub enum Md5Error {
    InvalidHexLength,
    InvalidHexChar,
}

const HEX_DIGITS: []const u8 = "0123456789abcdef";

/// Convert a 16-byte MD5 digest into a 32-byte lowercase hexadecimal array.
pub fn bytesToHex(digest: [16]u8): [32]u8 {
    let out: [32]u8 = undefined;
    for (i of 0..16) {
        const b = digest[i];
        out[i * 2] = HEX_DIGITS[@as(usize, b >> 4)];
        out[i * 2 + 1] = HEX_DIGITS[@as(usize, b & 0x0f)];
    }
    return out;
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

/// Parse a 32-character hexadecimal MD5 string into a 16-byte digest.
pub fn hexToBytes(hex: []const u8): ![16]u8 {
    if (hex.len != HEX_SIZE) return error.InvalidHexLength;
    let out: [16]u8 = undefined;
    for (i of 0..16) {
        const hi = hexNibble(hex[i * 2]) orelse return error.InvalidHexChar;
        const lo = hexNibble(hex[i * 2 + 1]) orelse return error.InvalidHexChar;
        out[i] = (hi << 4) | lo;
    }
    return out;
}

/// Convert a 16-byte MD5 digest into four big-endian 32-bit words.
pub fn digestToWords(digest: [16]u8): [4]u32 {
    let words: [4]u32 = undefined;
    for (i of 0..4) {
        const off = i * 4;
        words[i] = (@as(u32, digest[off]) << 24) |
            (@as(u32, digest[off + 1]) << 16) |
            (@as(u32, digest[off + 2]) << 8) |
            @as(u32, digest[off + 3]);
    }
    return words;
}

/// Compute the raw 16-byte MD5 digest of a byte slice using `cap:crypto`.
pub fn md5Bytes(data: []const u8): [16]u8 {
    let out: [16]u8 = undefined;
    md5Raw(&out, data);
    return out;
}

/// Compute the 32-byte lowercase hex MD5 digest of a byte slice.
pub fn md5Hex(data: []const u8): [32]u8 {
    return bytesToHex(md5Bytes(data));
}

/// Compute the 4-word MD5 digest of a byte slice.
pub fn md5Words(data: []const u8): [4]u32 {
    return digestToWords(md5Bytes(data));
}

/// Compute the allocated lowercase hex MD5 string for a UTF-8 string or buffer.
pub fn md5(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    return md5WithOptions(allocator, data, Md5Options {});
}

fn decodeBinaryLatin1(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < data.len) {
        const b = data[i];
        if (b < 0x80) {
            try out.appendByte(b);
            i += 1;
        } else if ((b & 0xe0) == 0xc0 and i + 1 < data.len) {
            const cp: u32 = (@as(u32, b & 0x1f) << 6) | @as(u32, data[i + 1] & 0x3f);
            try out.appendByte(@as(u8, @truncate(cp)));
            i += 2;
        } else {
            try out.appendByte(b);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// Compute the MD5 digest with npm `md5` options (`asBytes`, `asString`, `encoding`).
pub fn md5WithOptions(allocator: std.mem.Allocator, data: []const u8, options: Md5Options): ![]u8 {
    let digest: [16]u8 = undefined;
    if (options.encoding == Encoding.Binary) {
        const raw = try decodeBinaryLatin1(allocator, data);
        defer { unsafe { allocator.free(raw); } }
        digest = md5Bytes(raw);
    } else {
        digest = md5Bytes(data);
    }

    if (options.asBytes or options.asString) {
        const res = try unsafe { allocator.alloc(u8, DIGEST_SIZE) };
        @memcpy(res, digest[0..DIGEST_SIZE]);
        return res;
    }

    const hex = bytesToHex(digest);
    const res = try unsafe { allocator.alloc(u8, HEX_SIZE) };
    @memcpy(res, hex[0..HEX_SIZE]);
    return res;
}

/// Verify that `data` matches `expectedHex` (case-insensitive 32-char hex).
pub fn verify(data: []const u8, expectedHex: []const u8): bool {
    const expected = hexToBytes(expectedHex) catch return false;
    const actual = md5Bytes(data);
    return std.mem.eql(u8, actual[0..], expected[0..]);
}

/// Incremental streaming MD5 hasher backed by `cap:crypto.Hash`.
pub struct Md5Hasher {
    inner: *Hash,

    pub static fn init(): Md5Hasher {
        return Md5Hasher { inner: Hash.init(HashAlgorithm.Md5) };
    }

    pub fn update(*_, chunk: []const u8): *Md5Hasher {
        * = _.inner.update(chunk);
        return _;
    }

    pub fn digestHex(*_, allocator: std.mem.Allocator): ![]u8 {
        const hex = _.inner.digest();
        const copy = try unsafe { allocator.alloc(u8, hex.len) };
        @memcpy(copy, hex);
        return copy;
    }
}

/// Compute the MD5 hex digest across multiple chunks using `Md5Hasher`.
pub fn md5Chunks(allocator: std.mem.Allocator, chunks: []const []const u8): ![]u8 {
    let hasher = Md5Hasher.init();
    for (i of 0..chunks.len) {
        * = hasher.update(chunks[i]);
    }
    return hasher.digestHex(allocator);
}
