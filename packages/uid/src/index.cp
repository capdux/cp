// Source: npm/uid@2.0.2 (https://github.com/lukeed/uid, MIT) | Upstream LOC: 39 -> CP LOC: 46 (117.9%)
const std = @import("std");

pub const DEFAULT_LENGTH: u64 = 11;
const HEX_DIGITS: []const u8 = "0123456789abcdef";
pub const SINGLE_ALPHABET: []const u8 = "zyxwvutsrqponmlkjihgfedcba9876543210";

/// Generate a random hex ID of length `len` (defaults to 11; mirrors `uid`).
pub fn uid(alloc: std.mem.Allocator, len: u64): ![]u8 {
    return uidSecure(alloc, len);
}

/// Generate a cryptographically secure hex ID of length `len` (mirrors `uid/secure`).
pub fn uidSecure(alloc: std.mem.Allocator, len: u64): ![]u8 {
    const tmp: usize = @as(usize, @intCast(if (len == 0) DEFAULT_LENGTH else len));
    const num: usize = (1 + tmp) / 2;
    let out = try unsafe { alloc.alloc(u8, tmp) };
    let raw = try unsafe { alloc.alloc(u8, num) };
    defer { unsafe { alloc.free(raw); } }
    * = std.os.linux.getrandom(raw.ptr, raw.len, 0);
    let pos: usize = 0;
    for (b of raw) {
        out[pos] = HEX_DIGITS[@as(usize, @intCast(b >> 4))];
        pos += 1;
        if (pos < tmp) {
            out[pos] = HEX_DIGITS[@as(usize, @intCast(b & 0x0f))];
            pos += 1;
        }
    }
    return out;
}

/// Generate a random base36 `[0-9a-z]` ID of length `len` (mirrors `uid/single`).
pub fn uidSingle(alloc: std.mem.Allocator, len: u64): ![]u8 {
    const tmp: usize = @as(usize, @intCast(if (len == 0) DEFAULT_LENGTH else len));
    let out = try unsafe { alloc.alloc(u8, tmp) };
    let raw = try unsafe { alloc.alloc(u8, tmp) };
    defer { unsafe { alloc.free(raw); } }
    * = std.os.linux.getrandom(raw.ptr, raw.len, 0);
    let i: usize = 0;
    while (i < tmp) {
        out[i] = SINGLE_ALPHABET[@as(usize, @intCast(raw[i])) % 36];
        i += 1;
    }
    return out;
}
