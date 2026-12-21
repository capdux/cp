// Source: crates.io/nuid@0.7.0 (https://github.com/casualjim/rs-nuid.git, Apache-2.0) | Upstream LOC: 155 -> CP LOC: 181 (116.8%)
//
// Copyright 2018 Ivan Porto Carrero
// Licensed under the Apache License, Version 2.0
//
// A highly performant unique identifier generator.
// Ported 1:1 from Rust `nuid` 0.7.0 to pure CP.
const std = @import("std");

/// Base-62 radix used for NUID encoding.
pub const BASE: usize = 62;

/// Base-62 alphanumeric alphabet used for NUID encoding.
pub const ALPHABET: []const u8 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

/// Length of the random prefix portion of a NUID (12 bytes).
pub const PRE_LEN: usize = 12;

/// Maximum sequential value: `BASE^(TOTAL_LEN - PRE_LEN) = 62^10`.
pub const MAX_SEQ: u64 = 839_299_365_868_340_224;

/// Minimum pseudo-random sequential increment.
pub const MIN_INC: u64 = 33;

/// Maximum pseudo-random sequential increment (exclusive).
pub const MAX_INC: u64 = 333;

/// The number of bytes/characters of a NUID.
pub const TOTAL_LEN: usize = 22;

/// An `NUID` string.
///
/// Use `NUIDStr.asStr`, `NUIDStr.intoBytes`, `NUIDStr.len`, or `NUIDStr.toString`
/// to access the string.
///
/// INVARIANT: the inner buffer always contains a valid UTF-8 base-62 ASCII string.
pub struct NUIDStr {
    pub buf: [TOTAL_LEN]u8,

    /// Get a slice reference to the inner UTF-8 string.
    pub fn asStr(): []const u8 {
        return _.buf[0..TOTAL_LEN];
    }

    /// Return the fixed length of the NUID string (`TOTAL_LEN` = 22).
    pub fn len(): usize {
        return TOTAL_LEN;
    }

    /// Extract the inner fixed-size byte buffer by value.
    pub fn intoBytes(): [TOTAL_LEN]u8 {
        return _.buf;
    }

    /// Allocate and return an owned copy of the NUID string.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return unsafe { allocator.dupe(u8, _.buf[0..TOTAL_LEN]) };
    }

    /// Compare two `NUIDStr` values for equality.
    pub fn eql(other: NUIDStr): bool {
        return std.mem.eql(u8, _.buf[0..TOTAL_LEN], other.buf[0..TOTAL_LEN]);
    }
}

/// NUID needs to be very fast to generate and truly unique, all while being entropy pool friendly.
/// We use 12 bytes of randomly generated prefix data, and 10 bytes of sequential data
/// that is started at a pseudo-random number and increments with a pseudo-random increment.
/// Total is 22 bytes of base-62 ASCII text.
pub struct NUID {
    pub pre: [PRE_LEN]u8,
    pub seq: u64,
    pub inc: u64,
    pub rng_state: u64,

    /// Generate a new `NUID` and initialize the prefix, sequential start, and sequential increment.
    /// The first call to `next()` will trigger `randomizePrefix()` and `resetSequential()`.
    pub static fn new(): NUID {
        return NUID {
            pre: [0; PRE_LEN],
            // The first call to `next` will cause the prefix and sequential to be regenerated
            seq: MAX_SEQ,
            inc: 0,
            rng_state: 0x9E37_79B9_7F4A_7C15,
        };
    }

    /// Construct a new `NUID` with an explicit initial RNG seed.
    pub static fn newWithSeed(seed: u64): NUID {
        const s: u64 = if (seed == 0) 0x9E37_79B9_7F4A_7C15 else seed;
        return NUID {
            pre: [0; PRE_LEN],
            seq: MAX_SEQ,
            inc: 0,
            rng_state: s,
        };
    }

    /// Default constructor matching Rust `Default for NUID`.
    pub static fn default(): NUID {
        return NUID.new();
    }

    /// Internal SplitMix64 step for fast, deterministic-fallback PRNG generation.
    fn nextRandU64(*_): u64 {
        _.rng_state = _.rng_state +% 0x9E37_79B9_7F4A_7C15;
        let z = _.rng_state;
        z = (z ^ (z >> 30)) *% 0xBF58_476D_1CE4_E5B9;
        z = (z ^ (z >> 27)) *% 0x94D0_49BB_1331_11EB;
        return z ^ (z >> 31);
    }

    /// Randomize the 12-byte base-62 prefix.
    pub fn randomizePrefix(*_) {
        let i: usize = 0;
        while (i < PRE_LEN) {
            const r = _.nextRandU64();
            const idx = @as(usize, @intCast(r % @as(u64, BASE)));
            _.pre[i] = ALPHABET[idx];
            i += 1;
        }
    }

    /// Reset the sequential counter and random increment.
    pub fn resetSequential(*_) {
        const r1 = _.nextRandU64();
        const r2 = _.nextRandU64();
        _.seq = r1 % MAX_SEQ;
        _.inc = MIN_INC + (r2 % (MAX_INC - MIN_INC));
    }

    /// Generate the next `NUIDStr` string.
    pub fn next(*_): NUIDStr {
        let buffer: [TOTAL_LEN]u8 = [0; TOTAL_LEN];

        _.seq = _.seq +% _.inc;
        if (_.seq >= MAX_SEQ) {
            _.randomizePrefix();
            _.resetSequential();
        }

        let i: usize = 0;
        while (i < PRE_LEN) {
            buffer[i] = _.pre[i];
            i += 1;
        }

        let l: u64 = _.seq;
        let pos: usize = TOTAL_LEN;
        while (pos > PRE_LEN) {
            pos -= 1;
            const rem = @as(usize, @intCast(l % @as(u64, BASE)));
            buffer[pos] = ALPHABET[rem];
            l = l / @as(u64, BASE);
        }

        // `buffer` has been filled with base-62 data, which is always valid UTF-8
        return NUIDStr { buf: buffer };
    }
}

/// Global lock-guarded `NUID` instance.
let global_lock = std.atomic.Value(u32).init(0);
let global_nuid: NUID = NUID.new();

fn acquireGlobalLock() {
    while (global_lock.cmpxchgWeak(0, 1, .acquire, .monotonic) != null) {
        std.atomic.spinLoopHint();
    }
}

fn releaseGlobalLock() {
    global_lock.store(0, .release);
}

/// Generate the next `NUIDStr` from the global locked `NUID` instance.
pub fn next(): NUIDStr {
    acquireGlobalLock();
    defer releaseGlobalLock();
    return global_nuid.next();
}
