// Source: crates.io/rustc-hash (https://github.com/rust-lang/rustc-hash) v2.1.1
// @cap/rustc-hash — Zero-heap pure-CP fast non-cryptographic FxHash (64-bit, 32-bit, polynomial v2)
// Clean-room MIT CP 1:1 parity port of crates.io `rustc-hash` (lib.rs + random_state.rs + seeded_state.rs)

import { readU16LE, readU32LE, readU64LE } from "cap:bin";

/// Legacy FxHash v1 64-bit mixing seed (`0x517cc1b727220a95`).
pub const FX_SEED_64: u64 = ((0x517cc1b7 as u64) << 32) | (0x27220a95 as u64);
/// Legacy FxHash v1 32-bit mixing seed (`0x9e3779b9`).
pub const FX_SEED_32: u32 = 2654435769;

/// Multiplicative congruential generator (MCG) multiplier for 64-bit `FxHasher` v2.
/// Selected from Guy Steele & Sebastiano Vigna, "Computationally Easy, Spectrally Good Multipliers".
pub const K_64: u64 = 0xf1357aea2e62a9c5;
/// Multiplicative congruential generator (MCG) multiplier for 32-bit `FxHasher` v2.
pub const K_32: u32 = 0x93d765dd;
/// Left-rotation count in `FxHasher::finish` on 64-bit targets (entropy up to 2^26 buckets).
pub const ROTATE_64: u6 = 26;
/// Left-rotation count in `FxHasher::finish` on 32-bit targets.
pub const ROTATE_32: u5 = 15;

/// First pi-derived seed constant for wyhash-inspired `hashBytes`.
pub const SEED1: u64 = 0x243f6a8885a308d3;
/// Second pi-derived seed constant for wyhash-inspired `hashBytes`.
pub const SEED2: u64 = 0x13198a2e03707344;
/// Constant XOR'd into the bulk loop to prevent trivial zero collapse.
pub const PREVENT_TRIVIAL_ZERO_COLLAPSE: u64 = 0xa4093822299f31d0;

/// Global monotonic seed counter backing `FxRandomState.new()`.
let g_random_seed_state: u64 = 0x9e3779b97f4a7c15;

/// Core streaming hasher contract mirroring `core::hash::Hasher`.
pub trait Hasher {
    /// Finalizes the hash state and returns a 64-bit digest.
    fn finish(): u64;
    /// Writes a byte slice into this hasher.
    fn write(*_, bytes: []const u8);
    /// Writes a single `u8` into this hasher.
    fn writeU8(*_, i: u8);
    /// Writes a single `u16` into this hasher.
    fn writeU16(*_, i: u16);
    /// Writes a single `u32` into this hasher.
    fn writeU32(*_, i: u32);
    /// Writes a single `u64` into this hasher.
    fn writeU64(*_, i: u64);
    /// Writes a single `u128` into this hasher.
    fn writeU128(*_, i: u128);
    /// Writes a single `usize` into this hasher.
    fn writeUsize(*_, i: usize);
}

/// Hasher factory contract mirroring `core::hash::BuildHasher`.
pub trait BuildHasher {
    /// Creates a new `FxHasher` initialized from this builder's state.
    fn buildHasher(): FxHasher;
    /// One-shot convenience hash for a `u64` value.
    fn hashOneU64(val: u64): u64;
    /// One-shot convenience hash for a byte slice.
    fn hashOneBytes(bytes: []const u8): u64;
    /// One-shot convenience hash for a UTF-8 string.
    fn hashOneStr(s: string): u64;
}

/// Computes `(a * b) mod 2^64` via 32-bit partial products (used by legacy `FxHasher64`).
fn fxhMul64(a: u64, b: u64): u64 {
    let al: u64 = a & 0xFFFFFFFF;
    let ah: u64 = a >> 32;
    let bl: u64 = b & 0xFFFFFFFF;
    let bh: u64 = b >> 32;
    let p0: u64 = al * bl;
    let p1: u64 = (al * bh) & 0xFFFFFFFF;
    let p2: u64 = (ah * bl) & 0xFFFFFFFF;
    let hi: u64 = ((p0 >> 32) + p1 + p2) & 0xFFFFFFFF;
    return (hi << 32) | (p0 & 0xFFFFFFFF);
}

/// Computes `(a * b) mod 2^32` (used by legacy `FxHasher32`).
fn fxhMul32(a: u32, b: u32): u32 {
    return (((a as u64) * (b as u64)) & 0xFFFFFFFF) as u32;
}

