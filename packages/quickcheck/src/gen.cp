// Random generator (Gen) and generic shrinker utilities for QuickCheck.
const std = @import("std");

/// SplitMix64 mixing step used to expand a 64-bit seed into Xoshiro256++ state.
fn splitMix64(state: *u64): u64 {
    state.* = state.* +% 0x9e3779b97f4a7c15;
    let z: u64 = state.*;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

fn rotl64(x: u64, k: u6): u64 {
    return (x << k) | (x >> (@as(u6, 0) -% k));
}

/// `Gen` represents a fast, deterministic PRNG (Xoshiro256++) paired with a size bound.
///
/// An instance of `Gen` is passed to every generator invocation. The `size` parameter
/// controls the upper bound of collection/string lengths produced by generators.
pub struct Gen {
    s0: u64,
    s1: u64,
    s2: u64,
    s3: u64,
    gen_size: usize,

    /// Returns a `Gen` with a time-derived seed and the given size configuration.
    pub static fn init(size_val: usize): Gen {
        const seed: u64 = 0x517cc1b727220a95 ^ (@as(u64, @intCast(size_val)) *% 0x9e3779b97f4a7c15);
        return Gen.fromSizeAndSeed(size_val, seed);
    }

    /// Returns a `Gen` with the given size and deterministic 64-bit seed.
    /// Two `Gen` instances created with the same seed and size yield identical streams.
    pub static fn fromSizeAndSeed(size_val: usize, seed: u64): Gen {
        let sm: u64 = seed;
        const s0 = splitMix64(&sm);
        const s1 = splitMix64(&sm);
        const s2 = splitMix64(&sm);
        const s3 = splitMix64(&sm);
        return Gen {
            s0: s0,
            s1: s1,
            s2: s2,
            s3: s3,
            gen_size: size_val,
        };
    }

    /// Returns the size configured with this generator.
    pub fn size(): usize {
        return _.gen_size;
    }

    /// Returns a copy of this generator with an updated size.
    pub fn withSize(new_size: usize): Gen {
        return Gen {
            s0: _.s0,
            s1: _.s1,
            s2: _.s2,
            s3: _.s3,
            gen_size: new_size,
        };
    }

    /// Generate the next raw 64-bit unsigned integer via Xoshiro256++.
    pub fn nextU64(*_): u64 {
        const result = rotl64(_.s0 +% _.s3, 23) +% _.s0;
        const t = _.s1 << 17;
        _.s2 ^= _.s0;
        _.s3 ^= _.s1;
        _.s1 ^= _.s2;
        _.s0 ^= _.s3;
        _.s2 ^= t;
        _.s3 = rotl64(_.s3, 45);
        return result;
    }

    /// Generate an arbitrary `u32`.
    pub fn nextU32(*_): u32 {
        return @truncate(_.nextU64() >> 32);
    }

    /// Generate an arbitrary `u16`.
    pub fn nextU16(*_): u16 {
        return @truncate(_.nextU64() >> 48);
    }

    /// Generate an arbitrary `u8`.
    pub fn nextU8(*_): u8 {
        return @truncate(_.nextU64() >> 56);
    }

    /// Generate an arbitrary `u128`.
    pub fn nextU128(*_): u128 {
        const hi: u128 = @as(u128, _.nextU64()) << 64;
        const lo: u128 = @as(u128, _.nextU64());
        return hi | lo;
    }

    /// Generate an arbitrary `usize`.
    pub fn nextUsize(*_): usize {
        return @truncate(_.nextU64());
    }

    /// Generate an arbitrary `i8`.
    pub fn nextI8(*_): i8 {
        return @bitCast(_.nextU8());
    }

    /// Generate an arbitrary `i16`.
    pub fn nextI16(*_): i16 {
        return @bitCast(_.nextU16());
    }

    /// Generate an arbitrary `i32`.
    pub fn nextI32(*_): i32 {
        return @bitCast(_.nextU32());
    }

    /// Generate an arbitrary `i64`.
    pub fn nextI64(*_): i64 {
        return @bitCast(_.nextU64());
    }

    /// Generate an arbitrary `i128`.
    pub fn nextI128(*_): i128 {
        return @bitCast(_.nextU128());
    }

    /// Generate an arbitrary `isize`.
    pub fn nextIsize(*_): isize {
        return @bitCast(_.nextUsize());
    }

    /// Generate an arbitrary `bool`.
    pub fn nextBool(*_): bool {
        return (_.nextU64() >> 63) == 1;
    }

    /// Generate a uniform `f64` in `[0.0, 1.0)`.
    pub fn nextUnitF64(*_): f64 {
        const bits: u64 = _.nextU64() >> 11;
        return @as(f64, @floatFromInt(bits)) * (1.0 / 9007199254740992.0);
    }

    /// Generate a uniform `f32` in `[0.0, 1.0)`.
    pub fn nextUnitF32(*_): f32 {
        const bits: u32 = _.nextU32() >> 8;
        return @as(f32, @floatFromInt(bits)) * (1.0 / 16777216.0);
    }

    /// Generate a uniform `u64` in `[lo, hi)` (returns `lo` if `lo >= hi`).
    pub fn rangeU64(*_, lo: u64, hi: u64): u64 {
        if (lo >= hi) {
            return lo;
        }
        const span = hi - lo;
        if (span == 1) {
            return lo;
        }
        // Rejection sampling to avoid modulo bias
        const threshold = (0 -% span) % span;
        while (true) {
            const r = _.nextU64();
            if (r >= threshold) {
                return lo + (r % span);
            }
        }
    }

    /// Generate a uniform `u64` in `[lo, hi]` inclusive.
    pub fn rangeU64Inclusive(*_, lo: u64, hi: u64): u64 {
        if (lo >= hi) {
            return lo;
        }
        if (lo == 0 && hi == std.math.maxInt(u64)) {
            return _.nextU64();
        }
        return _.rangeU64(lo, hi + 1);
    }

    /// Generate a uniform `usize` in `[lo, hi)`.
    pub fn rangeUsize(*_, lo: usize, hi: usize): usize {
        if (lo >= hi) {
            return lo;
        }
        return @intCast(_.rangeU64(@intCast(lo), @intCast(hi)));
    }

    /// Generate a uniform `u32` in `[lo, hi)`.
    pub fn rangeU32(*_, lo: u32, hi: u32): u32 {
        if (lo >= hi) {
            return lo;
        }
        return @intCast(_.rangeU64(@intCast(lo), @intCast(hi)));
    }

    /// Generate a uniform `u8` in `[lo, hi)`.
    pub fn rangeU8(*_, lo: u8, hi: u8): u8 {
        if (lo >= hi) {
            return lo;
        }
        return @intCast(_.rangeU64(@intCast(lo), @intCast(hi)));
    }

    /// Generate a uniform `i64` in `[lo, hi)`.
    pub fn rangeI64(*_, lo: i64, hi: i64): i64 {
        if (lo >= hi) {
            return lo;
        }
        const u_lo: u64 = @bitCast(lo);
        const u_hi: u64 = @bitCast(hi);
        const span: u64 = u_hi -% u_lo;
        const offset: u64 = _.rangeU64(0, span);
        return @bitCast(u_lo +% offset);
    }

    /// Choose a random index in `0..len` (returns `null` if `len == 0`).
    pub fn chooseIndex(*_, len: usize): usize? {
        if (len == 0) {
            return null;
        }
        return _.rangeUsize(0, len);
    }

    /// Choose a random byte from a slice (returns `null` if empty).
    pub fn chooseU8(*_, slice: []const u8): u8? {
        if (slice.len == 0) {
            return null;
        }
        const idx = _.rangeUsize(0, slice.len);
        return slice[idx];
    }

    /// Choose a random `u64` from a slice (returns `null` if empty).
    pub fn chooseU64(*_, slice: []const u64): u64? {
        if (slice.len == 0) {
            return null;
        }
        const idx = _.rangeUsize(0, slice.len);
        return slice[idx];
    }

    /// Choose a random `i64` from a slice (returns `null` if empty).
    pub fn chooseI64(*_, slice: []const i64): i64? {
        if (slice.len == 0) {
            return null;
        }
        const idx = _.rangeUsize(0, slice.len);
        return slice[idx];
    }

    /// Choose a random `u32` from a slice (returns `null` if empty).
    pub fn chooseU32(*_, slice: []const u32): u32? {
        if (slice.len == 0) {
            return null;
        }
        const idx = _.rangeUsize(0, slice.len);
        return slice[idx];
    }

    /// Choose a random `f64` from a slice (returns `null` if empty).
    pub fn chooseF64(*_, slice: []const f64): f64? {
        if (slice.len == 0) {
            return null;
        }
        const idx = _.rangeUsize(0, slice.len);
        return slice[idx];
    }

    /// Fill `buf` with random bytes.
    pub fn fillBytes(*_, buf: []u8) {
        let i: usize = 0;
        while (i + 8 <= buf.len) {
            let v = _.nextU64();
            for (j of 0..8) {
                buf[i + j] = @truncate(v);
                v >>= 8;
            }
            i += 8;
        }
        if (i < buf.len) {
            let v = _.nextU64();
            while (i < buf.len) {
                buf[i] = @truncate(v);
                v >>= 8;
                i += 1;
            }
        }
    }

    /// Fisher-Yates shuffle on a byte slice.
    pub fn shuffleBytes(*_, slice: []u8) {
        if (slice.len <= 1) {
            return;
        }
        let i: usize = slice.len - 1;
        while (i > 0) {
            const j = _.rangeUsize(0, i + 1);
            const tmp = slice[i];
            slice[i] = slice[j];
            slice[j] = tmp;
            i -= 1;
        }
    }

    /// Returns `true` with probability `num / denom`.
    pub fn ratio(*_, num: u64, denom: u64): bool {
        if (denom == 0 || num == 0) {
            return false;
        }
        if (num >= denom) {
            return true;
        }
        return _.rangeU64(0, denom) < num;
    }
}

/// An iterator yielding zero shrunk candidates (equivalent to `empty_shrinker`).
pub struct EmptyShrinker<T> {
    _unused: u8,

    pub static fn init(): EmptyShrinker<T> {
        return EmptyShrinker<T> { _unused: 0 };
    }

    pub fn next(*_): T? {
        return null;
    }
}

/// An iterator yielding at most a single shrunk candidate (equivalent to `single_shrinker`).
pub struct SingleShrinker<T> {
    val: T?,

    pub static fn init(value: T): SingleShrinker<T> {
        return SingleShrinker<T> { val: value };
    }

    pub fn next(*_): T? {
        const out = _.val;
        _.val = null;
        return out;
    }
}

/// Creates a shrinker with zero elements for `u64`.
pub fn emptyShrinkerU64(): EmptyShrinker<u64> {
    return EmptyShrinker<u64>.init();
}

/// Creates a shrinker with a single element for `u64`.
pub fn singleShrinkerU64(value: u64): SingleShrinker<u64> {
    return SingleShrinker<u64>.init(value);
}

/// Wrapper that disables shrinking for an inner value (`NoShrink<T>`).
pub struct NoShrink<T> {
    inner: T,

    pub static fn init(val: T): NoShrink<T> {
        return NoShrink<T> { inner: val };
    }

    pub fn intoInner(): T {
        return _.inner;
    }

    pub fn get(): T {
        return _.inner;
    }

    pub fn shrink(): EmptyShrinker<T> {
        return EmptyShrinker<T>.init();
    }
}
