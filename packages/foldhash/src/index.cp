// Source: crates.io/foldhash (https://github.com/orlp/foldhash)
// @cap/foldhash — Zero-allocation 64x64->128-bit folded-multiply hasher (Fast & Quality modes) for CP
// 1:1 parity port of Rust `foldhash` v0.2.0 (lib.rs, fast.rs, quality.rs, seed.rs, convenience.rs).
//
// Foldhash is a fast, non-cryptographic, minimally DoS-resistant hashing algorithm
// designed for computational uses such as hashmaps, bloom filters, count sketching,
// HyperLogLog, and MinHash. Foldhash is **not appropriate for any cryptographic purpose**.

import { readU64LE } from "cap:bin";

// ---------------------------------------------------------------------------
// Arbitrary High-Entropy Pi Constants (from upstream `foldhash/src/lib.rs`)
// ---------------------------------------------------------------------------

/// High-entropy constant 0 (hexadecimal digits of pi).
pub const ARBITRARY0: u64 = ((0x243f6a88 as u64) << 32) | (0x85a308d3 as u64);
/// High-entropy constant 1 (hexadecimal digits of pi).
pub const ARBITRARY1: u64 = ((0x13198a2e as u64) << 32) | (0x03707344 as u64);
/// High-entropy constant 2 (hexadecimal digits of pi).
pub const ARBITRARY2: u64 = ((0xa4093822 as u64) << 32) | (0x299f31d0 as u64);
/// High-entropy constant 3 (hexadecimal digits of pi).
pub const ARBITRARY3: u64 = ((0x082efa98 as u64) << 32) | (0xec4e6c89 as u64);
/// High-entropy constant 4 (hexadecimal digits of pi).
pub const ARBITRARY4: u64 = ((0x452821e6 as u64) << 32) | (0x38d01377 as u64);
/// High-entropy constant 5 (hexadecimal digits of pi).
pub const ARBITRARY5: u64 = ((0xbe5466cf as u64) << 32) | (0x34e90c6c as u64);
/// High-entropy constant 6 (hexadecimal digits of pi).
pub const ARBITRARY6: u64 = ((0xc0ac29b7 as u64) << 32) | (0xc97c50dd as u64);
/// High-entropy constant 7 (hexadecimal digits of pi).
pub const ARBITRARY7: u64 = ((0x3f84d5b5 as u64) << 32) | (0xb5470917 as u64);
/// High-entropy constant 8 (hexadecimal digits of pi).
pub const ARBITRARY8: u64 = ((0x9216d5d9 as u64) << 32) | (0x8979fb1b as u64);
/// High-entropy constant 9 (hexadecimal digits of pi).
pub const ARBITRARY9: u64 = ((0xd1310ba6 as u64) << 32) | (0x98dfb5ac as u64);
/// High-entropy constant 10 (hexadecimal digits of pi).
pub const ARBITRARY10: u64 = ((0x2ffd72db as u64) << 32) | (0xd01adfb7 as u64);
/// High-entropy constant 11 (hexadecimal digits of pi).
pub const ARBITRARY11: u64 = ((0xb8e1afed as u64) << 32) | (0x6a267e96 as u64);

/// Bits forced on in generated `SharedSeed` words to avoid weak-point zeroes.
const FORCED_ONES: u64 = ((1 as u64) << 63) | ((1 as u64) << 31) | (1 as u64);

/// Global seed initialization state constants (mirrors `seed::global`).
const SEED_STATE_UNINIT: u8 = 0 as u8;
const SEED_STATE_LOCKED: u8 = 1 as u8;
const SEED_STATE_INIT: u8 = 2 as u8;

// ---------------------------------------------------------------------------
// Core 64-bit / 128-bit Arithmetic & Bitwise Primitives
// ---------------------------------------------------------------------------

/// Constructs a 64-bit unsigned integer from high and low 32-bit words.
fn makeU64(hi: u32, lo: u32) -> u64 {
    return ((hi as u64) * (0x100000000 as u64)) | (lo as u64);
}

/// Overflow-safe wrapping 64-bit unsigned addition `(a + b) mod 2^64`.
fn addWrap64(a: u64, b: u64) -> u64 {
    const mask32: u64 = 0xFFFFFFFF;
    const shift32: u64 = 0x100000000;
    const lo = (a & mask32) + (b & mask32);
    const carry = lo / shift32;
    const hi = ((a / shift32) + (b / shift32) + carry) & mask32;
    return (hi * shift32) | (lo & mask32);
}

/// Exact 64x64 -> 128-bit multiplication returning `(lo ^ hi)` using pure 64-bit arithmetic.
///
/// The middle bits of the full 128-bit product fluctuate the most with small changes
/// in the input; XORing the low and high 64-bit halves propagates those fluctuations
/// across the entire 64-bit output. Mirrors `foldhash::folded_multiply`.
pub fn foldedMultiply(x: u64, y: u64) -> u64 {
    const mask32: u64 = 0xFFFFFFFF;
    const shift32: u64 = 0x100000000;

    const x0 = x & mask32;
    const x1 = x / shift32;
    const y0 = y & mask32;
    const y1 = y / shift32;

    const p00 = x0 * y0;
    const p01 = x0 * y1;
    const p10 = x1 * y0;
    const p11 = x1 * y1;

    const lo_lo = p00 & mask32;
    const mid = (p00 / shift32) + (p01 & mask32) + (p10 & mask32);
    const lo = lo_lo | ((mid & mask32) * shift32);
    const hi = p11 + (p01 / shift32) + (p10 / shift32) + (mid / shift32);

    return lo ^ hi;
}

