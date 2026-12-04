// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// SIMD Vector and MoveMask trait abstractions and concrete 128-bit / 256-bit / NEON
// vector implementations, mirrored from `src/vector.rs`.

const FEATURE_SIMD_128: bool = true;
const FEATURE_SIMD_256: bool = true;
const FEATURE_NEON_MASK: bool = true;

/// Native 16-byte SIMD vector (`@Vector(16, u8)` — SSE2 / WASM SIMD128 / NEON).
pub type RawVec16 = @Vector(16, u8);

/// Native 32-byte SIMD vector (`@Vector(32, u8)` — AVX2).
pub type RawVec32 = @Vector(32, u8);

// ============================================================================
// MoveMask Trait (mirrored from `src/vector.rs::MoveMask`)
// ============================================================================

/// A trait that abstracts over a vector-to-scalar operation called "move mask."
///
/// On x86-64, this corresponds to `_mm_movemask_epi8` (SSE2) and
/// `_mm256_movemask_epi8` (AVX2), and on wasm32 to `u8x16_bitmask`. Each bit
/// `i` is set if and only if the corresponding lane `i` matched. On aarch64
/// NEON, 4 bits per lane are used in a `u64` mask (`NeonMoveMask`).
///
/// Mirrors Rust `memchr::vector::MoveMask`.
pub trait MoveMask {
    /// Returns `true` if and only if this mask has a non-zero bit anywhere.
    fn has_non_zero(): bool;

    /// Returns the number of matching lanes (set bits) in this mask.
    fn count_ones(): usize;

    /// Performs a bitwise AND between `self` and `other`.
    fn and(other: Self): Self;

    /// Performs a bitwise OR between `self` and `other`.
    fn or(other: Self): Self;

    /// Returns a mask equivalent to `self` with its least significant 1-bit cleared.
    fn clear_least_significant_bit(): Self;

    /// Returns the lane offset of the first non-zero lane this mask represents.
    fn first_offset(): usize;

    /// Returns the lane offset of the last non-zero lane this mask represents.
    fn last_offset(): usize;
}

// ============================================================================
// Vector Trait (mirrored from `src/vector.rs::Vector`)
// ============================================================================

/// A trait describing low-level SIMD vector operations used by vectorized searchers.
///
/// Mirrors Rust `memchr::vector::Vector`.
pub trait Vector {
    /// Returns the number of bytes (lanes) in this vector.
    fn bytes(): usize;

    /// Returns the alignment mask (`bytes - 1`) for aligned loads.
    fn align_mask(): usize;

    /// Performs lane-wise equality comparison, returning a mask vector where
    /// matching lanes are `0xFF` and non-matching lanes are `0x00`.
    fn cmpeq(other: Self): Self;

    /// Performs lane-wise bitwise AND between two vectors.
    fn and(other: Self): Self;

    /// Performs lane-wise bitwise OR between two vectors.
    fn or(other: Self): Self;

    /// Returns `true` if and only if `movemask()` would have at least one non-zero bit.
    fn movemask_will_have_non_zero(): bool;
}

// ============================================================================
// SensibleMoveMask (x86-64 SSE2/AVX2 and WASM SIMD128)
// ============================================================================

/// A "sensible" movemask where bit `i` of a `u32` represents whether lane `i`
/// matched (used by SSE2, AVX2, and WASM SIMD128).
///
/// Mirrors Rust `memchr::vector::SensibleMoveMask`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct SensibleMoveMask {
    /// Raw 32-bit bitmask (lower 16 bits for 128-bit vectors, all 32 for 256-bit).
    pub bits: u32,

    /// Constructs a new `SensibleMoveMask` from a raw `u32` bitmask.
    pub static fn new(bits: u32): SensibleMoveMask {
        return SensibleMoveMask { bits: bits };
    }

    /// Returns a mask that is all ones except for the least significant `n` bits,
    /// which are cleared to zero.
    ///
    /// Mirrors `SensibleMoveMask::all_zeros_except_least_significant`.
    pub static fn all_zeros_except_least_significant(n: usize): SensibleMoveMask {
        if (n >= 32) {
            return SensibleMoveMask { bits: 0 };
        }
        const shift: u5 = n as u5;
        const low_mask: u32 = ((1 as u32) << shift) - 1;
        return SensibleMoveMask { bits: ~low_mask };
    }

    /// Returns a mask with all 32 bits set (`0xFFFF_FFFF`).
    pub static fn all_ones(): SensibleMoveMask {
        return SensibleMoveMask { bits: ~(0 as u32) };
    }

    /// Returns the raw `u32` mask value normalized for little-endian offset extraction.
    pub fn get_for_offset(): u32 {
        return _.bits;
    }

    /// Returns the raw `u32` bits.
    pub fn raw(): u32 {
        return _.bits;
    }
}

