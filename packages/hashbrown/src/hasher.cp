// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Hasher, BuildHasher, DefaultHashBuilder (AHash-compatible fast folded-multiply
// hasher + FNV-1a bridge), and typed hash helpers migrated from hashbrown 0.14.5
// (`src/map.rs`).

import { fnv1a64 } from "../../@sindresorhus/fnv1a/src/index.cp";

/// Compile-time feature flag: enables default AHash-style `DefaultHashBuilder`.
pub const FEATURE_AHASH: bool = true;

// ============================================================================
// Hasher & BuildHasher Traits
// ============================================================================

/// A trait for hashing an arbitrary stream of bytes, mirroring `core::hash::Hasher`.
pub trait Hasher {
    /// Returns the finalized 64-bit hash value for the values written so far.
    fn finish(): u64;

    /// Writes a slice of bytes into this hasher.
    fn write(*_, bytes: []u8);

    /// Writes a single `u64` into this hasher.
    fn writeU64(*_, value: u64);
}

/// A trait for creating instances of `AHasher`, mirroring `core::hash::BuildHasher`.
pub trait BuildHasher {
    /// Creates a new `AHasher` initialized with this builder's seed state.
    fn buildHasher(): AHasher;

    /// Convenience helper to hash a `u64` key in one call.
    fn hashU64(key: u64): u64;

    /// Convenience helper to hash a byte slice in one call.
    fn hashBytes(bytes: []u8): u64;
}

// ============================================================================
// Folded Multiply Mixing (AHash-style fast 64-bit mixing)
// ============================================================================

/// AHash-style golden ratio / Murmur mixing constant 1.
pub const AHASH_MULTIPLE: u64 = 6364136223846793005;
/// AHash-style golden ratio / Murmur mixing constant 2.
pub const AHASH_PI_0: u64 = 0x243F_6A88_85A3_08D3;
/// AHash-style pi mixing constant 3.
pub const AHASH_PI_1: u64 = 0x1319_8A2E_0370_7344;
/// AHash-style pi mixing constant 4.
pub const AHASH_PI_2: u64 = 0xA409_3822_299F_31D0;
/// AHash-style pi mixing constant 5.
pub const AHASH_PI_3: u64 = 0x082E_FA98_EC4E_6C89;

/// Performs a 64x64 -> 128-bit folded multiply (`(lo ^ hi)`), matching the core
/// mixing primitive of `ahash::fallback_hash::folded_multiply`.
pub fn foldedMultiply(s: u64, by: u64): u64 {
    let a = s as u128;
    let b = by as u128;
    let prod = a *% b;
    let lo = (prod & 0xFFFF_FFFF_FFFF_FFFF) as u64;
    let hi = ((prod >> 64) & 0xFFFF_FFFF_FFFF_FFFF) as u64;
    return lo ^ hi;
}

/// Rotates a 64-bit unsigned integer left by `k` bits (`k` in `0..64`).
pub fn rotateLeftU64(x: u64, k: u64): u64 {
    let shift = k & 63;
    if (shift == 0) {
        return x;
    }
    return (x << shift) | (x >> (64 - shift));
}

// ============================================================================
// AHasher (Default Hasher)
// ============================================================================

