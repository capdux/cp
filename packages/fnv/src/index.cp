// Source: crates.io/fnv (https://github.com/servo/rust-fnv)
/// An implementation of the Fowler-Noll-Vo (FNV) hash function (1:1 port of Rust `fnv` v1.0.7)
/// together with 32-bit FNV-1a and 64-bit FxHash (`rustc-hash`) streaming hashers.
///
/// ## About
///
/// The FNV hash function is a custom `Hasher` implementation that is especially efficient
/// for small hash keys (such as integers, short identifiers, and fixed-size tuples).
/// Compared to keyed cryptographic-grade hashers like SipHash, FNV performs fewer
/// per-byte operations and avoids seed-mixing overhead on short inputs.
///
/// ## Trade-offs
///
/// FNV processes one byte at a time, so throughput on large multi-kilobyte buffers is
/// lower than word-oriented hashers such as `FxHasher`. Furthermore, FNV is a
/// non-cryptographic, unkeyed hash function and provides no collision-resistance
/// guarantees against adversarially crafted inputs. Use FNV only when keys are small
/// and inputs are trusted or internal (for example, compiler symbol tables or local maps).
///
/// ## Reference
///
/// - Fowler-Noll-Vo specification: http://www.isthe.com/chongo/tech/comp/fnv/index.html

import { readU16LE, readU32LE, readU64LE } from "cap:bin";

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Standard 32-bit FNV-1 / FNV-1a offset basis (`2166136261`).
pub const FNV32_OFFSET_BASIS: u32 = 0x811c9dc5;

/// Standard 32-bit FNV-1 / FNV-1a prime (`16777619`).
pub const FNV32_PRIME: u32 = 0x01000193;

/// Standard 64-bit FNV-1 / FNV-1a offset basis (`14695981039346656037`).
pub const FNV64_OFFSET_BASIS: u64 = ((0xcbf29ce4 as u64) << 32) | (0x84222325 as u64);

/// Standard 64-bit FNV-1 / FNV-1a prime (`1099511628211`).
pub const FNV64_PRIME: u64 = ((0x00000100 as u64) << 32) | (0x000001b3 as u64);

/// 64-bit golden-ratio multiplier constant `K` used by `rustc-hash` (`FxHasher`).
pub const FX_HASH_K: u64 = ((0x517cc1b7 as u64) << 32) | (0x27220a95 as u64);

// ============================================================================
// Core Traits (mirroring `core::default::Default`, `core::hash::Hasher`,
// and `core::hash::BuildHasher`)
// ============================================================================

/// A trait for giving a type a useful default value (mirrors `core::default::Default`).
pub trait Default {
    /// Returns the default value for this type.
    static fn default(): Self;
}

/// A trait for hashing an arbitrary stream of bytes (mirrors `core::hash::Hasher`).
///
/// Instances of `Hasher` usually represent state that is changed while hashing data.
/// `Hasher` provides a fairly basic interface for retrieving the generated hash (with
/// `finish`), and writing bytes or primitive integers into the hash state.
pub trait Hasher {
    /// Returns the hash value for the values written so far.
    fn finish(): u64;

    /// Writes some byte slice data into this `Hasher`.
    fn writeSlice(*_, bytes: []const u8);

    /// Writes a single `u8` into this hasher.
    fn writeU8(*_, i: u8);

    /// Writes a single `u16` (little-endian) into this hasher.
    fn writeU16(*_, i: u16);

    /// Writes a single `u32` (little-endian) into this hasher.
    fn writeU32(*_, i: u32);

    /// Writes a single `u64` (little-endian) into this hasher.
    fn writeU64(*_, i: u64);

    /// Writes a single `usize` into this hasher.
    fn writeUsize(*_, i: usize);
}