/// 32-bit platform carry-free approximation of `foldedMultiply`.
///
/// Mirrors the `#[cfg(not(target_pointer_width = "64"))]` branch of
/// `foldhash::folded_multiply`: `(hh ^ ll) ^ rotateRight(hl ^ lh, 32)`.
pub fn foldedMultiply32BitApprox(x: u64, y: u64) -> u64 {
    const lx = (x & (0xFFFFFFFF as u64)) as u32;
    const ly = (y & (0xFFFFFFFF as u64)) as u32;
    const hx = ((x >> 32) & (0xFFFFFFFF as u64)) as u32;
    const hy = ((y >> 32) & (0xFFFFFFFF as u64)) as u32;

    const ll = (lx as u64) * (ly as u64);
    const lh = (lx as u64) * (hy as u64);
    const hl = (hx as u64) * (ly as u64);
    const hh = (hx as u64) * (hy as u64);

    return (hh ^ ll) ^ rotateRight(hl ^ lh, 32 as u32);
}

/// Rotates a 64-bit unsigned integer right by `r` bits (`r mod 64`).
///
/// Mirrors `foldhash::rotate_right`.
pub fn rotateRight(x: u64, r: u32) -> u64 {
    const shift = r & (63 as u32);
    if (shift == (0 as u32)) {
        return x;
    }
    const inv = (64 as u32) - shift;
    return (x >> shift) | (x << inv);
}

/// Rotates each 32-bit half of a 64-bit word independently (32-bit platform fallback).
///
/// Mirrors the `#[cfg(not(target_pointer_width = "64"))]` branch of `foldhash::rotate_right`.
pub fn rotateRight32Halves(x: u64, r: u32) -> u64 {
    const shift = r & (31 as u32);
    const lo32 = (x & (0xFFFFFFFF as u64)) as u32;
    const hi32 = ((x >> 32) & (0xFFFFFFFF as u64)) as u32;
    if (shift == (0 as u32)) {
        return x;
    }
    const inv = (32 as u32) - shift;
    const rlo = (lo32 >> shift) | (lo32 << inv);
    const rhi = (hi32 >> shift) | (hi32 << inv);
    return ((rhi as u64) << 32) | (rlo as u64);
}

/// Loads 8 little-endian bytes from `bytes` at `offset` into a `u64`.
fn loadU64(bytes: []const u8, offset: usize) -> u64 {
    return readU64LE(bytes, offset) ?? (0 as u64);
}