/// Fast non-cryptographic 64-bit hasher modeled after `ahash::AHasher`,
/// used as the default hasher for `HashMap` and `HashSet`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AHasher {
    /// Primary mixing accumulator.
    pub buffer: u64,
    /// Secondary key-derived pad.
    pub pad: u64,
    /// Extra mixing lane for wide/byte inputs.
    pub extra_keys_0: u64,
    /// Extra mixing lane 2.
    pub extra_keys_1: u64,

    /// Creates a new `AHasher` with default fixed keys.
    pub static fn new(): AHasher {
        return AHasher {
            buffer: AHASH_PI_0,
            pad: AHASH_PI_1,
            extra_keys_0: AHASH_PI_2,
            extra_keys_1: AHASH_PI_3,
        };
    }

    /// Creates a new `AHasher` seeded with custom 256-bit keys.
    pub static fn withKeys(k0: u64, k1: u64, k2: u64, k3: u64): AHasher {
        return AHasher {
            buffer: k0 ^ AHASH_PI_0,
            pad: k1 ^ AHASH_PI_1,
            extra_keys_0: k2 ^ AHASH_PI_2,
            extra_keys_1: k3 ^ AHASH_PI_3,
        };
    }

    /// Updates internal state with a 64-bit word.
    pub fn update(*_, new_data: u64) {
        _.buffer = foldedMultiply(new_data ^ _.buffer, AHASH_MULTIPLE);
    }

    /// Updates internal state with a 128-bit pair of words.
    pub fn largeUpdate(*_, lo: u64, hi: u64) {
        let combined = foldedMultiply(lo ^ _.extra_keys_0, hi ^ _.extra_keys_1);
        _.buffer = rotateLeftU64((_.buffer +% _.pad) ^ combined, 23);
    }

    /// Writes a `u8` into the hasher.
    pub fn writeU8(*_, value: u8) {
        _.update(value as u64);
    }

    /// Writes a `u16` into the hasher.
    pub fn writeU16(*_, value: u16) {
        _.update(value as u64);
    }

    /// Writes a `u32` into the hasher.
    pub fn writeU32(*_, value: u32) {
        _.update(value as u64);
    }

    /// Writes a `u64` into the hasher.
    pub fn writeU64(*_, value: u64) {
        _.update(value);
    }

    /// Writes a `usize` into the hasher.
    pub fn writeUsize(*_, value: usize) {
        _.update(value as u64);
    }

    /// Writes an `i64` into the hasher.
    pub fn writeI64(*_, value: i64) {
        _.update(value as u64);
    }

    /// Writes an `i32` into the hasher.
    pub fn writeI32(*_, value: i32) {
        _.update(value as u64);
    }

    /// Writes an arbitrary byte slice into the hasher.
    pub fn write(*_, bytes: []u8) {
        let len = bytes.len;
        _.buffer = (_.buffer +% (len as u64)) *% AHASH_MULTIPLE;
        let i: usize = 0;
        while (i + 8 <= len) {
            let word: u64 = (bytes[i] as u64)
                | ((bytes[i + 1] as u64) << 8)
                | ((bytes[i + 2] as u64) << 16)
                | ((bytes[i + 3] as u64) << 24)
                | ((bytes[i + 4] as u64) << 32)
                | ((bytes[i + 5] as u64) << 40)
                | ((bytes[i + 6] as u64) << 48)
                | ((bytes[i + 7] as u64) << 56);
            _.update(word);
            i = i + 8;
        }
        if (i < len) {
            let tail: u64 = 0;
            let shift: u64 = 0;
            while (i < len) {
                tail = tail | ((bytes[i] as u64) << shift);
                shift = shift + 8;
                i = i + 1;
            }
            _.update(tail);
        }
    }

    /// Finalizes and returns the 64-bit hash value.
    pub fn finish(): u64 {
        let rot = _.buffer & 63;
        return rotateLeftU64(foldedMultiply(_.buffer, _.pad), rot);
    }
}

impl Hasher for AHasher {
    fn finish(): u64 {
        let rot = _.buffer & 63;
        return rotateLeftU64(foldedMultiply(_.buffer, _.pad), rot);
    }

    fn write(*_, bytes: []u8) {
        let len = bytes.len;
        _.buffer = (_.buffer +% (len as u64)) *% AHASH_MULTIPLE;
        let i: usize = 0;
        while (i < len) {
            _.buffer = foldedMultiply((bytes[i] as u64) ^ _.buffer, AHASH_MULTIPLE);
            i = i + 1;
        }
    }

    fn writeU64(*_, value: u64) {
        _.buffer = foldedMultiply(value ^ _.buffer, AHASH_MULTIPLE);
    }
}

// ============================================================================
// DefaultHashBuilder & RandomState (src/map.rs:15)
// ============================================================================