/// A trait for creating instances of `Hasher` (mirrors `core::hash::BuildHasher`).
///
/// A `BuildHasher` is typically used (e.g. by hash tables) to create fresh `Hasher`
/// instances for each key lookup or insertion.
pub trait BuildHasher<H> {
    /// Creates a new hasher instance.
    fn buildHasher(): H;
}

// ============================================================================
// Overflow-Safe Wrapping Arithmetic Helpers
// ============================================================================

/// Exact 32-bit wrapping multiplication `(a * b) mod 2^32` without overflow.
fn mulWrap32(a: u32, b: u32) -> u32 {
    return (((a as u64) * (b as u64)) & 0xFFFFFFFF) as u32;
}

/// Exact 64-bit wrapping multiplication `(a * b) mod 2^64` without overflow.
fn mulWrap64(a: u64, b: u64) -> u64 {
    const a_lo = a & 0xFFFFFFFF;
    const a_hi = a >> 32;
    const b_lo = b & 0xFFFFFFFF;
    const b_hi = b >> 32;

    const p0 = a_lo * b_lo;
    const p1 = (a_lo * b_hi) & 0xFFFFFFFF;
    const p2 = (a_hi * b_lo) & 0xFFFFFFFF;
    const hi = ((p0 >> 32) + p1 + p2) & 0xFFFFFFFF;
    return (p0 & 0xFFFFFFFF) | (hi << 32);
}

/// Rotates a 64-bit unsigned integer left by 5 bits (used by `FxHasher`).
fn rotl64By5(x: u64) -> u64 {
    return (x << 5) | (x >> 59);
}

// ============================================================================
// 1. Canonical Rust `fnv::FnvHasher` (64-bit FNV-1a)
// ============================================================================

/// An implementation of the 64-bit Fowler-Noll-Vo (FNV-1a) hash function.
///
/// Direct 1:1 port of Rust `fnv::FnvHasher(u64)`. Can be constructed with the
/// standard FNV-1a 64-bit offset basis via `FnvHasher.default()` / `FnvHasher.new()`,
/// or seeded with a custom initial state via `FnvHasher.withKey(key)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FnvHasher {
    /// Internal 64-bit FNV-1a accumulator state.
    pub state: u64 = FNV64_OFFSET_BASIS,

    /// Creates a new `FnvHasher` initialized to `FNV64_OFFSET_BASIS` (`0xcbf29ce484222325`).
    pub static fn new() -> FnvHasher {
        return FnvHasher { state: FNV64_OFFSET_BASIS };
    }

    /// Creates an FNV hasher starting with a state corresponding to the hash `key`
    /// (mirrors Rust `FnvHasher::with_key`).
    pub static fn withKey(key: u64) -> FnvHasher {
        return FnvHasher { state: key };
    }

    /// Resets the hasher state back to `FNV64_OFFSET_BASIS`.
    pub fn reset(*_) {
        _.state = FNV64_OFFSET_BASIS;
    }

    /// Writes a single byte into the FNV-1a 64-bit state.
    pub fn writeByte(*_, b: u8) {
        _.state = mulWrap64(_.state ^ (b as u64), FNV64_PRIME);
    }

    /// Writes a UTF-8 string into the FNV-1a 64-bit state.
    pub fn write(*_, data: string) {
        let i: usize = 0;
        while (i < data.len) {
            _.state = mulWrap64(_.state ^ (data[i] as u64), FNV64_PRIME);
            i += 1;
        }
    }

    /// Writes a byte slice into the FNV-1a 64-bit state.
    pub fn writeBytes(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.state = mulWrap64(_.state ^ (bytes[i] as u64), FNV64_PRIME);
            i += 1;
        }
    }

    /// Writes a signed 8-bit integer into this hasher.
    pub fn writeI8(*_, i: i8) {
        _.writeByte(i as u8);
    }

    /// Writes a signed 16-bit integer (little-endian) into this hasher.
    pub fn writeI16(*_, i: i16) {
        const u: u16 = i as u16;
        _.writeByte((u & 0xFF) as u8);
        _.writeByte(((u >> 8) & 0xFF) as u8);
    }

    /// Writes a signed 32-bit integer (little-endian) into this hasher.
    pub fn writeI32(*_, i: i32) {
        const u: u32 = i as u32;
        _.writeByte((u & 0xFF) as u8);
        _.writeByte(((u >> 8) & 0xFF) as u8);
        _.writeByte(((u >> 16) & 0xFF) as u8);
        _.writeByte(((u >> 24) & 0xFF) as u8);
    }

    /// Writes a signed 64-bit integer (little-endian) into this hasher.
    pub fn writeI64(*_, i: i64) {
        const u: u64 = i as u64;
        _.writeU32((u & 0xFFFFFFFF) as u32);
        _.writeU32(((u >> 32) & 0xFFFFFFFF) as u32);
    }

    /// Writes a signed pointer-sized integer into this hasher.
    pub fn writeIsize(*_, i: isize) {
        _.writeU64(i as u64);
    }
}

