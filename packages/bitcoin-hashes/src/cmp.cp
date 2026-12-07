// Constant-time byte comparison and memory hygiene primitives (`bitcoin_hashes::cmp`).
// Used for MAC verification (`Hmac`) and secret-dependent digest checks.

const std = @import("std");

/// Compares two byte slices of equal length in constant time.
/// Returns `false` immediately if lengths differ; otherwise inspects every byte
/// without data-dependent branching.
pub fn fixedTimeEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    for (i of 0..a.len) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Constant-time equality for 16-byte arrays.
pub fn ctEq16(a: *const [16]u8, b: *const [16]u8): bool {
    let diff: u8 = 0;
    for (i of 0..16) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Constant-time equality for 20-byte digests (SHA-1, RIPEMD-160, HASH160).
pub fn ctEq20(a: *const [20]u8, b: *const [20]u8): bool {
    let diff: u8 = 0;
    for (i of 0..20) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Constant-time equality for 32-byte digests (SHA-256, SHA-256d, SHA-512/256, SHA3-256).
pub fn ctEq32(a: *const [32]u8, b: *const [32]u8): bool {
    let diff: u8 = 0;
    for (i of 0..32) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Constant-time equality for 48-byte digests (SHA-384).
pub fn ctEq48(a: *const [48]u8, b: *const [48]u8): bool {
    let diff: u8 = 0;
    for (i of 0..48) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Constant-time equality for 64-byte digests (SHA-512).
pub fn ctEq64(a: *const [64]u8, b: *const [64]u8): bool {
    let diff: u8 = 0;
    for (i of 0..64) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Constant-time conditional byte selection: returns `a` if `cond` is true, else `b`.
pub fn ctSelectByte(cond: bool, a: u8, b: u8): u8 {
    const mask: u8 = if (cond) 0xff else 0x00;
    return (a & mask) | (b & ~mask);
}

/// Constant-time check that every byte in `buf` is zero.
pub fn bytesAllZero(buf: []const u8): bool {
    let acc: u8 = 0;
    for (i of 0..buf.len) {
        acc |= buf[i];
    }
    return acc == 0;
}

/// Lexicographical comparison of two equal-length byte slices.
pub fn cmpBytes(a: []const u8, b: []const u8): std.math.Order {
    return std.mem.order(u8, a, b);
}

/// Reverse-byte-order lexicographical comparison (matches Bitcoin Txid / BlockHash display order).
pub fn cmpBytesReversed(a: []const u8, b: []const u8): std.math.Order {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = n;
    while (i > 0) {
        i -= 1;
        if (a[i] < b[i]) return .lt;
        if (a[i] > b[i]) return .gt;
    }
    return std.math.order(a.len, b.len);
}

/// Volatile-safe zeroization of sensitive key or intermediate state buffers.
pub fn secureZero(buf: []u8) {
    std.crypto.secureZero(u8, buf);
}