/// Default hash builder for `HashMap` and `HashSet`, mirroring
/// `hashbrown::hash_map::DefaultHashBuilder`.
@cfg(FEATURE_AHASH)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DefaultHashBuilder {
    /// Seed key 0.
    pub k0: u64,
    /// Seed key 1.
    pub k1: u64,
    /// Seed key 2.
    pub k2: u64,
    /// Seed key 3.
    pub k3: u64,

    /// Creates a new `DefaultHashBuilder` with deterministic default seeds.
    pub static fn new(): DefaultHashBuilder {
        return DefaultHashBuilder {
            k0: AHASH_PI_0,
            k1: AHASH_PI_1,
            k2: AHASH_PI_2,
            k3: AHASH_PI_3,
        };
    }

    /// Returns the default `DefaultHashBuilder`.
    pub static fn default(): DefaultHashBuilder {
        return DefaultHashBuilder.new();
    }

    /// Creates a `DefaultHashBuilder` with explicit custom seeds.
    pub static fn withSeeds(k0: u64, k1: u64, k2: u64, k3: u64): DefaultHashBuilder {
        return DefaultHashBuilder { k0: k0, k1: k1, k2: k2, k3: k3 };
    }

    /// Constructs a fresh `AHasher` seeded from this builder.
    pub fn buildHasher(): AHasher {
        return AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
    }

    /// Hashes a `u64` key using this builder.
    pub fn hashU64(key: u64): u64 {
        let h = _.buildHasher();
        h.writeU64(key);
        return h.finish();
    }

    /// Hashes an `i64` key using this builder.
    pub fn hashI64(key: i64): u64 {
        let h = _.buildHasher();
        h.writeI64(key);
        return h.finish();
    }

    /// Hashes a `usize` key using this builder.
    pub fn hashUsize(key: usize): u64 {
        let h = _.buildHasher();
        h.writeUsize(key);
        return h.finish();
    }

    /// Hashes a `u32` key using this builder.
    pub fn hashU32(key: u32): u64 {
        let h = _.buildHasher();
        h.writeU32(key);
        return h.finish();
    }

    /// Hashes an `i32` key using this builder.
    pub fn hashI32(key: i32): u64 {
        let h = _.buildHasher();
        h.writeI32(key);
        return h.finish();
    }

    /// Hashes a byte slice using this builder.
    pub fn hashBytes(bytes: []u8): u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a string using this builder.
    pub fn hashStr(s: string): u64 {
        return _.hashBytes(s);
    }
}

impl BuildHasher for DefaultHashBuilder {
    fn buildHasher(): AHasher {
        return AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
    }

    fn hashU64(key: u64): u64 {
        let h = AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
        h.writeU64(key);
        return h.finish();
    }

    fn hashBytes(bytes: []u8): u64 {
        let h = AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
        h.write(bytes);
        return h.finish();
    }
}

/// FNV-1a 64-bit hash helper bridging `@sindresorhus/fnv1a` for backward-compatible
/// `HashMapU64` / `HashSetU64` and deterministic hashing.
pub fn makeHashFnvU64(key: u64): u64 {
    let bytes: [8]u8 = undefined;
    bytes[0] = (key & 0xFF) as u8;
    bytes[1] = ((key >> 8) & 0xFF) as u8;
    bytes[2] = ((key >> 16) & 0xFF) as u8;
    bytes[3] = ((key >> 24) & 0xFF) as u8;
    bytes[4] = ((key >> 32) & 0xFF) as u8;
    bytes[5] = ((key >> 40) & 0xFF) as u8;
    bytes[6] = ((key >> 48) & 0xFF) as u8;
    bytes[7] = ((key >> 56) & 0xFF) as u8;
    return fnv1a64(bytes[0..8]);
}

/// Hashes a `u64` with `DefaultHashBuilder`, mirroring `hashbrown::map::make_hash`.
pub fn makeHashU64(builder: DefaultHashBuilder, key: u64): u64 {
    return builder.hashU64(key);
}

/// Hashes an `i64` with `DefaultHashBuilder`.
pub fn makeHashI64(builder: DefaultHashBuilder, key: i64): u64 {
    return builder.hashI64(key);
}