impl MoveMask for SensibleMoveMask {
    fn has_non_zero(): bool {
        return _.bits != 0;
    }

    fn count_ones(): usize {
        return @popCount(_.bits) as usize;
    }

    fn and(other: SensibleMoveMask): SensibleMoveMask {
        return SensibleMoveMask { bits: _.bits & other.bits };
    }

    fn or(other: SensibleMoveMask): SensibleMoveMask {
        return SensibleMoveMask { bits: _.bits | other.bits };
    }

    fn clear_least_significant_bit(): SensibleMoveMask {
        if (_.bits == 0) {
            return SensibleMoveMask { bits: 0 };
        }
        return SensibleMoveMask { bits: _.bits & (_.bits - 1) };
    }

    fn first_offset(): usize {
        return @ctz(_.get_for_offset()) as usize;
    }

    fn last_offset(): usize {
        return 32 - (@clz(_.get_for_offset()) as usize) - 1;
    }
}

// ============================================================================
// NeonMoveMask (AArch64 NEON 4-bit-per-lane mask)
// ============================================================================

/// A 64-bit movemask representation for AArch64 NEON where every 4-bit nibble
/// corresponds to one of the 16 lanes (with bit 3 of each nibble set on match,
/// i.e., masked with `0x8888_8888_8888_8888`).
///
/// Mirrors Rust `memchr::vector::aarch64neon::NeonMoveMask`.
@cfg(FEATURE_NEON_MASK)
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct NeonMoveMask {
    /// Raw 64-bit nibble-spaced bitmask.
    pub bits: u64,

    /// Bitmask selecting bit 3 of every 4-bit nibble across 64 bits.
    pub const NIBBLE_MSB_MASK: u64 = 0x8888888888888888;

    /// Constructs a new `NeonMoveMask` from a raw `u64` nibble mask.
    pub static fn new(bits: u64): NeonMoveMask {
        return NeonMoveMask { bits: bits };
    }

    /// Returns a NEON mask with all lanes set except the least significant `n` lanes.
    ///
    /// Mirrors `NeonMoveMask::all_zeros_except_least_significant`.
    pub static fn all_zeros_except_least_significant(n: usize): NeonMoveMask {
        if (n >= 16) {
            return NeonMoveMask { bits: 0 };
        }
        const bit_pos: u6 = (n << 2) as u6;
        const low_mask: u64 = ((1 as u64) << bit_pos) - 1;
        return NeonMoveMask { bits: ~low_mask };
    }

    /// Returns a NEON mask with all 16 lane nibbles enabled.
    pub static fn all_ones(): NeonMoveMask {
        return NeonMoveMask { bits: ~(0 as u64) };
    }

    /// Returns the raw `u64` mask value.
    pub fn get_for_offset(): u64 {
        return _.bits;
    }

    /// Converts a 16-bit sensible bitmask into a 64-bit NEON nibble mask.
    pub static fn from_sensible_16(mask16: u16): NeonMoveMask {
        let out: u64 = 0;
        let lane: usize = 0;
        while (lane < 16) : (lane += 1) {
            const bit_shift: u4 = lane as u4;
            if (((mask16 >> bit_shift) & 1) != 0) {
                const nib_shift: u6 = ((lane << 2) + 3) as u6;
                out |= (1 as u64) << nib_shift;
            }
        }
        return NeonMoveMask { bits: out };
    }
}

@cfg(FEATURE_NEON_MASK)
impl MoveMask for NeonMoveMask {
    fn has_non_zero(): bool {
        return _.bits != 0;
    }

    fn count_ones(): usize {
        return @popCount(_.bits) as usize;
    }

    fn and(other: NeonMoveMask): NeonMoveMask {
        return NeonMoveMask { bits: _.bits & other.bits };
    }

    fn or(other: NeonMoveMask): NeonMoveMask {
        return NeonMoveMask { bits: _.bits | other.bits };
    }

    fn clear_least_significant_bit(): NeonMoveMask {
        if (_.bits == 0) {
            return NeonMoveMask { bits: 0 };
        }
        return NeonMoveMask { bits: _.bits & (_.bits - 1) };
    }

    fn first_offset(): usize {
        return ((@ctz(_.get_for_offset()) as usize) >> 2);
    }

    fn last_offset(): usize {
        return 16 - ((@clz(_.get_for_offset()) as usize) >> 2) - 1;
    }
}

// ============================================================================
// Low-Level Vector Helpers (load, splat, cmpeq, movemask)
// ============================================================================