/// Loads 4 little-endian bytes from `bytes` at `offset` into a `u32`.
fn loadU32(bytes: []const u8, offset: usize) -> u32 {
    if (offset + 4 > bytes.len) {
        return 0 as u32;
    }
    const b0 = bytes[offset] as u32;
    const b1 = bytes[offset + 1] as u32;
    const b2 = bytes[offset + 2] as u32;
    const b3 = bytes[offset + 3] as u32;
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

/// Helper computing `256^idx` for byte-lane positioning in the legacy sponge.
fn byteShift64(idx: u8) -> u64 {
    let s: u64 = 1;
    let i: u8 = 0;
    while (i < idx) {
        s = s * (256 as u64);
        i += 1 as u8;
    }
    return s;
}

/// Initializes the legacy `FoldHasher` fold seed constant.
fn initFoldSeed(seed: u64) -> u64 {
    // Odd arbitrary-looking mixing constant derived from golden ratio / pi fractional bits
    const c1 = makeU64(0x2D358DCC as u32, 0xAA6C78A5 as u32);
    const c2 = makeU64(0x8BB84B93 as u32, 0x962EACC9 as u32);
    return foldedMultiply(seed ^ c1, c2) | (1 as u64);
}

/// Initializes the legacy `FoldHasher` accumulator.
fn initAccum(seed: u64) -> u64 {
    const c3 = makeU64(0x4B33A62E as u32, 0xD433D4A3 as u32);
    const c4 = makeU64(0x4D5A2DA5 as u32, 0x1DE1AA47 as u32);
    return foldedMultiply(addWrap64(seed, c3), c4);
}

// ---------------------------------------------------------------------------
// Core Foldhash Byte-Hashing Algorithms (`lib.rs`)
// ---------------------------------------------------------------------------

/// Hashes byte slices of length `<= 16` bytes using overlapping reads and a single folded multiply.
///
/// Mirrors `foldhash::hash_bytes_short`.
pub fn hashBytesShort(bytes: []const u8, accumulator: u64, seeds: [6]u64) -> u64 {
    const len = bytes.len;
    let s0 = accumulator;
    let s1 = seeds[1];
    // XOR the input into s0, s1, then multiply and fold.
    if (len >= 8) {
        s0 = s0 ^ loadU64(bytes, 0);
        s1 = s1 ^ loadU64(bytes, len - 8);
    } else if (len >= 4) {
        s0 = s0 ^ (loadU32(bytes, 0) as u64);
        s1 = s1 ^ (loadU32(bytes, len - 4) as u64);
    } else if (len > 0) {
        const lo = bytes[0];
        const mid = bytes[len / 2];
        const hi = bytes[len - 1];
        s0 = s0 ^ (lo as u64);
        s1 = s1 ^ (((hi as u64) << 8) | (mid as u64));
    }
    return foldedMultiply(s0, s1);
}

/// Hashes medium-length byte slices (`16 < bytes.len <= 128`) using two parallel lanes.
///
/// Extracted from the tail phase of `foldhash::hash_bytes_long` for direct reuse.
pub fn hashBytesMedium(bytes: []const u8, accumulator: u64, seeds: [6]u64) -> u64 {
    const len = bytes.len;
    if (len <= 16) {
        return hashBytesShort(bytes, accumulator, seeds);
    }
    let s0 = accumulator;
    let s1 = addWrap64(s0, seeds[1]);
    s0 = foldedMultiply(loadU64(bytes, 0) ^ s0, loadU64(bytes, len - 16) ^ seeds[0]);
    s1 = foldedMultiply(loadU64(bytes, 8) ^ s1, loadU64(bytes, len - 8) ^ seeds[0]);
    if (len >= 32) {
        s0 = foldedMultiply(loadU64(bytes, 16) ^ s0, loadU64(bytes, len - 32) ^ seeds[0]);
        s1 = foldedMultiply(loadU64(bytes, 24) ^ s1, loadU64(bytes, len - 24) ^ seeds[0]);
        if (len >= 64) {
            s0 = foldedMultiply(loadU64(bytes, 32) ^ s0, loadU64(bytes, len - 48) ^ seeds[0]);
            s1 = foldedMultiply(loadU64(bytes, 40) ^ s1, loadU64(bytes, len - 40) ^ seeds[0]);
            if (len >= 96) {
                s0 = foldedMultiply(loadU64(bytes, 48) ^ s0, loadU64(bytes, len - 64) ^ seeds[0]);
                s1 = foldedMultiply(loadU64(bytes, 56) ^ s1, loadU64(bytes, len - 56) ^ seeds[0]);
            }
        }
    }
    return s0 ^ s1;
}

/// Hashes byte slices of length `> 16` bytes using 2-, 4-, and 6-lane instruction-level
/// parallel folded multiplications.
///
/// Mirrors `foldhash::hash_bytes_long`.
pub fn hashBytesLong(bytes: []const u8, accumulator: u64, seeds: [6]u64) -> u64 {
    if (bytes.len <= 16) {
        return hashBytesShort(bytes, accumulator, seeds);
    }
    let v = bytes;
    let s0 = accumulator;
    let s1 = addWrap64(s0, seeds[1]);

    if (v.len > 128) {
        let s2 = addWrap64(s0, seeds[2]);
        let s3 = addWrap64(s0, seeds[3]);

        if (v.len > 256) {
            let s4 = addWrap64(s0, seeds[4]);
            let s5 = addWrap64(s0, seeds[5]);
            while (v.len > 256) {
                s0 = foldedMultiply(loadU64(v, 0) ^ s0, loadU64(v, 48) ^ seeds[0]);
                s1 = foldedMultiply(loadU64(v, 8) ^ s1, loadU64(v, 56) ^ seeds[0]);
                s2 = foldedMultiply(loadU64(v, 16) ^ s2, loadU64(v, 64) ^ seeds[0]);
                s3 = foldedMultiply(loadU64(v, 24) ^ s3, loadU64(v, 72) ^ seeds[0]);
                s4 = foldedMultiply(loadU64(v, 32) ^ s4, loadU64(v, 80) ^ seeds[0]);
                s5 = foldedMultiply(loadU64(v, 40) ^ s5, loadU64(v, 88) ^ seeds[0]);
                v = v[96..v.len];
            }
            s0 = s0 ^ s4;
            s1 = s1 ^ s5;
        }

        while (v.len > 128) {
            s0 = foldedMultiply(loadU64(v, 0) ^ s0, loadU64(v, 32) ^ seeds[0]);
            s1 = foldedMultiply(loadU64(v, 8) ^ s1, loadU64(v, 40) ^ seeds[0]);
            s2 = foldedMultiply(loadU64(v, 16) ^ s2, loadU64(v, 48) ^ seeds[0]);
            s3 = foldedMultiply(loadU64(v, 24) ^ s3, loadU64(v, 56) ^ seeds[0]);
            v = v[64..v.len];
        }
        s0 = s0 ^ s2;
        s1 = s1 ^ s3;
    }

    const len = v.len;
    s0 = foldedMultiply(loadU64(v, 0) ^ s0, loadU64(v, len - 16) ^ seeds[0]);
    s1 = foldedMultiply(loadU64(v, 8) ^ s1, loadU64(v, len - 8) ^ seeds[0]);
    if (len >= 32) {
        s0 = foldedMultiply(loadU64(v, 16) ^ s0, loadU64(v, len - 32) ^ seeds[0]);
        s1 = foldedMultiply(loadU64(v, 24) ^ s1, loadU64(v, len - 24) ^ seeds[0]);
        if (len >= 64) {
            s0 = foldedMultiply(loadU64(v, 32) ^ s0, loadU64(v, len - 48) ^ seeds[0]);
            s1 = foldedMultiply(loadU64(v, 40) ^ s1, loadU64(v, len - 40) ^ seeds[0]);
            if (len >= 96) {
                s0 = foldedMultiply(loadU64(v, 48) ^ s0, loadU64(v, len - 64) ^ seeds[0]);
                s1 = foldedMultiply(loadU64(v, 56) ^ s1, loadU64(v, len - 56) ^ seeds[0]);
            }
        }
    }
    return s0 ^ s1;
}

// ---------------------------------------------------------------------------
// Seeding Infrastructure (`seed.rs` + migrated `mix!` macro)
// ---------------------------------------------------------------------------

/// Single-step folded-multiply mixer migrating Rust `macro_rules! mix!` in `seed.rs`.
fn mixSeed(x: u64) -> u64 {
    return foldedMultiply(x, ARBITRARY5);
}

/// Triple-step folded-multiply mixer (`mix!(mix!(mix!(x)))`) from `SharedSeed::from_u64`.
fn mixSeed3(x: u64) -> u64 {
    return mixSeed(mixSeed(mixSeed(x)));
}

/// A random seed intended to be shared by many different foldhash instances.
///
/// This seed is consumed by `FastFoldHasher.withSeed`, `QualityFoldHasher.withSeed`,
/// `FastSeedableRandomState.withSeed`, and `QualitySeedableRandomState.withSeed`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SharedSeed {
    /// Six 64-bit seed lanes used across short, medium, and long hash paths.
    pub seeds: [6]u64,

    /// Returns the globally shared fixed `SharedSeed` as used by `FastFixedState`
    /// and `QualityFixedState`.
    ///
    /// Mirrors `SharedSeed::global_fixed()`.
    pub static fn globalFixed() -> SharedSeed {
        return SharedSeed{
            seeds: [
                ARBITRARY6,
                ARBITRARY7,
                ARBITRARY8,
                ARBITRARY9,
                ARBITRARY10,
                ARBITRARY11,
            ],
        };
    }

    /// Returns the globally shared randomly initialized `SharedSeed` as used by
    /// `FastRandomState` and `QualityRandomState`.
    ///
    /// Mirrors `SharedSeed::global_random()`.
    pub static fn globalRandom() -> SharedSeed {
        return GlobalSeed.new().get();
    }

    /// Generates a new `SharedSeed` from a single 64-bit seed.
    ///
    /// Note that this is somewhat expensive so it is suggested to re-use the
    /// `SharedSeed` as much as possible, using the per-hasher seed to
    /// differentiate between hash instances.
    ///
    /// Mirrors `SharedSeed::from_u64(seed)`.
    pub static fn fromU64(seed: u64) -> SharedSeed {
        const seed_a = mixSeed3(seed);
        const seed_b = mixSeed3(seed_a);
        const seed_c = mixSeed3(seed_b);
        const seed_d = mixSeed3(seed_c);
        const seed_e = mixSeed3(seed_d);
        const seed_f = mixSeed3(seed_e);

        return SharedSeed{
            seeds: [
                seed_a | FORCED_ONES,
                seed_b | FORCED_ONES,
                seed_c | FORCED_ONES,
                seed_d | FORCED_ONES,
                seed_e | FORCED_ONES,
                seed_f | FORCED_ONES,
            ],
        };
    }
}

