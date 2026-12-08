// packages/epaint/src/util.cp — Fast hashing helpers (epaint::util)
const std = @import("std");

/// Fast FNV-1a 64-bit hash over a byte slice (mirrors epaint::util::hash).
pub fn hashBytes(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    for (b of bytes) {
        h ^= u64(b);
        h *%= 1099511628211;
    }
    return h;
}

/// Mix a 64-bit integer using SplitMix64 finalizer for high avalanche quality.
pub fn hashU64(x_in: u64): u64 {
    let x = x_in;
    x = (x ^ (x >> 30)) *% 0xbf58476d1ce4e5b9;
    x = (x ^ (x >> 27)) *% 0x94d049bb133111eb;
    x = x ^ (x >> 31);
    return x;
}

/// Combine two 64-bit hashes.
pub fn hashCombine(a: u64, b: u64): u64 {
    return hashU64(a ^ (b +% 0x9e3779b97f4a7c15 +% (a << 6) +% (a >> 2)));
}

/// Canonical 64-bit hash of an `f32` (normalizes `-0.0` to `+0.0` and all NaNs to a single bit pattern).
pub fn hashF32(v: f32): u64 {
    if (std.math.isNan(v)) return hashU64(0x7FC00000);
    if (v == 0.0) return hashU64(0);
    return hashU64(u64(@as(u32, @bitCast(v))));
}