/// Default `FnvHasher` starts at `0xcbf29ce484222325` (mirrors `impl Default for FnvHasher`).
impl Default for FnvHasher {
    static fn default(): FnvHasher {
        return FnvHasher { state: FNV64_OFFSET_BASIS };
    }
}

/// `Hasher` implementation for `FnvHasher` (mirrors `impl Hasher for FnvHasher`).
impl Hasher for FnvHasher {
    pub fn finish(): u64 {
        return _.state;
    }

    pub fn writeSlice(*_, bytes: []const u8) {
        _.writeBytes(bytes);
    }

    pub fn writeU8(*_, i: u8) {
        _.writeByte(i);
    }

    pub fn writeU16(*_, i: u16) {
        _.writeByte((i & 0xFF) as u8);
        _.writeByte(((i >> 8) & 0xFF) as u8);
    }

    pub fn writeU32(*_, i: u32) {
        _.writeByte((i & 0xFF) as u8);
        _.writeByte(((i >> 8) & 0xFF) as u8);
        _.writeByte(((i >> 16) & 0xFF) as u8);
        _.writeByte(((i >> 24) & 0xFF) as u8);
    }

    pub fn writeU64(*_, i: u64) {
        _.writeU32((i & 0xFFFFFFFF) as u32);
        _.writeU32(((i >> 32) & 0xFFFFFFFF) as u32);
    }

    pub fn writeUsize(*_, i: usize) {
        _.writeU64(i as u64);
    }
}

/// A builder for default `FnvHasher` instances (mirrors Rust `pub type FnvBuildHasher = BuildHasherDefault<FnvHasher>`).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FnvBuildHasher {
    /// Creates a new `FnvBuildHasher`.
    pub static fn new() -> FnvBuildHasher {
        return FnvBuildHasher {};
    }

    /// Convenience one-shot hash of a byte slice using a fresh `FnvHasher`.
    pub fn hashBytes(bytes: []const u8) -> u64 {
        let h = FnvHasher.new();
        h.writeBytes(bytes);
        return h.finish();
    }

    /// Convenience one-shot hash of a UTF-8 string using a fresh `FnvHasher`.
    pub fn hashStr(s: string) -> u64 {
        let h = FnvHasher.new();
        h.write(s);
        return h.finish();
    }

    /// Convenience one-shot hash of a `u64` value using a fresh `FnvHasher`.
    pub fn hashU64(v: u64) -> u64 {
        let h = FnvHasher.new();
        h.writeU64(v);
        return h.finish();
    }
}

impl Default for FnvBuildHasher {
    static fn default(): FnvBuildHasher {
        return FnvBuildHasher {};
    }
}

impl BuildHasher<FnvHasher> for FnvBuildHasher {
    pub fn buildHasher(): FnvHasher {
        return FnvHasher.new();
    }
}

// ============================================================================
// 2. FNV-1a 32-bit Streaming Hasher
// ============================================================================