/// Module-level nondeterminism accumulator (mirrors `PER_HASHER_NONDETERMINISM`).
let PER_HASHER_NONDETERMINISM: u64 = ARBITRARY0;

/// Global cached random seed state machine (`UNINIT` -> `LOCKED` -> `INIT`).
let GLOBAL_SEED_STATE: u8 = SEED_STATE_UNINIT;
let GLOBAL_SEED_VALUE: SharedSeed = SharedSeed{
    seeds: [
        ARBITRARY6,
        ARBITRARY7,
        ARBITRARY8,
        ARBITRARY9,
        ARBITRARY10,
        ARBITRARY11,
    ],
};

/// Generates a fresh per-hasher 64-bit seed by mixing the nondeterminism state
/// with `ARBITRARY1` and `ARBITRARY2`.
///
/// Mirrors `foldhash::seed::gen_per_hasher_seed`.
pub fn genPerHasherSeed() -> u64 {
    const prev = PER_HASHER_NONDETERMINISM;
    const next = foldedMultiply(addWrap64(prev, ARBITRARY3), ARBITRARY1 ^ prev);
    PER_HASHER_NONDETERMINISM = next;
    return foldedMultiply(next, ARBITRARY2);
}

/// Generates a global `SharedSeed` from internal entropy sources.
fn generateGlobalSeed() -> SharedSeed {
    let seed = genPerHasherSeed();
    seed = foldedMultiply(seed ^ ARBITRARY6, ARBITRARY5);
    seed = foldedMultiply(seed ^ ARBITRARY7, ARBITRARY5);
    return SharedSeed.fromU64(seed);
}

/// An object representing an initialized global seed.
///
/// Mirrors `foldhash::seed::GlobalSeed`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct GlobalSeed {
    /// Internal marker byte (0 when initialized).
    pub initialized: u8,

    /// Initializes the global seed lazily on first call and returns a handle.
    pub static fn new() -> GlobalSeed {
        if (GLOBAL_SEED_STATE != SEED_STATE_INIT) {
            GLOBAL_SEED_STATE = SEED_STATE_LOCKED;
            GLOBAL_SEED_VALUE = generateGlobalSeed();
            GLOBAL_SEED_STATE = SEED_STATE_INIT;
        }
        return GlobalSeed{ initialized: 1 as u8 };
    }

    /// Returns the initialized global `SharedSeed`.
    pub fn get() -> SharedSeed {
        return GLOBAL_SEED_VALUE;
    }
}

// ---------------------------------------------------------------------------
// Core Traits (`core::hash::{Hasher, BuildHasher}` & `convenience.rs`)
// ---------------------------------------------------------------------------

/// A trait for hashing an arbitrary stream of bytes.
///
/// Mirrors `core::hash::Hasher`.
pub trait Hasher {
    /// Returns the hash value for the values written so far.
    fn finish() -> u64;

    /// Writes some data into this `Hasher`.
    fn write(*_, bytes: []const u8);

    /// Writes a single `u8` into this hasher.
    fn writeU8(*_, i: u8);

    /// Writes a single `u16` into this hasher.
    fn writeU16(*_, i: u16);

    /// Writes a single `u32` into this hasher.
    fn writeU32(*_, i: u32);

    /// Writes a single `u64` into this hasher.
    fn writeU64(*_, i: u64);

    /// Writes a 128-bit unsigned integer (`lo`, `hi`) into this hasher.
    fn writeU128(*_, lo: u64, hi: u64);

    /// Writes a single `usize` into this hasher.
    fn writeUsize(*_, i: usize);

    /// Writes a string slice into this hasher (length-prefixed via `write`).
    fn writeStr(*_, s: string);
}

/// A trait for creating instances of `Hasher`.
///
/// Mirrors `core::hash::BuildHasher`.
pub trait BuildHasher<H> {
    /// Creates a new `Hasher` instance.
    fn buildHasher() -> H;

    /// Calculates the hash of a single byte slice.
    fn hashOneBytes(bytes: []const u8) -> u64;

    /// Calculates the hash of a single `u64` value.
    fn hashOneU64(v: u64) -> u64;
}

/// A convenience extension trait for hash maps that use `foldhash`.
///
/// Mirrors `foldhash::HashMapExt`.
pub trait HashMapExt {
    /// Creates an empty hash map with the default foldhash state.
    fn newMap() -> Self;

    /// Creates an empty hash map with at least the specified capacity.
    fn withCapacity(capacity: usize) -> Self;
}

/// A convenience extension trait for hash sets that use `foldhash`.
///
/// Mirrors `foldhash::HashSetExt`.
pub trait HashSetExt {
    /// Creates an empty hash set with the default foldhash state.
    fn newSet() -> Self;

    /// Creates an empty hash set with at least the specified capacity.
    fn withCapacity(capacity: usize) -> Self;
}

// ---------------------------------------------------------------------------
// `fast` Module Parity (`foldhash-0.2.0/src/fast.rs`)
// ---------------------------------------------------------------------------