/// Hashes a `usize` with `DefaultHashBuilder`.
pub fn makeHashUsize(builder: DefaultHashBuilder, key: usize): u64 {
    return builder.hashUsize(key);
}

/// Hashes a byte slice with `DefaultHashBuilder`.
pub fn makeHashBytes(builder: DefaultHashBuilder, bytes: []u8): u64 {
    return builder.hashBytes(bytes);
}

/// Hashes a string with `DefaultHashBuilder`.
pub fn makeHashStr(builder: DefaultHashBuilder, s: string): u64 {
    return builder.hashStr(s);
}

/// Combines two 64-bit hashes into a single well-distributed 64-bit hash.
pub fn hashCombine(h1_val: u64, h2_val: u64): u64 {
    return foldedMultiply(h1_val ^ AHASH_PI_0, h2_val ^ AHASH_PI_1);
}

// ============================================================================
// RandomState, FixedState & FnvHasher / FnvBuildHasher
// ============================================================================

/// Seeded `RandomState` hash builder mirroring `ahash::RandomState`,
/// allowing callers to construct deterministic or entropy-seeded `DefaultHashBuilder`s.
@cfg(FEATURE_AHASH)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RandomState {
    /// Seed key 0.
    pub k0: u64,
    /// Seed key 1.
    pub k1: u64,
    /// Seed key 2.
    pub k2: u64,
    /// Seed key 3.
    pub k3: u64,

    /// Creates a `RandomState` with default fixed mixing constants.
    pub static fn new(): RandomState {
        return RandomState {
            k0: AHASH_PI_0,
            k1: AHASH_PI_1,
            k2: AHASH_PI_2,
            k3: AHASH_PI_3,
        };
    }

    /// Creates a `RandomState` from explicit 256-bit seed material (`RandomState::with_seeds`).
    pub static fn withSeeds(k0: u64, k1: u64, k2: u64, k3: u64): RandomState {
        return RandomState {
            k0: foldedMultiply(k0 ^ AHASH_PI_0, AHASH_MULTIPLE),
            k1: foldedMultiply(k1 ^ AHASH_PI_1, AHASH_MULTIPLE),
            k2: foldedMultiply(k2 ^ AHASH_PI_2, AHASH_MULTIPLE),
            k3: foldedMultiply(k3 ^ AHASH_PI_3, AHASH_MULTIPLE),
        };
    }

    /// Creates a `RandomState` derived from a single 64-bit seed (`RandomState::with_seed`).
    pub static fn withSeed(seed: u64): RandomState {
        let s0 = foldedMultiply(seed ^ AHASH_PI_0, AHASH_MULTIPLE);
        let s1 = foldedMultiply(s0 ^ AHASH_PI_1, AHASH_MULTIPLE);
        let s2 = foldedMultiply(s1 ^ AHASH_PI_2, AHASH_MULTIPLE);
        let s3 = foldedMultiply(s2 ^ AHASH_PI_3, AHASH_MULTIPLE);
        return RandomState { k0: s0, k1: s1, k2: s2, k3: s3 };
    }

    /// Converts this `RandomState` into a `DefaultHashBuilder`.
    pub fn intoBuilder(): DefaultHashBuilder {
        return DefaultHashBuilder.withSeeds(_.k0, _.k1, _.k2, _.k3);
    }

    /// Builds a fresh `AHasher` seeded from this `RandomState`.
    pub fn buildHasher(): AHasher {
        return AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
    }

    /// Hashes a `u64` value in one shot (`RandomState::hash_one`).
    pub fn hashOneU64(value: u64): u64 {
        let h = _.buildHasher();
        h.writeU64(value);
        return h.finish();
    }

    /// Hashes an `i64` value in one shot.
    pub fn hashOneI64(value: i64): u64 {
        let h = _.buildHasher();
        h.writeI64(value);
        return h.finish();
    }

    /// Hashes a byte slice in one shot.
    pub fn hashOneBytes(bytes: []u8): u64 {
        let h = _.buildHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a string in one shot.
    pub fn hashOneStr(s: string): u64 {
        return _.hashOneBytes(s);
    }
}

impl BuildHasher for RandomState {
    fn buildHasher(): AHasher {
        return AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
    }

    fn hashU64(key: u64): u64 {
        let h = AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
        h.writeU64(key);
        return h.finish();
    }

    fn hashBytes(bytes: []u8): u64 {
        let h = AHasher.withKeys(_.k0, _.k1, _.k2, _.k3);
        h.write(bytes);
        return h.finish();
    }
}

/// FNV-1a 64-bit offset basis (`0xcbf29ce484222325`).
pub const FNV1A_OFFSET_BASIS: u64 = 0xCBF2_9CE4_8422_2325;

/// FNV-1a 64-bit prime (`0x00000100000001B3`).
pub const FNV1A_PRIME: u64 = 0x0000_0100_0000_01B3;

/// Deterministic 64-bit FNV-1a `Hasher` implementation for reproducible table layouts.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FnvHasher {
    /// Current 64-bit FNV-1a accumulator.
    pub state: u64,

    /// Creates a new `FnvHasher` initialized with `FNV1A_OFFSET_BASIS`.
    pub static fn new(): FnvHasher {
        return FnvHasher { state: FNV1A_OFFSET_BASIS };
    }

    /// Creates a new `FnvHasher` initialized with a custom seed.
    pub static fn withKey(seed: u64): FnvHasher {
        return FnvHasher { state: seed };
    }

    /// Feeds a single byte into the FNV-1a accumulator.
    pub fn writeU8(*_, byte: u8) {
        _.state = (_.state ^ (byte as u64)) *% FNV1A_PRIME;
    }

    /// Feeds a slice of bytes into the FNV-1a accumulator.
    pub fn write(*_, bytes: []u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.state = (_.state ^ (bytes[i] as u64)) *% FNV1A_PRIME;
            i = i + 1;
        }
    }

    /// Feeds a `u64` in little-endian byte order into the FNV-1a accumulator.
    pub fn writeU64(*_, value: u64) {
        let shift: u64 = 0;
        while (shift < 64) {
            let b = ((value >> shift) & 0xFF) as u8;
            _.state = (_.state ^ (b as u64)) *% FNV1A_PRIME;
            shift = shift + 8;
        }
    }

    /// Feeds a `u32` in little-endian byte order.
    pub fn writeU32(*_, value: u32) {
        let shift: u32 = 0;
        while (shift < 32) {
            let b = ((value >> shift) & 0xFF) as u8;
            _.state = (_.state ^ (b as u64)) *% FNV1A_PRIME;
            shift = shift + 8;
        }
    }

    /// Finalizes and returns the 64-bit FNV-1a hash value.
    pub fn finish(): u64 {
        return _.state;
    }
}