/// Rotates a 64-bit word left by 5 bits.
fn fxhRotl64By5(x: u64): u64 {
    return (x << 5) | (x >> 59);
}

/// Rotates a 32-bit word left by 5 bits.
fn fxhRotl32By5(x: u32): u32 {
    return (x << 5) | (x >> 27);
}

/// Rotates a 64-bit word left by `ROTATE_64` (26 bits) for `FxHasher::finish`.
fn rotl64By26(x: u64): u64 {
    return (x << 26) | (x >> 38);
}

/// Rotates a 32-bit word left by `ROTATE_32` (15 bits) for 32-bit `FxHasher::finish`.
fn rotl32By15(x: u32): u32 {
    return (x << 15) | (x >> 17);
}

/// Rotates a 64-bit word right by 32 bits (used in 32-bit `multiplyMix32`).
fn rotr64By32(x: u64): u64 {
    return (x >> 32) | (x << 32);
}

/// SplitMix64 mixing step used to derive distinct per-instance seeds in `FxRandomState`.
fn splitmix64Step(x: u64): u64 {
    let z: u64 = x +% 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Mixes a 64-bit word into a legacy `FxHasher64` state.
fn fxhAddWord64(hash: u64, word: u64): u64 {
    return fxhMul64(fxhRotl64By5(hash) ^ word, FX_SEED_64);
}

/// Mixes a 32-bit word into a legacy `FxHasher32` state.
fn fxhAddWord32(hash: u32, word: u32): u32 {
    return fxhMul32(fxhRotl32By5(hash) ^ word, FX_SEED_32);
}

/// Legacy v1 byte-slice absorption for 64-bit `FxHasher64`.
fn fxhHashSlice64(hash: u64, data: []const u8): u64 {
    let h: u64 = hash;
    let off: usize = 0;
    let len: usize = data.len;
    while (off + 8 <= len) {
        h = fxhAddWord64(h, readU64LE(data, off) ?? 0);
        off = off + 8;
    }
    if (off + 4 <= len) {
        h = fxhAddWord64(h, (readU32LE(data, off) ?? 0) as u64);
        off = off + 4;
    }
    if (off + 2 <= len) {
        h = fxhAddWord64(h, (readU16LE(data, off) ?? 0) as u64);
        off = off + 2;
    }
    if (off < len) {
        h = fxhAddWord64(h, data[off] as u64);
    }
    return h;
}

/// Legacy v1 byte-slice absorption for 32-bit `FxHasher32`.
fn fxhHashSlice32(hash: u32, data: []const u8): u32 {
    let h: u32 = hash;
    let off: usize = 0;
    let len: usize = data.len;
    while (off + 4 <= len) {
        h = fxhAddWord32(h, readU32LE(data, off) ?? 0);
        off = off + 4;
    }
    if (off + 2 <= len) {
        h = fxhAddWord32(h, (readU16LE(data, off) ?? 0) as u32);
        off = off + 2;
    }
    if (off < len) {
        h = fxhAddWord32(h, data[off] as u32);
    }
    return h;
}

/// 64-bit `multiply_mix`: computes full `u64 * u64 -> u128` product and XORs low and high halves.
/// Direct 1:1 port of `rustc_hash::multiply_mix` (`target_pointer_width = "64"`).
pub fn multiplyMix64(x: u64, y: u64): u64 {
    let full: u128 = (x as u128) * (y as u128);
    let lo: u64 = full as u64;
    let hi: u64 = (full >> 64) as u64;
    return lo ^ hi;
}

/// 32-bit `multiply_mix`: decomposes into 32-bit parts without requiring 128-bit multiplication.
/// Direct 1:1 port of `rustc_hash::multiply_mix` (`target_pointer_width = "32"`).
pub fn multiplyMix32(x: u64, y: u64): u64 {
    let lx: u32 = x as u32;
    let ly: u32 = y as u32;
    let hx: u32 = (x >> 32) as u32;
    let hy: u32 = (y >> 32) as u32;

    let afull: u64 = (lx as u64) * (hy as u64);
    let bfull: u64 = (hx as u64) * (ly as u64);
    return afull ^ rotr64By32(bfull);
}

/// Platform-dispatched `multiply_mix` combining two 64-bit lanes.
pub fn multiplyMix(x: u64, y: u64): u64 {
    return multiplyMix64(x, y);
}

/// A wyhash-inspired non-collision-resistant hash for strings/slices designed by Orson Peters,
/// with a focus on small strings and small codesize.
///
/// Direct 1:1 port of `rustc_hash::hash_bytes`.
pub fn hashBytes(bytes: []const u8): u64 {
    let len: usize = bytes.len;
    let s0: u64 = SEED1;
    let s1: u64 = SEED2;

    if (len <= 16) {
        // XOR the input into s0, s1.
        if (len >= 8) {
            s0 = s0 ^ (readU64LE(bytes, 0) ?? 0);
            s1 = s1 ^ (readU64LE(bytes, len - 8) ?? 0);
        } else if (len >= 4) {
            s0 = s0 ^ ((readU32LE(bytes, 0) ?? 0) as u64);
            s1 = s1 ^ ((readU32LE(bytes, len - 4) ?? 0) as u64);
        } else if (len > 0) {
            let lo: u8 = bytes[0];
            let mid: u8 = bytes[len / 2];
            let hi: u8 = bytes[len - 1];
            s0 = s0 ^ (lo as u64);
            s1 = s1 ^ (((hi as u64) << 8) | (mid as u64));
        }
    } else {
        // Handle bulk (can partially overlap with suffix).
        let off: usize = 0;
        while (off < len - 16) {
            let x: u64 = readU64LE(bytes, off) ?? 0;
            let y: u64 = readU64LE(bytes, off + 8) ?? 0;

            // Replace s1 with a mix of s0, x, and y, and s0 with s1.
            // Prevents trivial zero collapse via XOR with PREVENT_TRIVIAL_ZERO_COLLAPSE.
            let t: u64 = multiplyMix(s0 ^ x, PREVENT_TRIVIAL_ZERO_COLLAPSE ^ y);
            s0 = s1;
            s1 = t;
            off = off + 16;
        }

        let suffix_off: usize = len - 16;
        s0 = s0 ^ (readU64LE(bytes, suffix_off) ?? 0);
        s1 = s1 ^ (readU64LE(bytes, suffix_off + 8) ?? 0);
    }

    return multiplyMix(s0, s1) ^ (len as u64);
}

/// A speedy polynomial hash algorithm used within `rustc`, designed by Orson Peters.
/// Direct 1:1 port of `rustc_hash::FxHasher` (v2.1.1).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FxHasher {
    pub hash: usize,

    /// Creates a `FxHasher` initialized with a given `seed`.
    pub static fn withSeed(seed: usize): FxHasher {
        return FxHasher { hash: seed };
    }

    /// Creates a default `FxHasher` with initial state `0`.
    pub static fn new(): FxHasher {
        return FxHasher { hash: 0 };
    }

    /// Mixes a pointer-sized word into the polynomial hash state.
    pub fn addToHash(*_, i: usize) {
        _.hash = (_.hash +% i) *% (K_64 as usize);
    }

    /// Compresses a byte slice to a single `u64` via `hashBytes` and absorbs it.
    pub fn write(*_, bytes: []const u8) {
        _.writeU64(hashBytes(bytes));
    }

    /// Absorbs a `u8` into the hash state.
    pub fn writeU8(*_, i: u8) {
        _.addToHash(i as usize);
    }

    /// Absorbs a `u16` into the hash state.
    pub fn writeU16(*_, i: u16) {
        _.addToHash(i as usize);
    }

    /// Absorbs a `u32` into the hash state.
    pub fn writeU32(*_, i: u32) {
        _.addToHash(i as usize);
    }

    /// Absorbs a `u64` into the hash state.
    pub fn writeU64(*_, i: u64) {
        _.addToHash(i as usize);
    }

    /// Absorbs a `u128` into the hash state (low 64 bits then high 64 bits).
    pub fn writeU128(*_, i: u128) {
        _.addToHash(i as usize);
        _.addToHash((i >> 64) as usize);
    }

    /// Absorbs a `usize` into the hash state.
    pub fn writeUsize(*_, i: usize) {
        _.addToHash(i);
    }

    /// Absorbs a signed `i8` into the hash state (preserving two's-complement bit pattern).
    pub fn writeI8(*_, i: i8) {
        _.writeU8(i as u8);
    }

    /// Absorbs a signed `i16` into the hash state.
    pub fn writeI16(*_, i: i16) {
        _.writeU16(i as u16);
    }

    /// Absorbs a signed `i32` into the hash state.
    pub fn writeI32(*_, i: i32) {
        _.writeU32(i as u32);
    }

    /// Absorbs a signed `i64` into the hash state.
    pub fn writeI64(*_, i: i64) {
        _.writeU64(i as u64);
    }

    /// Absorbs a signed `i128` into the hash state.
    pub fn writeI128(*_, i: i128) {
        _.writeU128(i as u128);
    }

    /// Absorbs a signed `isize` into the hash state.
    pub fn writeIsize(*_, i: isize) {
        _.writeUsize(i as usize);
    }

    /// No-op length prefix hook mirroring `rustc_hash` nightly `write_length_prefix`.
    pub fn writeLengthPrefix(*_, _len: usize) {
        // Intentionally empty: `write` already encodes length into the compressed digest.
    }

    /// Absorbs a UTF-8 string directly via `write` without an extra separator byte.
    pub fn writeStr(*_, s: string) {
        _.write(s);
    }

    /// Finalizes the hash by rotating high-entropy top bits down into the low bucket bits.
    pub fn finish(): u64 {
        return rotl64By26(_.hash as u64);
    }

    /// Resets the internal hash state back to `0`.
    pub fn reset(*_) {
        _.hash = 0;
    }
}