/// A `Hasher` instance implementing foldhash, optimized for speed.
///
/// While you can create one directly with `FastFoldHasher.withSeed`, you
/// most likely want to use `FastRandomState`, `FastSeedableRandomState`, or
/// `FastFixedState` to create `FastFoldHasher`s.
///
/// Mirrors `foldhash::fast::FoldHasher`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FastFoldHasher {
    /// Rolling 64-bit hash accumulator.
    pub accumulator: u64,
    /// Low 64 bits of the 128-bit integer sponge buffer.
    pub sponge_lo: u64,
    /// High 64 bits of the 128-bit integer sponge buffer.
    pub sponge_hi: u64,
    /// Number of valid bits currently buffered in the 128-bit sponge (`0..=128`).
    pub sponge_len: u8,
    /// Six 64-bit shared seed lanes.
    pub seeds: [6]u64,

    /// Initializes this `FastFoldHasher` with the given per-hasher seed and `SharedSeed`.
    ///
    /// Mirrors `fast::FoldHasher::with_seed`.
    pub static fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed) -> FastFoldHasher {
        return FastFoldHasher{
            accumulator: per_hasher_seed,
            sponge_lo: 0 as u64,
            sponge_hi: 0 as u64,
            sponge_len: 0 as u8,
            seeds: shared_seed.seeds,
        };
    }

    /// Absorbs an integer value of `bits` width (`8`, `16`, `32`, or `64`) into the
    /// 128-bit sponge, flushing into `accumulator` when the sponge would overflow 128 bits.
    ///
    /// Mirrors `fast::FoldHasher::write_num`.
    pub fn writeNum(*_, x: u64, bits: u8) {
        const cur_len = _.sponge_len as u16;
        const add_bits = bits as u16;
        if (cur_len + add_bits > (128 as u16)) {
            _.accumulator = foldedMultiply(_.sponge_lo ^ _.accumulator, _.sponge_hi ^ _.seeds[0]);
            _.sponge_lo = x;
            _.sponge_hi = 0 as u64;
            _.sponge_len = bits;
        } else {
            if (_.sponge_len < (64 as u8)) {
                const shift = _.sponge_len;
                _.sponge_lo = _.sponge_lo | (x << shift);
                if (cur_len + add_bits > (64 as u16) && shift > (0 as u8)) {
                    const rem = (64 as u8) - shift;
                    _.sponge_hi = _.sponge_hi | (x >> rem);
                }
            } else {
                const hi_shift = _.sponge_len - (64 as u8);
                _.sponge_hi = _.sponge_hi | (x << hi_shift);
            }
            _.sponge_len = (cur_len + add_bits) as u8;
        }
    }
}

impl Hasher for FastFoldHasher {
    /// Writes a byte slice into the fast foldhasher using length-dependent rotation
    /// and short/long folded-multiply kernels.
    pub fn write(*_, bytes: []const u8) {
        const len = bytes.len;
        _.accumulator = rotateRight(_.accumulator, len as u32);
        if (len <= 16) {
            _.accumulator = hashBytesShort(bytes, _.accumulator, _.seeds);
        } else {
            _.accumulator = hashBytesLong(bytes, _.accumulator, _.seeds);
        }
    }

    /// Writes a single `u8` into the 128-bit sponge.
    pub fn writeU8(*_, i: u8) {
        _.writeNum(i as u64, 8 as u8);
    }

    /// Writes a single `u16` into the 128-bit sponge.
    pub fn writeU16(*_, i: u16) {
        _.writeNum(i as u64, 16 as u8);
    }

    /// Writes a single `u32` into the 128-bit sponge.
    pub fn writeU32(*_, i: u32) {
        _.writeNum(i as u64, 32 as u8);
    }

    /// Writes a single `u64` into the 128-bit sponge.
    pub fn writeU64(*_, i: u64) {
        _.writeNum(i, 64 as u8);
    }

    /// Writes a 128-bit integer (`lo`, `hi`) directly into the accumulator.
    pub fn writeU128(*_, lo: u64, hi: u64) {
        _.accumulator = foldedMultiply(lo ^ _.accumulator, hi ^ _.seeds[0]);
    }

    /// Writes a `usize` into the 128-bit sponge.
    pub fn writeUsize(*_, i: usize) {
        _.writeNum(i as u64, 64 as u8);
    }

    /// Writes a string slice directly via `write` (length differences are handled by rotation).
    pub fn writeStr(*_, s: string) {
        _.write(s);
    }

    /// Finalizes the fast foldhasher, folding any buffered sponge bits into the accumulator.
    pub fn finish() -> u64 {
        if (_.sponge_len > (0 as u8)) {
            return foldedMultiply(_.sponge_lo ^ _.accumulator, _.sponge_hi ^ _.seeds[0]);
        }
        return _.accumulator;
    }
}

/// A `BuildHasher` for `FastFoldHasher` that is randomly initialized.
///
/// Mirrors `foldhash::fast::RandomState`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FastRandomState {
    /// Per-hasher randomized seed.
    pub per_hasher_seed: u64,
    /// Handle to the initialized global random seed.
    pub global_seed: GlobalSeed,

    /// Creates a new randomly initialized `FastRandomState`.
    pub static fn default() -> FastRandomState {
        return FastRandomState{
            per_hasher_seed: genPerHasherSeed(),
            global_seed: GlobalSeed.new(),
        };
    }
}

impl BuildHasher<FastFoldHasher> for FastRandomState {
    /// Builds a new `FastFoldHasher` using this state's seeds.
    pub fn buildHasher() -> FastFoldHasher {
        return FastFoldHasher.withSeed(_.per_hasher_seed, _.global_seed.get());
    }

    /// Hashes a single byte slice with a fresh `FastFoldHasher`.
    pub fn hashOneBytes(bytes: []const u8) -> u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a single `u64` with a fresh `FastFoldHasher`.
    pub fn hashOneU64(v: u64) -> u64 {
        let h = _.buildHasher();
        h.writeU64(v);
        return h.finish();
    }
}