/// Loads 16 bytes from `haystack[offset .. offset + 16]` into a `RawVec16`.
pub fn load_vec16(haystack: []const u8, offset: usize): RawVec16 {
    return haystack[offset .. offset + 16][0..16].*;
}

/// Loads 32 bytes from `haystack[offset .. offset + 32]` into a `RawVec32`.
pub fn load_vec32(haystack: []const u8, offset: usize): RawVec32 {
    return haystack[offset .. offset + 32][0..32].*;
}

/// Converts a 16-byte mask vector (where matching lanes are non-zero) to a `SensibleMoveMask`.
pub fn vec16_movemask(v: RawVec16): SensibleMoveMask {
    const zero: RawVec16 = @splat(0);
    const m16: u16 = @bitCast(v != zero);
    return SensibleMoveMask { bits: m16 as u32 };
}

/// Converts a 32-byte mask vector (where matching lanes are non-zero) to a `SensibleMoveMask`.
pub fn vec32_movemask(v: RawVec32): SensibleMoveMask {
    const zero: RawVec32 = @splat(0);
    const m32: u32 = @bitCast(v != zero);
    return SensibleMoveMask { bits: m32 };
}

/// Converts a 16-lane equality comparison into a `RawVec16` mask (`0xFF` on match, `0x00` otherwise).
pub fn vec16_cmpeq(a: RawVec16, b: RawVec16): RawVec16 {
    const ones: RawVec16 = @splat(0xFF);
    const zeros: RawVec16 = @splat(0x00);
    return @select(u8, a == b, ones, zeros);
}

/// Converts a 32-lane equality comparison into a `RawVec32` mask (`0xFF` on match, `0x00` otherwise).
pub fn vec32_cmpeq(a: RawVec32, b: RawVec32): RawVec32 {
    const ones: RawVec32 = @splat(0xFF);
    const zeros: RawVec32 = @splat(0x00);
    return @select(u8, a == b, ones, zeros);
}

// ============================================================================
// Simd128Vec (16-byte vector — SSE2 / WASM SIMD128)
// ============================================================================

/// 128-bit (16-byte) SIMD vector wrapper implementing `Vector` with `SensibleMoveMask`.
///
/// Mirrors Rust `memchr::vector::x86sse2` (`__m128i`) and `wasm_simd128` (`v128`).
@cfg(FEATURE_SIMD_128)
@[Copy, Clone, Debug]
pub struct Simd128Vec {
    /// Underlying 16-lane hardware SIMD vector.
    pub v: RawVec16,

    /// Vector width in bytes (16).
    pub const BYTES: usize = 16;
    /// Alignment bitmask (`BYTES - 1 = 15`).
    pub const ALIGN: usize = 15;

    /// Repeats `byte` across all 16 lanes.
    pub static fn splat(byte: u8): Simd128Vec {
        return Simd128Vec { v: @splat(byte) };
    }

    /// Loads 16 bytes from `haystack` starting at `offset` (aligned or unaligned).
    pub static fn load_aligned(haystack: []const u8, offset: usize): Simd128Vec {
        return Simd128Vec { v: load_vec16(haystack, offset) };
    }

    /// Loads 16 bytes from `haystack` starting at `offset` without alignment requirement.
    pub static fn load_unaligned(haystack: []const u8, offset: usize): Simd128Vec {
        return Simd128Vec { v: load_vec16(haystack, offset) };
    }

    /// Extracts a `SensibleMoveMask` from this 16-byte mask vector.
    pub fn movemask(): SensibleMoveMask {
        return vec16_movemask(_.v);
    }
}

@cfg(FEATURE_SIMD_128)
impl Vector for Simd128Vec {
    fn bytes(): usize {
        return Simd128Vec.BYTES;
    }

    fn align_mask(): usize {
        return Simd128Vec.ALIGN;
    }

    fn cmpeq(other: Simd128Vec): Simd128Vec {
        return Simd128Vec { v: vec16_cmpeq(_.v, other.v) };
    }

    fn and(other: Simd128Vec): Simd128Vec {
        return Simd128Vec { v: _.v & other.v };
    }

    fn or(other: Simd128Vec): Simd128Vec {
        return Simd128Vec { v: _.v | other.v };
    }

    fn movemask_will_have_non_zero(): bool {
        return @reduce(.Or, _.v) != 0;
    }
}

// ============================================================================
// Simd256Vec (32-byte vector — AVX2)
// ============================================================================