impl Hasher for FxHasher {
    pub fn finish(): u64 { return _.finish(); }
    pub fn write(*_, bytes: []const u8) { _.write(bytes); }
    pub fn writeU8(*_, i: u8) { _.writeU8(i); }
    pub fn writeU16(*_, i: u16) { _.writeU16(i); }
    pub fn writeU32(*_, i: u32) { _.writeU32(i); }
    pub fn writeU64(*_, i: u64) { _.writeU64(i); }
    pub fn writeU128(*_, i: u128) { _.writeU128(i); }
    pub fn writeUsize(*_, i: usize) { _.writeUsize(i); }
}

/// An implementation of `BuildHasher` that produces default-seeded `FxHasher` instances.
/// Direct 1:1 port of `rustc_hash::FxBuildHasher`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FxBuildHasher {
    pub _marker: u8,

    /// Creates a new `FxBuildHasher`.
    pub static fn new(): FxBuildHasher {
        return FxBuildHasher { _marker: 0 };
    }

    /// Builds a fresh default `FxHasher`.
    pub fn buildHasher(): FxHasher {
        return FxHasher.new();
    }

    /// One-shot hash for `u8`.
    pub fn hashOneU8(v: u8): u64 {
        let h = _.buildHasher();
        h.writeU8(v);
        return h.finish();
    }

    /// One-shot hash for `u16`.
    pub fn hashOneU16(v: u16): u64 {
        let h = _.buildHasher();
        h.writeU16(v);
        return h.finish();
    }

    /// One-shot hash for `u32`.
    pub fn hashOneU32(v: u32): u64 {
        let h = _.buildHasher();
        h.writeU32(v);
        return h.finish();
    }

    /// One-shot hash for `u64`.
    pub fn hashOneU64(v: u64): u64 {
        let h = _.buildHasher();
        h.writeU64(v);
        return h.finish();
    }

    /// One-shot hash for `u128`.
    pub fn hashOneU128(v: u128): u64 {
        let h = _.buildHasher();
        h.writeU128(v);
        return h.finish();
    }

    /// One-shot hash for `usize`.
    pub fn hashOneUsize(v: usize): u64 {
        let h = _.buildHasher();
        h.writeUsize(v);
        return h.finish();
    }

    /// One-shot hash for `i64`.
    pub fn hashOneI64(v: i64): u64 {
        let h = _.buildHasher();
        h.writeI64(v);
        return h.finish();
    }

    /// One-shot hash for a byte slice.
    pub fn hashOneBytes(bytes: []const u8): u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// One-shot hash for a string.
    pub fn hashOneStr(s: string): u64 {
        let h = _.buildHasher();
        h.writeStr(s);
        return h.finish();
    }
}