/// Zero-allocation 32-bit FNV-1a streaming hasher.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Fnv32Hasher {
    /// Current 32-bit FNV-1a accumulator state.
    pub state: u32 = FNV32_OFFSET_BASIS,

    /// Creates a new 32-bit FNV-1a hasher initialized to `FNV32_OFFSET_BASIS`.
    pub static fn init() -> Fnv32Hasher {
        return Fnv32Hasher { state: FNV32_OFFSET_BASIS };
    }

    /// Creates a 32-bit FNV-1a hasher seeded with a custom initial `key`.
    pub static fn withKey(key: u32) -> Fnv32Hasher {
        return Fnv32Hasher { state: key };
    }

    /// Resets the hasher state back to `FNV32_OFFSET_BASIS`.
    pub fn reset(*_) {
        _.state = FNV32_OFFSET_BASIS;
    }

    /// Absorbs a single byte into the 32-bit FNV-1a state.
    pub fn writeByte(*_, b: u8) {
        _.state = mulWrap32(_.state ^ (b as u32), FNV32_PRIME);
    }

    /// Absorbs a UTF-8 string into the 32-bit FNV-1a state.
    pub fn write(*_, data: string) {
        let i: usize = 0;
        while (i < data.len) {
            _.state = mulWrap32(_.state ^ (data[i] as u32), FNV32_PRIME);
            i += 1;
        }
    }

    /// Absorbs a raw byte slice into the 32-bit FNV-1a state.
    pub fn writeSlice(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.state = mulWrap32(_.state ^ (bytes[i] as u32), FNV32_PRIME);
            i += 1;
        }
    }

    /// Absorbs a 16-bit unsigned integer (little-endian).
    pub fn writeU16(*_, v: u16) {
        _.writeByte((v & 0xFF) as u8);
        _.writeByte(((v >> 8) & 0xFF) as u8);
    }

    /// Absorbs a 32-bit unsigned integer (little-endian).
    pub fn writeU32(*_, v: u32) {
        _.writeByte((v & 0xFF) as u8);
        _.writeByte(((v >> 8) & 0xFF) as u8);
        _.writeByte(((v >> 16) & 0xFF) as u8);
        _.writeByte(((v >> 24) & 0xFF) as u8);
    }

    /// Absorbs a 64-bit unsigned integer (little-endian).
    pub fn writeU64(*_, v: u64) {
        _.writeU32((v & 0xFFFFFFFF) as u32);
        _.writeU32(((v >> 32) & 0xFFFFFFFF) as u32);
    }

    /// Returns the finalized 32-bit FNV-1a hash value.
    pub fn finish() -> u32 {
        return _.state;
    }
}

impl Default for Fnv32Hasher {
    static fn default(): Fnv32Hasher {
        return Fnv32Hasher.init();
    }
}

/// Builder for default `Fnv32Hasher` instances.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct Fnv32BuildHasher {
    /// Creates a new `Fnv32BuildHasher`.
    pub static fn new() -> Fnv32BuildHasher {
        return Fnv32BuildHasher {};
    }
}

impl Default for Fnv32BuildHasher {
    static fn default(): Fnv32BuildHasher {
        return Fnv32BuildHasher {};
    }
}

impl BuildHasher<Fnv32Hasher> for Fnv32BuildHasher {
    pub fn buildHasher(): Fnv32Hasher {
        return Fnv32Hasher.init();
    }
}

/// Computes the standard FNV-1a 32-bit hash of `data`.
pub fn fnv1a32(data: string) -> u32 {
    let h = Fnv32Hasher.init();
    h.write(data);
    return h.finish();
}

/// Computes the standard FNV-1a 32-bit hash of a raw byte slice.
pub fn fnv1a32Bytes(data: []const u8) -> u32 {
    let h = Fnv32Hasher.init();
    h.writeSlice(data);
    return h.finish();
}