impl Hasher for FnvHasher {
    fn finish(): u64 {
        return _.state;
    }

    fn write(*_, bytes: []u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.state = (_.state ^ (bytes[i] as u64)) *% FNV1A_PRIME;
            i = i + 1;
        }
    }

    fn writeU64(*_, value: u64) {
        let shift: u64 = 0;
        while (shift < 64) {
            let b = ((value >> shift) & 0xFF) as u8;
            _.state = (_.state ^ (b as u64)) *% FNV1A_PRIME;
            shift = shift + 8;
        }
    }
}

/// Hashes a `u32` with `DefaultHashBuilder`.
pub fn makeHashU32(builder: DefaultHashBuilder, key: u32): u64 {
    return builder.hashU32(key);
}

/// Hashes an `i32` with `DefaultHashBuilder`.
pub fn makeHashI32(builder: DefaultHashBuilder, key: i32): u64 {
    return builder.hashI32(key);
}

/// Hashes a `u16` with `DefaultHashBuilder`.
pub fn makeHashU16(builder: DefaultHashBuilder, key: u16): u64 {
    let h = builder.buildHasher();
    h.writeU16(key);
    return h.finish();
}

/// Hashes a `u8` with `DefaultHashBuilder`.
pub fn makeHashU8(builder: DefaultHashBuilder, key: u8): u64 {
    let h = builder.buildHasher();
    h.writeU8(key);
    return h.finish();
}