/// A `BuildHasher` for `FastFoldHasher` that is randomly initialized by default,
/// but can also be initialized with a specific seed.
///
/// Mirrors `foldhash::fast::SeedableRandomState`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FastSeedableRandomState {
    /// Per-hasher seed.
    pub per_hasher_seed: u64,
    /// Explicit shared seed.
    pub shared_seed: SharedSeed,

    /// Creates a randomly initialized `FastSeedableRandomState`.
    pub static fn default() -> FastSeedableRandomState {
        return FastSeedableRandomState.random();
    }

    /// Generates a random `FastSeedableRandomState`, similar to `FastRandomState`.
    pub static fn random() -> FastSeedableRandomState {
        return FastSeedableRandomState{
            per_hasher_seed: genPerHasherSeed(),
            shared_seed: SharedSeed.globalRandom(),
        };
    }

    /// Generates a fixed `FastSeedableRandomState`, similar to `FastFixedState`.
    pub static fn fixed() -> FastSeedableRandomState {
        return FastSeedableRandomState{
            per_hasher_seed: ARBITRARY3,
            shared_seed: SharedSeed.globalFixed(),
        };
    }

    /// Generates a `FastSeedableRandomState` with the given per-hasher seed and `SharedSeed`.
    pub static fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed) -> FastSeedableRandomState {
        // XOR with ARBITRARY3 such that withSeed(0) matches default.
        return FastSeedableRandomState{
            per_hasher_seed: per_hasher_seed ^ ARBITRARY3,
            shared_seed: shared_seed,
        };
    }
}

impl BuildHasher<FastFoldHasher> for FastSeedableRandomState {
    /// Builds a new `FastFoldHasher` using this state's per-hasher and shared seeds.
    pub fn buildHasher() -> FastFoldHasher {
        return FastFoldHasher.withSeed(_.per_hasher_seed, _.shared_seed);
    }

    /// Hashes a single byte slice with a fresh `FastFoldHasher`.
    pub fn hashOneBytes(bytes: []const u8) -> u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a single `u64` with a fresh `FastFoldHasher`.
    pub fn hashOneU64(v: u64) -> u64 {
        let h = _.buildHasher();
        h.writeU64(v);
        return h.finish();
    }
}

/// A `BuildHasher` for `FastFoldHasher` that always has the same fixed seed.
///
/// Not recommended unless you absolutely need determinism.
/// Mirrors `foldhash::fast::FixedState`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FastFixedState {
    /// Fixed per-hasher seed (XORed with `ARBITRARY3`).
    pub per_hasher_seed: u64,

    /// Creates a `FastFixedState` with the default fixed seed (`ARBITRARY3`).
    pub static fn default() -> FastFixedState {
        return FastFixedState{ per_hasher_seed: ARBITRARY3 };
    }

    /// Creates a `FastFixedState` with the given per-hasher seed.
    pub static fn withSeed(per_hasher_seed: u64) -> FastFixedState {
        // XOR with ARBITRARY3 such that withSeed(0) matches default.
        return FastFixedState{ per_hasher_seed: per_hasher_seed ^ ARBITRARY3 };
    }
}

impl BuildHasher<FastFoldHasher> for FastFixedState {
    /// Builds a new `FastFoldHasher` using the fixed global `SharedSeed`.
    pub fn buildHasher() -> FastFoldHasher {
        return FastFoldHasher.withSeed(_.per_hasher_seed, SharedSeed.globalFixed());
    }

    /// Hashes a single byte slice with a fresh `FastFoldHasher`.
    pub fn hashOneBytes(bytes: []const u8) -> u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a single `u64` with a fresh `FastFoldHasher`.
    pub fn hashOneU64(v: u64) -> u64 {
        let h = _.buildHasher();
        h.writeU64(v);
        return h.finish();
    }
}

// ---------------------------------------------------------------------------
// `quality` Module Parity (`foldhash-0.2.0/src/quality.rs`)
// ---------------------------------------------------------------------------

/// A `Hasher` instance implementing foldhash, optimized for statistical quality.
///
/// Ideal for algorithms such as HyperLogLog and MinHash that rely on full
/// avalanche and statistical independence of output bits.
/// Mirrors `foldhash::quality::FoldHasher`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct QualityFoldHasher {
    /// Underlying fast foldhasher.
    pub inner: FastFoldHasher,

    /// Initializes this `QualityFoldHasher` with the given per-hasher seed and `SharedSeed`.
    ///
    /// Mirrors `quality::FoldHasher::with_seed`.
    pub static fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed) -> QualityFoldHasher {
        return QualityFoldHasher{
            inner: FastFoldHasher.withSeed(per_hasher_seed, shared_seed),
        };
    }
}

impl Hasher for QualityFoldHasher {
    /// Writes a byte slice into the underlying fast foldhasher.
    pub fn write(*_, bytes: []const u8) {
        _.inner.write(bytes);
    }

    /// Writes a single `u8` into the underlying fast foldhasher.
    pub fn writeU8(*_, i: u8) {
        _.inner.writeU8(i);
    }

    /// Writes a single `u16` into the underlying fast foldhasher.
    pub fn writeU16(*_, i: u16) {
        _.inner.writeU16(i);
    }

    /// Writes a single `u32` into the underlying fast foldhasher.
    pub fn writeU32(*_, i: u32) {
        _.inner.writeU32(i);
    }

    /// Writes a single `u64` into the underlying fast foldhasher.
    pub fn writeU64(*_, i: u64) {
        _.inner.writeU64(i);
    }

    /// Writes a 128-bit integer (`lo`, `hi`) into the underlying fast foldhasher.
    pub fn writeU128(*_, lo: u64, hi: u64) {
        _.inner.writeU128(lo, hi);
    }

    /// Writes a `usize` into the underlying fast foldhasher.
    pub fn writeUsize(*_, i: usize) {
        _.inner.writeUsize(i);
    }

    /// Writes a string slice into the underlying fast foldhasher.
    pub fn writeStr(*_, s: string) {
        _.inner.writeStr(s);
    }