/// Computes a seeded FNV-1a 32-bit hash of a raw byte slice starting from `key`.
pub fn fnv1a32WithKey(key: u32, data: []const u8) -> u32 {
    let h = Fnv32Hasher.withKey(key);
    h.writeSlice(data);
    return h.finish();
}

/// Computes the original FNV-1 (multiply-then-XOR) 32-bit hash of a byte slice.
pub fn fnv1_32(data: []const u8) -> u32 {
    let state: u32 = FNV32_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        state = mulWrap32(state, FNV32_PRIME) ^ (data[i] as u32);
        i += 1;
    }
    return state;
}

// ============================================================================
// 3. FNV-1a 64-bit Streaming Hasher
// ============================================================================

/// Zero-allocation 64-bit FNV-1a streaming hasher.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Fnv64Hasher {
    /// Current 64-bit FNV-1a accumulator state.
    pub state: u64 = FNV64_OFFSET_BASIS,

    /// Creates a new 64-bit FNV-1a hasher initialized to `FNV64_OFFSET_BASIS`.
    pub static fn init() -> Fnv64Hasher {
        return Fnv64Hasher { state: FNV64_OFFSET_BASIS };
    }

    /// Creates a 64-bit FNV-1a hasher seeded with a custom initial `key`.
    pub static fn withKey(key: u64) -> Fnv64Hasher {
        return Fnv64Hasher { state: key };
    }

    /// Resets the hasher state back to `FNV64_OFFSET_BASIS`.
    pub fn reset(*_) {
        _.state = FNV64_OFFSET_BASIS;
    }

    /// Absorbs a single byte into the 64-bit FNV-1a state.
    pub fn writeByte(*_, b: u8) {
        _.state = mulWrap64(_.state ^ (b as u64), FNV64_PRIME);
    }

    /// Absorbs a UTF-8 string into the 64-bit FNV-1a state.
    pub fn write(*_, data: string) {
        let i: usize = 0;
        while (i < data.len) {
            _.state = mulWrap64(_.state ^ (data[i] as u64), FNV64_PRIME);
            i += 1;
        }
    }

    /// Absorbs a raw byte slice into the 64-bit FNV-1a state.
    pub fn writeBytes(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.state = mulWrap64(_.state ^ (bytes[i] as u64), FNV64_PRIME);
            i += 1;
        }
    }

    /// Returns the finalized 64-bit FNV-1a hash value.
    pub fn finish() -> u64 {
        return _.state;
    }
}

impl Default for Fnv64Hasher {
    static fn default(): Fnv64Hasher {
        return Fnv64Hasher.init();
    }
}

impl Hasher for Fnv64Hasher {
    pub fn finish(): u64 {
        return _.state;
    }

    pub fn writeSlice(*_, bytes: []const u8) {
        _.writeBytes(bytes);
    }

    pub fn writeU8(*_, i: u8) {
        _.writeByte(i);
    }

    pub fn writeU16(*_, i: u16) {
        _.writeByte((i & 0xFF) as u8);
        _.writeByte(((i >> 8) & 0xFF) as u8);
    }

    pub fn writeU32(*_, i: u32) {
        _.writeByte((i & 0xFF) as u8);
        _.writeByte(((i >> 8) & 0xFF) as u8);
        _.writeByte(((i >> 16) & 0xFF) as u8);
        _.writeByte(((i >> 24) & 0xFF) as u8);
    }

    pub fn writeU64(*_, i: u64) {
        _.writeU32((i & 0xFFFFFFFF) as u32);
        _.writeU32(((i >> 32) & 0xFFFFFFFF) as u32);
    }

    pub fn writeUsize(*_, i: usize) {
        _.writeU64(i as u64);
    }
}

/// Computes the standard FNV-1a 64-bit hash of `data`.
pub fn fnv1a64(data: string) -> u64 {
    let h = Fnv64Hasher.init();
    h.write(data);
    return h.finish();
}