impl BuildHasher for FxBuildHasher {
    pub fn buildHasher(): FxHasher { return _.buildHasher(); }
    pub fn hashOneU64(val: u64): u64 { return _.hashOneU64(val); }
    pub fn hashOneBytes(bytes: []const u8): u64 { return _.hashOneBytes(bytes); }
    pub fn hashOneStr(s: string): u64 { return _.hashOneStr(s); }
}

/// Alternative `BuildHasher` state allowing `FxHasher` to be initialized with an explicit `seed`.
/// Direct 1:1 port of `rustc_hash::FxSeededState` (`src/seeded_state.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FxSeededState {
    pub seed: usize,

    /// Constructs a new `FxSeededState` initialized with `seed`.
    pub static fn withSeed(seed: usize): FxSeededState {
        return FxSeededState { seed: seed };
    }

    /// Builds an `FxHasher` initialized with this state's `seed`.
    pub fn buildHasher(): FxHasher {
        return FxHasher.withSeed(_.seed);
    }

    /// One-shot seeded hash for a `u64`.
    pub fn hashOneU64(val: u64): u64 {
        let h = _.buildHasher();
        h.writeU64(val);
        return h.finish();
    }

    /// One-shot seeded hash for a byte slice.
    pub fn hashOneBytes(bytes: []const u8): u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// One-shot seeded hash for a string.
    pub fn hashOneStr(s: string): u64 {
        let h = _.buildHasher();
        h.writeStr(s);
        return h.finish();
    }
}