/// 256-bit (32-byte) SIMD vector wrapper implementing `Vector` with `SensibleMoveMask`.
///
/// Mirrors Rust `memchr::vector::x86avx2` (`__m256i`).
@cfg(FEATURE_SIMD_256)
@[Copy, Clone, Debug]
pub struct Simd256Vec {
    /// Underlying 32-lane hardware SIMD vector.
    pub v: RawVec32,

    /// Vector width in bytes (32).
    pub const BYTES: usize = 32;
    /// Alignment bitmask (`BYTES - 1 = 31`).
    pub const ALIGN: usize = 31;

    /// Repeats `byte` across all 32 lanes.
    pub static fn splat(byte: u8): Simd256Vec {
        return Simd256Vec { v: @splat(byte) };
    }

    /// Loads 32 bytes from `haystack` starting at `offset` (aligned or unaligned).
    pub static fn load_aligned(haystack: []const u8, offset: usize): Simd256Vec {
        return Simd256Vec { v: load_vec32(haystack, offset) };
    }

    /// Loads 32 bytes from `haystack` starting at `offset` without alignment requirement.
    pub static fn load_unaligned(haystack: []const u8, offset: usize): Simd256Vec {
        return Simd256Vec { v: load_vec32(haystack, offset) };
    }

    /// Extracts a `SensibleMoveMask` from this 32-byte mask vector.
    pub fn movemask(): SensibleMoveMask {
        return vec32_movemask(_.v);
    }
}

@cfg(FEATURE_SIMD_256)
impl Vector for Simd256Vec {
    fn bytes(): usize {
        return Simd256Vec.BYTES;
    }

    fn align_mask(): usize {
        return Simd256Vec.ALIGN;
    }

    fn cmpeq(other: Simd256Vec): Simd256Vec {
        return Simd256Vec { v: vec32_cmpeq(_.v, other.v) };
    }

    fn and(other: Simd256Vec): Simd256Vec {
        return Simd256Vec { v: _.v & other.v };
    }

    fn or(other: Simd256Vec): Simd256Vec {
        return Simd256Vec { v: _.v | other.v };
    }

    fn movemask_will_have_non_zero(): bool {
        return @reduce(.Or, _.v) != 0;
    }
}

// ============================================================================
// Neon128Vec (16-byte vector — AArch64 NEON with NeonMoveMask)
// ============================================================================

/// 128-bit (16-byte) AArch64 NEON vector wrapper implementing `Vector` with `NeonMoveMask`.
///
/// Mirrors Rust `memchr::vector::aarch64neon` (`uint8x16_t`).
@cfg(FEATURE_NEON_MASK)
@[Copy, Clone, Debug]
pub struct Neon128Vec {
    /// Underlying 16-lane hardware SIMD vector.
    pub v: RawVec16,

    /// Vector width in bytes (16).
    pub const BYTES: usize = 16;
    /// Alignment bitmask (`BYTES - 1 = 15`).
    pub const ALIGN: usize = 15;

    /// Repeats `byte` across all 16 lanes (`vdupq_n_u8`).
    pub static fn splat(byte: u8): Neon128Vec {
        return Neon128Vec { v: @splat(byte) };
    }

    /// Loads 16 bytes from `haystack` starting at `offset` (`vld1q_u8`).
    pub static fn load_aligned(haystack: []const u8, offset: usize): Neon128Vec {
        return Neon128Vec { v: load_vec16(haystack, offset) };
    }

    /// Loads 16 bytes from `haystack` starting at `offset` (`vld1q_u8`).
    pub static fn load_unaligned(haystack: []const u8, offset: usize): Neon128Vec {
        return Neon128Vec { v: load_vec16(haystack, offset) };
    }

    /// Extracts a 64-bit `NeonMoveMask` (4-bit nibble per lane) from this vector.
    pub fn movemask(): NeonMoveMask {
        const zero: RawVec16 = @splat(0);
        const m16: u16 = @bitCast(_.v != zero);
        return NeonMoveMask.from_sensible_16(m16);
    }
}

@cfg(FEATURE_NEON_MASK)
impl Vector for Neon128Vec {
    fn bytes(): usize {
        return Neon128Vec.BYTES;
    }

    fn align_mask(): usize {
        return Neon128Vec.ALIGN;
    }

    fn cmpeq(other: Neon128Vec): Neon128Vec {
        return Neon128Vec { v: vec16_cmpeq(_.v, other.v) };
    }

    fn and(other: Neon128Vec): Neon128Vec {
        return Neon128Vec { v: _.v & other.v };
    }

    fn or(other: Neon128Vec): Neon128Vec {
        return Neon128Vec { v: _.v | other.v };
    }

    fn movemask_will_have_non_zero(): bool {
        return @reduce(.Or, _.v) != 0;
    }
}