/// Computes the standard FNV-1a 64-bit hash of a raw byte slice.
pub fn fnv1a64Bytes(data: []const u8) -> u64 {
    let h = Fnv64Hasher.init();
    h.writeBytes(data);
    return h.finish();
}

/// Computes a seeded FNV-1a 64-bit hash of a raw byte slice starting from `key`.
pub fn fnv1a64WithKey(key: u64, data: []const u8) -> u64 {
    let h = Fnv64Hasher.withKey(key);
    h.writeBytes(data);
    return h.finish();
}

/// Computes the original FNV-1 (multiply-then-XOR) 64-bit hash of a byte slice.
pub fn fnv1_64(data: []const u8) -> u64 {
    let state: u64 = FNV64_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        state = mulWrap64(state, FNV64_PRIME) ^ (data[i] as u64);
        i += 1;
    }
    return state;
}

// ============================================================================
// 4. FxHash 64-bit Streaming Hasher (`rustc-hash` algorithm)
// ============================================================================

/// Fast 64-bit word-oriented streaming hasher implementing the `rustc-hash` (FxHash) algorithm.
///
/// Absorbs 8-byte little-endian words via `rotl(state, 5) ^ word` followed by
/// wrapping multiplication by `FX_HASH_K`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FxHasher {
    /// Current 64-bit FxHash accumulator state.
    pub state: u64 = 0,

    /// Creates a new `FxHasher` with initial state `0`.
    pub static fn init() -> FxHasher {
        return FxHasher { state: 0 };
    }

    /// Creates a new `FxHasher` initialized with a custom `seed`.
    pub static fn withSeed(seed: u64) -> FxHasher {
        return FxHasher { state: seed };
    }

    /// Resets the hasher state back to `0`.
    pub fn reset(*_) {
        _.state = 0;
    }

    /// Absorbs a single 64-bit word into the FxHash state.
    pub fn writeU64(*_, v: u64) {
        _.state = mulWrap64(rotl64By5(_.state) ^ v, FX_HASH_K);
    }

    /// Absorbs a UTF-8 string in 8/4/2/1-byte little-endian chunks.
    pub fn writeBytes(*_, data: string) {
        let i: usize = 0;
        // Absorb 8-byte little-endian words
        while (i + 8 <= data.len) {
            _.writeU64(readU64LE(data, i) ?? 0);
            i += 8;
        }
        // Absorb remaining 4-byte chunk
        if (i + 4 <= data.len) {
            _.writeU64((readU32LE(data, i) ?? 0) as u64);
            i += 4;
        }
        // Absorb remaining 2-byte chunk
        if (i + 2 <= data.len) {
            _.writeU64((readU16LE(data, i) ?? 0) as u64);
            i += 2;
        }
        // Absorb final byte
        if (i < data.len) {
            _.writeU64(data[i] as u64);
        }
    }

    /// Returns the finalized 64-bit FxHash value.
    pub fn finish() -> u64 {
        return _.state;
    }
}

impl Default for FxHasher {
    static fn default(): FxHasher {
        return FxHasher.init();
    }
}

impl Hasher for FxHasher {
    pub fn finish(): u64 {
        return _.state;
    }