impl BuildHasher for FxSeededState {
    pub fn buildHasher(): FxHasher { return _.buildHasher(); }
    pub fn hashOneU64(val: u64): u64 { return _.hashOneU64(val); }
    pub fn hashOneBytes(bytes: []const u8): u64 { return _.hashOneBytes(bytes); }
    pub fn hashOneStr(s: string): u64 { return _.hashOneStr(s); }
}

/// Alternative `BuildHasher` state initialized with a unique per-instance seed.
/// Mirrors `rustc_hash::FxRandomState` (`src/random_state.rs`): each call to `new()` advances
/// the cached seed so two distinct instances produce distinct hash sequences.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FxRandomState {
    pub seed: usize,

    /// Constructs a new `FxRandomState` with a distinct incremented seed.
    pub static fn new(): FxRandomState {
        let cur: u64 = g_random_seed_state;
        g_random_seed_state = cur +% 1;
        let mixed: u64 = splitmix64Step(cur);
        return FxRandomState { seed: mixed as usize };
    }

    /// Constructs a new `FxRandomState` mixed with caller-supplied entropy.
    pub static fn withEntropy(entropy: usize): FxRandomState {
        let cur: u64 = g_random_seed_state ^ (entropy as u64);
        g_random_seed_state = g_random_seed_state +% 1;
        let mixed: u64 = splitmix64Step(cur);
        return FxRandomState { seed: mixed as usize };
    }

    /// Builds an `FxHasher` initialized with this random state's `seed`.
    pub fn buildHasher(): FxHasher {
        return FxHasher.withSeed(_.seed);
    }

    /// One-shot randomized hash for a `u64`.
    pub fn hashOneU64(val: u64): u64 {
        let h = _.buildHasher();
        h.writeU64(val);
        return h.finish();
    }

    /// One-shot randomized hash for a byte slice.
    pub fn hashOneBytes(bytes: []const u8): u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// One-shot randomized hash for a string.
    pub fn hashOneStr(s: string): u64 {
        let h = _.buildHasher();
        h.writeStr(s);
        return h.finish();
    }
}

impl BuildHasher for FxRandomState {
    pub fn buildHasher(): FxHasher { return _.buildHasher(); }
    pub fn hashOneU64(val: u64): u64 { return _.hashOneU64(val); }
    pub fn hashOneBytes(bytes: []const u8): u64 { return _.hashOneBytes(bytes); }
    pub fn hashOneStr(s: string): u64 { return _.hashOneStr(s); }
}

/// Legacy v1 64-bit FxHasher (rotl5 + XOR + mul by `FX_SEED_64`), preserved for backwards compatibility.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FxHasher64 {
    pub hash: u64,

    /// Creates a new `FxHasher64` with initial state `0`.
    pub static fn new(): FxHasher64 {
        return FxHasher64 { hash: 0 };
    }

    /// Creates a new `FxHasher64` initialized with `seed`.
    pub static fn withSeed(seed: u64): FxHasher64 {
        return FxHasher64 { hash: seed };
    }

    /// Absorbs a `usize` word.
    pub fn writeUsize(*_, v: usize) {
        _.hash = fxhAddWord64(_.hash, v as u64);
    }

    /// Absorbs a `u64` word.
    pub fn writeU64(*_, v: u64) {
        _.hash = fxhAddWord64(_.hash, v);
    }

    /// Absorbs a `u32` word.
    pub fn writeU32(*_, v: u32) {
        _.hash = fxhAddWord64(_.hash, v as u64);
    }

    /// Absorbs a mutable byte slice.
    pub fn writeBytes(*_, data: []u8) {
        _.hash = fxhHashSlice64(_.hash, data);
    }

    /// Absorbs a UTF-8 string.
    pub fn writeStr(*_, s: string) {
        _.hash = fxhHashSlice64(_.hash, s);
    }

    /// Returns the accumulated 64-bit hash digest.
    pub fn finish(): u64 {
        return _.hash;
    }

    /// Resets the accumulated hash to `0`.
    pub fn reset(*_) {
        _.hash = 0;
    }
}