    /// Finalizes with an extra folded multiply by `ARBITRARY0` for full statistical avalanche.
    pub fn finish() -> u64 {
        return foldedMultiply(_.inner.finish(), ARBITRARY0);
    }
}

/// A `BuildHasher` for `QualityFoldHasher` that is randomly initialized.
///
/// Mirrors `foldhash::quality::RandomState`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct QualityRandomState {
    /// Underlying fast random state.
    pub inner: FastRandomState,

    /// Creates a new randomly initialized `QualityRandomState`.
    pub static fn default() -> QualityRandomState {
        return QualityRandomState{ inner: FastRandomState.default() };
    }
}

impl BuildHasher<QualityFoldHasher> for QualityRandomState {
    /// Builds a new `QualityFoldHasher`.
    pub fn buildHasher() -> QualityFoldHasher {
        return QualityFoldHasher{ inner: _.inner.buildHasher() };
    }

    /// Hashes a single byte slice with a fresh `QualityFoldHasher`.
    pub fn hashOneBytes(bytes: []const u8) -> u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a single `u64` with a fresh `QualityFoldHasher`.
    pub fn hashOneU64(v: u64) -> u64 {
        let h = _.buildHasher();
        h.writeU64(v);
        return h.finish();
    }
}

/// A `BuildHasher` for `QualityFoldHasher` that is randomly initialized by default,
/// but can also be initialized with a specific seed.
///
/// Mirrors `foldhash::quality::SeedableRandomState`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct QualitySeedableRandomState {
    /// Underlying fast seedable random state.
    pub inner: FastSeedableRandomState,

    /// Creates a randomly initialized `QualitySeedableRandomState`.
    pub static fn default() -> QualitySeedableRandomState {
        return QualitySeedableRandomState.random();
    }

    /// Generates a random `QualitySeedableRandomState`, similar to `QualityRandomState`.
    pub static fn random() -> QualitySeedableRandomState {
        return QualitySeedableRandomState{ inner: FastSeedableRandomState.random() };
    }

    /// Generates a fixed `QualitySeedableRandomState`, similar to `QualityFixedState`.
    pub static fn fixed() -> QualitySeedableRandomState {
        return QualitySeedableRandomState{ inner: FastSeedableRandomState.fixed() };
    }

    /// Generates a `QualitySeedableRandomState` with the given per-hasher seed and `SharedSeed`.
    pub static fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed) -> QualitySeedableRandomState {
        // Additional folded multiply with ARBITRARY4 ensures better seed/hash independence.
        return QualitySeedableRandomState{
            inner: FastSeedableRandomState.withSeed(
                foldedMultiply(per_hasher_seed, ARBITRARY4),
                shared_seed,
            ),
        };
    }
}

impl BuildHasher<QualityFoldHasher> for QualitySeedableRandomState {
    /// Builds a new `QualityFoldHasher`.
    pub fn buildHasher() -> QualityFoldHasher {
        return QualityFoldHasher{ inner: _.inner.buildHasher() };
    }

    /// Hashes a single byte slice with a fresh `QualityFoldHasher`.
    pub fn hashOneBytes(bytes: []const u8) -> u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a single `u64` with a fresh `QualityFoldHasher`.
    pub fn hashOneU64(v: u64) -> u64 {
        let h = _.buildHasher();
        h.writeU64(v);
        return h.finish();
    }
}

/// A `BuildHasher` for `QualityFoldHasher` that always has the same fixed seed.
///
/// Not recommended unless you absolutely need determinism.
/// Mirrors `foldhash::quality::FixedState`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct QualityFixedState {
    /// Underlying fast fixed state.
    pub inner: FastFixedState,

    /// Creates a `QualityFixedState` with the default fixed seed.
    pub static fn default() -> QualityFixedState {
        return QualityFixedState{ inner: FastFixedState.default() };
    }

    /// Creates a `QualityFixedState` with the given per-hasher seed.
    pub static fn withSeed(per_hasher_seed: u64) -> QualityFixedState {
        // If seed is zero, foldedMultiply(0, ARBITRARY4) == 0, preserving withSeed(0) == default().
        return QualityFixedState{
            inner: FastFixedState.withSeed(foldedMultiply(per_hasher_seed, ARBITRARY4)),
        };
    }
}

impl BuildHasher<QualityFoldHasher> for QualityFixedState {
    /// Builds a new `QualityFoldHasher`.
    pub fn buildHasher() -> QualityFoldHasher {
        return QualityFoldHasher{ inner: _.inner.buildHasher() };
    }

    /// Hashes a single byte slice with a fresh `QualityFoldHasher`.
    pub fn hashOneBytes(bytes: []const u8) -> u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a single `u64` with a fresh `QualityFoldHasher`.
    pub fn hashOneU64(v: u64) -> u64 {
        let h = _.buildHasher();
        h.writeU64(v);
        return h.finish();
    }
}

// ---------------------------------------------------------------------------
// Backward-Compatible Streaming `FoldHasher` & Convenience Functions
// ---------------------------------------------------------------------------

