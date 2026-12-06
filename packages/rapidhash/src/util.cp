// Internal mixing, reading, and seeding primitives for rapidhash.
// 1:1 port of `rapidhash/src/util/{mix.rs,read.rs}` and `rapidhash/src/inner/{mix_np.rs,read_np.rs,seed.rs,seeding.rs}`.

const std = @import("std");

/// Result pair `(low, high)` returned by 64x64 -> 128-bit `rapidMum`.
pub struct RapidMumPair {
    pub lo: u64 = 0;
    pub hi: u64 = 0;
}

/// The default V1 seed used in the C++ implementation.
pub const DEFAULT_V1_SEED: u64 = 0xbdd89aa982704029;

/// The default V2/V3/inner seed used in the C++ implementation.
pub const DEFAULT_SEED: u64 = 0;

/// The default 3 rapidhash V1 secrets.
pub const DEFAULT_V1_SECRETS: [3]u64 = [
    0x2d358dccaa6c78a5,
    0x8bb84b93962eacc9,
    0x4b33a62ed433d4a3,
];

/// The default 7 rapidhash V2/V3/inner secrets.
pub const DEFAULT_SECRETS: [7]u64 = [
    0x2d358dccaa6c78a5,
    0x8bb84b93962eacc9,
    0x4b33a62ed433d4a3,
    0x4d5a2da51de1aa47,
    0xa0761d6478bd642f,
    0xe7037ed1a0b428db,
    0x90ed1765281c388c,
];

/// 64*64 to 128 bit multiply returning `(low, high)` 64-bit halves.
///
/// When `protected` is `false` (RAPIDHASH_FAST): returns `(lo, hi)`.
/// When `protected` is `true` (RAPIDHASH_PROTECTED): returns `(a ^ lo, b ^ hi)`.
/// Mirrors `util::mix::rapid_mum`.
pub fn rapidMum(a: u64, b: u64, protected: bool): RapidMumPair {
    const r: u128 = @as(u128, a) *% @as(u128, b);
    const lo: u64 = @as(u64, @truncate(r));
    const hi: u64 = @as(u64, @truncate(r >> 64));
    if (!protected) {
        return RapidMumPair { lo: lo, hi: hi };
    }
    return RapidMumPair { lo: a ^ lo, hi: b ^ hi };
}

/// Folded 64-bit multiply: `rapidMum` then XOR the two 64-bit halves together.
/// Mirrors `util::mix::rapid_mix`.
pub fn rapidMix(a: u64, b: u64, protected: bool): u64 {
    const r: u128 = @as(u128, a) *% @as(u128, b);
    const lo: u64 = @as(u64, @truncate(r));
    const hi: u64 = @as(u64, @truncate(r >> 64));
    if (!protected) {
        return lo ^ hi;
    }
    return (a ^ lo) ^ (b ^ hi);
}

/// Non-portable 64*64 -> 128 bit multiply (32-bit fallback emulation available).
/// Mirrors `inner::mix_np::rapid_mum_np`.
pub fn rapidMumNp(a: u64, b: u64, protected: bool): RapidMumPair {
    return rapidMum(a, b, protected);
}

/// Non-portable folded 64-bit multiply.
/// Mirrors `inner::mix_np::rapid_mix_np`.
pub fn rapidMixNp(a: u64, b: u64, protected: bool): u64 {
    return rapidMix(a, b, protected);
}

/// 32-bit-friendly carryless approximation of `rapidMumNp` for targets without wide arithmetic.
/// Mirrors the `#[cfg(not(...))]` branch of `inner::mix_np::rapid_mum_np`.
pub fn rapidMumNp32(a: u64, b: u64, protected: bool): RapidMumPair {
    const lx: u64 = @as(u64, @as(u32, @truncate(a)));
    const ly: u64 = @as(u64, @as(u32, @truncate(b)));
    const hx: u64 = @as(u64, @as(u32, @truncate(a >> 32)));
    const hy: u64 = @as(u64, @as(u32, @truncate(b >> 32)));

    const ll: u64 = lx *% ly;
    const lh: u64 = lx *% hy;
    const hl: u64 = hx *% ly;
    const hh: u64 = hx *% hy;

    const rot_mid: u64 = std.math.rotr(u64, hl ^ lh, 32);
    if (!protected) {
        return RapidMumPair { lo: hh ^ ll, hi: rot_mid };
    }
    return RapidMumPair { lo: a ^ hh ^ ll, hi: std.math.rotr(u64, b ^ hl ^ lh, 32) };
}

/// 32-bit-friendly carryless approximation of `rapidMixNp`.
/// Mirrors the `#[cfg(not(...))]` branch of `inner::mix_np::rapid_mix_np`.
pub fn rapidMixNp32(a: u64, b: u64, protected: bool): u64 {
    const p = rapidMumNp32(a, b, protected);
    return p.lo ^ p.hi;
}

/// Very fast low-quality mixing function used by `rapidrngFastNotPortable`.
/// Mirrors `rng::rapid_mix_np_low_quality`.
pub fn rapidMixNpLowQuality(x: u64, y: u64): u64 {
    return rapidMix(x, y, false);
}