/// Legacy v1 32-bit FxHasher (rotl5 + XOR + mul by `FX_SEED_32`), preserved for backwards compatibility.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FxHasher32 {
    pub hash: u32,

    /// Creates a new `FxHasher32` with initial state `0`.
    pub static fn new(): FxHasher32 {
        return FxHasher32 { hash: 0 };
    }

    /// Creates a new `FxHasher32` initialized with `seed`.
    pub static fn withSeed(seed: u32): FxHasher32 {
        return FxHasher32 { hash: seed };
    }

    /// Absorbs a `u32` word.
    pub fn writeU32(*_, v: u32) {
        _.hash = fxhAddWord32(_.hash, v);
    }

    /// Absorbs a mutable byte slice.
    pub fn writeBytes(*_, data: []u8) {
        _.hash = fxhHashSlice32(_.hash, data);
    }

    /// Absorbs a UTF-8 string.
    pub fn writeStr(*_, s: string) {
        _.hash = fxhHashSlice32(_.hash, s);
    }

    /// Returns the accumulated 32-bit hash digest.
    pub fn finish(): u32 {
        return _.hash;
    }

    /// Resets the accumulated hash to `0`.
    pub fn reset(*_) {
        _.hash = 0;
    }
}

/// Computes a one-shot legacy v1 64-bit FxHash over `data`.
pub fn fxHash64(data: []u8): u64 {
    let h = FxHasher64.new();
    h.writeBytes(data);
    return h.finish();
}

/// Computes a one-shot legacy v1 64-bit FxHash over string `s`.
pub fn fxHash64Str(s: string): u64 {
    let h = FxHasher64.new();
    h.writeStr(s);
    return h.finish();
}

/// Computes a one-shot legacy v1 32-bit FxHash over `data`.
pub fn fxHash32(data: []u8): u32 {
    let h = FxHasher32.new();
    h.writeBytes(data);
    return h.finish();
}

/// Computes a one-shot v2 `FxHasher` digest for a `u64` using `FxBuildHasher`.
pub fn fxHashOneU64(val: u64): u64 {
    let b = FxBuildHasher.new();
    return b.hashOneU64(val);
}

/// Computes a one-shot v2 `FxHasher` digest for a byte slice using `FxBuildHasher`.
pub fn fxHashOneBytes(bytes: []const u8): u64 {
    let b = FxBuildHasher.new();
    return b.hashOneBytes(bytes);
}

/// Computes a one-shot v2 `FxHasher` digest for a string using `FxBuildHasher`.
pub fn fxHashOneStr(s: string): u64 {
    let b = FxBuildHasher.new();
    return b.hashOneStr(s);
}

/// Computes a hash-table bucket index for `hash` given a power-of-two `bucket_count`.
/// Mirrors `FxHashMap` / `FxHashSet` bucket indexing on low bits after `FxHasher::finish` rotation.
pub fn fxBucketIndex(hash: u64, bucket_count: usize): usize {
    if (bucket_count == 0) {
        return 0;
    }
    return (hash as usize) & (bucket_count - 1);
}

/// Ported from Rust `macro_rules! test_hash!` in `rustc-hash/src/lib.rs`.
/// Verifies that `FxBuildHasher.hashOneU64(value) == expected`.
pub fn verifyHashU64(value: u64, expected: u64): bool {
    let b = FxBuildHasher.new();
    return b.hashOneU64(value) == expected;
}

/// Ported from Rust `macro_rules! test_hash!` in `rustc-hash/src/lib.rs`.
/// Verifies that `FxBuildHasher.hashOneBytes(bytes) == expected`.
pub fn verifyHashBytes(bytes: []const u8, expected: u64): bool {
    let b = FxBuildHasher.new();
    return b.hashOneBytes(bytes) == expected;
}