/// Hashes a slice of `u64` values with `DefaultHashBuilder`.
pub fn hashSliceU64(builder: DefaultHashBuilder, values: []u64): u64 {
    let h = builder.buildHasher();
    h.writeUsize(values.len);
    let i: usize = 0;
    while (i < values.len) {
        h.writeU64(values[i]);
        i = i + 1;
    }
    return h.finish();
}

/// Hashes a slice of `usize` values with `DefaultHashBuilder`.
pub fn hashSliceUsize(builder: DefaultHashBuilder, values: []usize): u64 {
    let h = builder.buildHasher();
    h.writeUsize(values.len);
    let i: usize = 0;
    while (i < values.len) {
        h.writeUsize(values[i]);
        i = i + 1;
    }
    return h.finish();
}

/// Hashes a slice of strings with `DefaultHashBuilder`.
pub fn hashSliceStr(builder: DefaultHashBuilder, values: []string): u64 {
    let h = builder.buildHasher();
    h.writeUsize(values.len);
    let i: usize = 0;
    while (i < values.len) {
        h.write(values[i]);
        i = i + 1;
    }
    return h.finish();
}

/// Deterministic FNV-1a `BuildHasher` factory (`FnvBuildHasher`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FnvBuildHasher {
    /// Initial FNV-1a seed (default `FNV1A_OFFSET_BASIS`).
    pub seed: u64,

    /// Creates a new `FnvBuildHasher` with standard FNV-1a offset basis.
    pub static fn new(): FnvBuildHasher {
        return FnvBuildHasher { seed: FNV1A_OFFSET_BASIS };
    }

    /// Creates a new `FnvBuildHasher` with a custom 64-bit seed.
    pub static fn withSeed(seed: u64): FnvBuildHasher {
        return FnvBuildHasher { seed: seed };
    }

    /// Constructs a fresh `FnvHasher`.
    pub fn buildFnvHasher(): FnvHasher {
        return FnvHasher.withKey(_.seed);
    }

    /// Hashes a `u64` key using FNV-1a.
    pub fn hashU64(key: u64): u64 {
        let h = _.buildFnvHasher();
        h.writeU64(key);
        return h.finish();
    }

    /// Hashes a byte slice using FNV-1a.
    pub fn hashBytes(bytes: []u8): u64 {
        let h = _.buildFnvHasher();
        h.write(bytes);
        return h.finish();
    }

    /// Hashes a string using FNV-1a.
    pub fn hashStr(s: string): u64 {
        return _.hashBytes(s);
    }
}

impl BuildHasher for FnvBuildHasher {
    fn buildHasher(): AHasher {
        return AHasher.withKeys(_.seed, AHASH_PI_1, AHASH_PI_2, AHASH_PI_3);
    }

    fn hashU64(key: u64): u64 {
        let h = FnvHasher.withKey(_.seed);
        h.writeU64(key);
        return h.finish();
    }

    fn hashBytes(bytes: []u8): u64 {
        let h = FnvHasher.withKey(_.seed);
        h.write(bytes);
        return h.finish();
    }
}

/// Fixed-seed `DefaultHashBuilder` wrapper (`FixedState`) for deterministic
/// cross-process table ordering.
@cfg(FEATURE_AHASH)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FixedState {
    /// Underlying fixed `DefaultHashBuilder`.
    pub builder: DefaultHashBuilder,

    /// Creates a `FixedState` with default compile-time constants.
    pub static fn new(): FixedState {
        return FixedState { builder: DefaultHashBuilder.new() };
    }

    /// Creates a `FixedState` from a single deterministic 64-bit seed.
    pub static fn withSeed(seed: u64): FixedState {
        return FixedState { builder: RandomState.withSeed(seed).intoBuilder() };
    }

    /// Hashes a `u64` deterministically.
    pub fn hashU64(key: u64): u64 {
        return _.builder.hashU64(key);
    }

    /// Hashes a string deterministically.
    pub fn hashStr(s: string): u64 {
        return _.builder.hashStr(s);
    }
}