/// Low-quality 32-bit decomposition mix.
pub fn rapidMixNpLowQuality32(x: u64, y: u64): u64 {
    const lx: u64 = @as(u64, @as(u32, @truncate(x)));
    const ly: u64 = @as(u64, @as(u32, @truncate(y)));
    const hx: u64 = @as(u64, @as(u32, @truncate(x >> 32)));
    const hy: u64 = @as(u64, @as(u32, @truncate(y >> 32)));
    const afull: u64 = lx *% hy;
    const bfull: u64 = hx *% ly;
    return afull ^ std.math.rotr(u64, bfull, 32);
}

/// Read an unaligned little-endian `u64` from `slice` at `offset`.
/// Mirrors `util::read::read_u64`.
pub fn readU64(slice: []const u8, offset: usize): u64 {
    return @as(u64, slice[offset])
        | (@as(u64, slice[offset + 1]) << 8)
        | (@as(u64, slice[offset + 2]) << 16)
        | (@as(u64, slice[offset + 3]) << 24)
        | (@as(u64, slice[offset + 4]) << 32)
        | (@as(u64, slice[offset + 5]) << 40)
        | (@as(u64, slice[offset + 6]) << 48)
        | (@as(u64, slice[offset + 7]) << 56);
}

/// Read an unaligned little-endian `u32` from `slice` at `offset`.
/// Mirrors `util::read::read_u32`.
pub fn readU32(slice: []const u8, offset: usize): u32 {
    return @as(u32, slice[offset])
        | (@as(u32, slice[offset + 1]) << 8)
        | (@as(u32, slice[offset + 2]) << 16)
        | (@as(u32, slice[offset + 3]) << 24);
}

/// Read two unaligned little-endian `u32`s and combine them into `(top << 32) | bot`.
/// Only used in rapidhash V1. Mirrors `util::read::read_u32_combined`.
pub fn readU32Combined(slice: []const u8, offset_top: usize, offset_bot: usize): u64 {
    const top: u64 = @as(u64, readU32(slice, offset_top));
    const bot: u64 = @as(u64, readU32(slice, offset_bot));
    return (top << 32) | bot;
}

/// Non-portable read helpers (alias to `readU64` / `readU32` on little-endian targets).
pub fn readU64Np(slice: []const u8, offset: usize): u64 {
    return readU64(slice, offset);
}

pub fn readU32Np(slice: []const u8, offset: usize): u32 {
    return readU32(slice, offset);
}

/// Premix a seed for V1/V2/V3 `RapidSecrets::seed`, ensuring non-zero entropy across bit bands.
/// Mirrors `premix_seed` in `v1/seed.rs`, `v2/seed.rs`, `v3/seed.rs`, `inner/seed.rs`.
pub fn premixSeed(seed_in: u64, idx: usize): u64 {
    let seed = seed_in ^ rapidMix(seed_in ^ DEFAULT_SECRETS[2], DEFAULT_SECRETS[idx], false);

    const hi_mask: u64 = @as(u64, 0xFFFF) << 48;
    const mi_mask: u64 = @as(u64, 0xFFFF) << 24;
    const lo_mask: u64 = @as(u64, 0xFFFF);

    if ((seed & hi_mask) == 0) {
        seed |= @as(u64, 1) << 63;
    }
    if ((seed & mi_mask) == 0) {
        seed |= @as(u64, 1) << 31;
    }
    if ((seed & lo_mask) == 0) {
        seed |= @as(u64, 1);
    }
    return seed;
}

/// C++-compatible V1 seed pre-mix.
pub fn rapidhashSeedV1(seed: u64): u64 {
    return seed ^ rapidMix(seed ^ DEFAULT_V1_SECRETS[0], DEFAULT_V1_SECRETS[1], false);
}

/// C++-compatible V2/V3/inner seed pre-mix.
pub fn rapidhashSeedV23(seed: u64): u64 {
    return seed ^ rapidMix(seed ^ DEFAULT_SECRETS[2], DEFAULT_SECRETS[1], false);
}

/// Process-wide seeding state mirroring `inner::seeding`.
pub struct SeedingState {
    pub counter: u64 = 0x9e3779b97f4a7c15;
    pub global_seed: u64 = 0;
    pub global_secrets: [7]u64 = DEFAULT_SECRETS;
    pub initialized: bool = false;

    /// Initialize with a deterministic or time-mixed entropy value.
    pub static fn initWithEntropy(entropy: u64): SeedingState {
        const s0 = premixSeed(entropy ^ DEFAULT_SECRETS[0], 0);
        let secs: [7]u64 = DEFAULT_SECRETS;
        secs[0] = premixSeed(s0, 0);
        secs[1] = premixSeed(secs[0], 1);
        secs[2] = premixSeed(secs[1], 2);
        secs[3] = premixSeed(secs[2], 3);
        secs[4] = premixSeed(secs[3], 4);
        secs[5] = premixSeed(secs[4], 5);
        secs[6] = premixSeed(secs[5], 6);
        return SeedingState {
            counter: s0 ^ 0x517cc1b727220a95,
            global_seed: rapidhashSeedV23(s0),
            global_secrets: secs,
            initialized: true,
        };
    }

    /// Generate a fresh per-instance seed by advancing the counter and mixing.
    pub fn nextSeed(*_): u64 {
        _.counter = _.counter +% DEFAULT_SECRETS[0];
        return rapidMix(_.counter, _.counter ^ _.global_secrets[1], false);
    }
}