    pub fn writeSlice(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i + 8 <= bytes.len) {
            const lo: u64 = (bytes[i] as u64)
                | ((bytes[i + 1] as u64) << 8)
                | ((bytes[i + 2] as u64) << 16)
                | ((bytes[i + 3] as u64) << 24);
            const hi: u64 = (bytes[i + 4] as u64)
                | ((bytes[i + 5] as u64) << 8)
                | ((bytes[i + 6] as u64) << 16)
                | ((bytes[i + 7] as u64) << 24);
            _.writeU64(lo | (hi << 32));
            i += 8;
        }
        if (i + 4 <= bytes.len) {
            const w: u64 = (bytes[i] as u64)
                | ((bytes[i + 1] as u64) << 8)
                | ((bytes[i + 2] as u64) << 16)
                | ((bytes[i + 3] as u64) << 24);
            _.writeU64(w);
            i += 4;
        }
        if (i + 2 <= bytes.len) {
            const h: u64 = (bytes[i] as u64) | ((bytes[i + 1] as u64) << 8);
            _.writeU64(h);
            i += 2;
        }
        if (i < bytes.len) {
            _.writeU64(bytes[i] as u64);
        }
    }

    pub fn writeU8(*_, i: u8) {
        _.writeU64(i as u64);
    }

    pub fn writeU16(*_, i: u16) {
        _.writeU64(i as u64);
    }

    pub fn writeU32(*_, i: u32) {
        _.writeU64(i as u64);
    }

    pub fn writeU64(*_, i: u64) {
        _.state = mulWrap64(rotl64By5(_.state) ^ i, FX_HASH_K);
    }

    pub fn writeUsize(*_, i: usize) {
        _.writeU64(i as u64);
    }
}

/// Builder for default `FxHasher` instances.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FxBuildHasher {
    /// Creates a new `FxBuildHasher`.
    pub static fn new() -> FxBuildHasher {
        return FxBuildHasher {};
    }
}

impl Default for FxBuildHasher {
    static fn default(): FxBuildHasher {
        return FxBuildHasher {};
    }
}

impl BuildHasher<FxHasher> for FxBuildHasher {
    pub fn buildHasher(): FxHasher {
        return FxHasher.init();
    }
}

/// Computes the 64-bit FxHash (`rustc-hash`) of `data`.
pub fn fxHash64(data: string) -> u64 {
    let h = FxHasher.init();
    h.writeBytes(data);
    return h.finish();
}

/// Computes the 64-bit FxHash of a raw byte slice.
pub fn fxHash64Bytes(data: []const u8) -> u64 {
    let h = FxHasher.init();
    h.writeSlice(data);
    return h.finish();
}

/// Computes a seeded 64-bit FxHash of a raw byte slice.
pub fn fxHash64WithSeed(seed: u64, data: []const u8) -> u64 {
    let h = FxHasher.withSeed(seed);
    h.writeSlice(data);
    return h.finish();
}

/// Combines a running 64-bit hash `seed` with another 64-bit hash `value` using FxHash mixing.
pub fn hashCombine64(seed: u64, value: u64) -> u64 {
    return mulWrap64(rotl64By5(seed) ^ value, FX_HASH_K);
}

// ============================================================================
// 5. Std Feature Gated Collection Type Helpers (`#[cfg(feature = "std")]`)
// ============================================================================

/// Configuration descriptor for an FNV-backed hash collection (mirrors `FnvHashMap` / `FnvHashSet`
/// builder pairing under `#[cfg(feature = "std")]`).
@cfg(FEATURE_STD)
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct FnvCollectionConfig {
    /// Initial bucket capacity hint.
    pub initial_capacity: usize = 0,
    /// Hasher builder paired with the collection.
    pub hasher_builder: FnvBuildHasher = FnvBuildHasher {},

    /// Creates a default collection configuration with capacity 0.
    pub static fn defaultConfig() -> FnvCollectionConfig {
        return FnvCollectionConfig {
            initial_capacity: 0,
            hasher_builder: FnvBuildHasher.new(),
        };
    }

    /// Creates a collection configuration with an explicit capacity hint and `FnvBuildHasher`.
    pub static fn withCapacity(capacity: usize) -> FnvCollectionConfig {
        return FnvCollectionConfig {
            initial_capacity: capacity,
            hasher_builder: FnvBuildHasher.new(),
        };
    }

    /// Builds a fresh `FnvHasher` from the configured `FnvBuildHasher`.
    pub fn buildHasher() -> FnvHasher {
        return _.hasher_builder.buildHasher();
    }
}