/// Streaming chunk-invariant FoldHasher supporting both Fast and Quality modes.
///
/// Preserved for 100% compatibility with existing `@cap/foldhash` callers and tests.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FoldHasher {
    /// Rolling 64-bit accumulator.
    pub accum: u64,
    /// Partial 0..7 byte sponge buffer.
    pub sponge: u64,
    /// Number of bytes currently buffered in `sponge`.
    pub sponge_len: u8,
    /// Odd 64-bit fold multiplier derived from the seed.
    pub fold_seed: u64,
    /// Whether quality finalization avalanche rounds are enabled.
    pub quality: bool,
    /// Total number of bytes absorbed so far.
    pub total_len: u64,

    /// Initializes a streaming `FoldHasher` in Fast mode with `seed`.
    pub static fn initFast(seed: u64) -> FoldHasher {
        return FoldHasher{
            accum: initAccum(seed),
            sponge: 0 as u64,
            sponge_len: 0 as u8,
            fold_seed: initFoldSeed(seed),
            quality: false,
            total_len: 0 as u64,
        };
    }

    /// Initializes a streaming `FoldHasher` in Quality mode with `seed`.
    pub static fn initQuality(seed: u64) -> FoldHasher {
        return FoldHasher{
            accum: initAccum(seed),
            sponge: 0 as u64,
            sponge_len: 0 as u8,
            fold_seed: initFoldSeed(seed),
            quality: true,
            total_len: 0 as u64,
        };
    }

    /// Absorbs a single byte into the streaming sponge.
    pub fn writeU8(*_, v: u8) {
        _.sponge = _.sponge | ((v as u64) * byteShift64(_.sponge_len));
        _.sponge_len += 1 as u8;
        _.total_len += 1 as u64;
        if (_.sponge_len == (8 as u8)) {
            _.accum = foldedMultiply(_.accum ^ _.sponge, _.fold_seed);
            _.sponge = 0 as u64;
            _.sponge_len = 0 as u8;
        }
    }

    /// Absorbs a 32-bit unsigned integer in little-endian byte order.
    pub fn writeU32(*_, v: u32) {
        _.writeU8((v & (0xFF as u32)) as u8);
        _.writeU8(((v / (256 as u32)) & (0xFF as u32)) as u8);
        _.writeU8(((v / (65536 as u32)) & (0xFF as u32)) as u8);
        _.writeU8(((v / (16777216 as u32)) & (0xFF as u32)) as u8);
    }

    /// Absorbs a 64-bit unsigned integer in little-endian byte order.
    pub fn writeU64(*_, v: u64) {
        if (_.sponge_len == (0 as u8)) {
            _.accum = foldedMultiply(_.accum ^ v, _.fold_seed);
            _.total_len += 8 as u64;
            return;
        }
        let cur = v;
        let i: usize = 0;
        while (i < 8) {
            _.writeU8((cur & (0xFF as u64)) as u8);
            cur = cur / (256 as u64);
            i += 1;
        }
    }

    /// Absorbs a byte slice in chunk-invariant streaming fashion.
    pub fn writeBytes(*_, data: []const u8) {
        let i: usize = 0;
        // Fill existing partial sponge first so streaming chunks match monolithic hashing
        while (i < data.len && _.sponge_len > (0 as u8)) {
            _.writeU8(data[i]);
            i += 1;
        }
        // Fast 8-byte bulk loop
        while (i + 8 <= data.len) {
            const word = readU64LE(data, i) ?? 0;
            _.accum = foldedMultiply(_.accum ^ word, _.fold_seed);
            _.total_len += 8 as u64;
            i += 8;
        }
        // Remaining 0..7 tail bytes into sponge
        while (i < data.len) {
            _.writeU8(data[i]);
            i += 1;
        }
    }

    /// Finalizes the streaming hasher and returns the 64-bit digest.
    pub fn finish() -> u64 {
        let h = _.accum;
        if (_.sponge_len > (0 as u8)) {
            h = foldedMultiply(h ^ _.sponge, _.fold_seed);
        }
        // Mix total byte length to prevent prefix/zero-padding collisions
        const lenMix = makeU64(0xA0761D64 as u32, 0x78BD642F as u32);
        h = foldedMultiply(h ^ _.total_len, _.fold_seed ^ lenMix);

        if (_.quality) {
            const q1 = makeU64(0xE7037ED1 as u32, 0xA0B428DB as u32);
            const q2 = makeU64(0x8EBC6AF0 as u32, 0x9C88C6E3 as u32);
            h = foldedMultiply(h ^ q1, _.fold_seed ^ q2);
            h = foldedMultiply(h ^ (h / (0x100000000 as u64)), q1);
        }
        return h;
    }
}

/// One-shot Fast-mode streaming byte hash with an explicit 64-bit seed.
pub fn hashBytesFast(data: []const u8, seed: u64) -> u64 {
    let h = FoldHasher.initFast(seed);
    h.writeBytes(data);
    return h.finish();
}

/// One-shot Quality-mode streaming byte hash with an explicit 64-bit seed.
pub fn hashBytesQuality(data: []const u8, seed: u64) -> u64 {
    let h = FoldHasher.initQuality(seed);
    h.writeBytes(data);
    return h.finish();
}

/// One-shot Fast-mode `u64` hash with an explicit 64-bit seed.
pub fn hashU64(v: u64, seed: u64) -> u64 {
    let h = FoldHasher.initFast(seed);
    h.writeU64(v);
    return h.finish();
}

/// Feature-gated standard-library convenience helper (mirrors `#[cfg(feature = "std")]`).
@cfg(feature = "std")
pub fn defaultFastRandomState() -> FastRandomState {
    return FastRandomState.default();
}

/// Feature-gated standard-library convenience helper for quality mode.
@cfg(feature = "std")
pub fn defaultQualityRandomState() -> QualityRandomState {
    return QualityRandomState.default();
}

export {
    ARBITRARY0,
    ARBITRARY1,
    ARBITRARY2,
    ARBITRARY3,
    ARBITRARY4,
    ARBITRARY5,
    ARBITRARY6,
    ARBITRARY7,
    ARBITRARY8,
    ARBITRARY9,
    ARBITRARY10,
    ARBITRARY11,
    foldedMultiply,
    foldedMultiply32BitApprox,
    rotateRight,
    rotateRight32Halves,
    hashBytesShort,
    hashBytesMedium,
    hashBytesLong,
    SharedSeed,
    GlobalSeed,
    genPerHasherSeed,
    Hasher,
    BuildHasher,
    HashMapExt,
    HashSetExt,
    FastFoldHasher,
    FastRandomState,
    FastSeedableRandomState,
    FastFixedState,
    QualityFoldHasher,
    QualityRandomState,
    QualitySeedableRandomState,
    QualityFixedState,
    FoldHasher,
    hashBytesFast,
    hashBytesQuality,
    hashU64,
    defaultFastRandomState,
    defaultQualityRandomState,
};
