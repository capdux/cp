// Source: crates.io/adler2 (https://github.com/oyvindln/adler2)
/// Adler-32 checksum implementation (1:1 port of Rust `adler2` v2.0.1).
///
/// This implementation features:
///
/// - Permissively licensed clean-room implementation.
/// - Zero heap allocations and zero runtime dependencies.
/// - Deferred modulo arithmetic (`NMAX = 5552`) with both 16-byte SIMD vectorization
///   and `k = 4` pipeline-parallel `U32X4` unrolling (`CHUNK_SIZE = 5552 * 4`).
/// - Streaming updates, rolling window updates, checksum combination, and `BufRead` support.
/// - `#![no_std]` compatible core with `@cfg(FEATURE_STD)` gating for buffered readers.

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Largest prime smaller than 2^16 (`65521`), used as the Adler-32 modulus (RFC 1950).
pub const ADLER32_MOD: u32 = 65521;

/// Maximum number of bytes that can be accumulated in 32-bit `s1`/`s2` before a `% 65521`
/// reduction is required to prevent `u32` overflow:
///
/// `2^32 - 65521 = n * 65520 + n * (n + 1) / 2 * 255` => `n = 5552.18...`, so `NMAX = 5552`.
pub const ADLER32_NMAX: usize = 5552;

/// Chunk size for the `k = 4` parallel `U32X4` accumulation loop (`5552 * 4 = 22208` bytes).
pub const ADLER32_CHUNK_SIZE: usize = 5552 * 4;

const NMAX: usize = 5552;
type AdlVec16U8 = @Vector(16, u8);
type AdlVec16U32 = @Vector(16, u32);

// ============================================================================
// Core Traits (mirroring `core::default::Default`, `core::hash::Hasher`,
// `core::ops::{AddAssign, RemAssign, MulAssign}`, and `std::io::BufRead`)
// ============================================================================

/// A trait for giving a type a useful default value (mirrors `core::default::Default`).
pub trait Default {
    /// Returns the default value for this type.
    static fn default(): Self;
}

/// A trait for hashing an arbitrary stream of bytes (mirrors `core::hash::Hasher`).
///
/// Implementing `Hasher` on `Adler32` makes it straightforward to calculate Adler-32
/// checksums for any structured data or byte stream.
pub trait Hasher {
    /// Returns the hash value for the values written so far.
    fn finish(): u64;

    /// Writes some data into this `Hasher`.
    fn write(*_, bytes: []const u8);
}

/// The addition assignment operator `+=` (mirrors `core::ops::AddAssign<Rhs>`).
pub trait AddAssign<Rhs> {
    /// Performs the `+=` operation in place.
    fn addAssign(*_, rhs: Rhs);
}

/// The remainder assignment operator `%=` (mirrors `core::ops::RemAssign<Rhs>`).
pub trait RemAssign<Rhs> {
    /// Performs the `%=` operation in place.
    fn remAssign(*_, quotient: Rhs);
}

/// The multiplication assignment operator `*=` (mirrors `core::ops::MulAssign<Rhs>`).
pub trait MulAssign<Rhs> {
    /// Performs the `*=` operation in place.
    fn mulAssign(*_, rhs: Rhs);
}

/// Buffered reader abstraction mirroring `std::io::BufRead`.
///
/// Types implementing `BufRead` yield contiguous byte slices via `fillBuf` and
/// advance their internal cursor via `consume`.
@cfg(FEATURE_STD)
pub trait BufRead {
    /// Returns the contents of the internal buffer, filling it with more data if empty.
    /// Returns an empty slice when EOF is reached.
    fn fillBuf(*_): []const u8;

    /// Tells this buffer that `amt` bytes have been consumed from the buffer,
    /// so they should no longer be returned in calls to `fillBuf`.
    fn consume(*_, amt: usize);
}

// ============================================================================
// 4-Lane Accumulator `U32X4` (1:1 port of `adler2/src/algo.rs`)
// ============================================================================

/// Four-lane `u32` accumulator used for `k = 4` parallel Adler-32 computation.
///
/// Because `b` is a linear combination of input bytes `(D1, ..., Dn)`, rewriting
/// indices in groups of `k = 4` allows expressing `a` and `b` in terms of four
/// independent sub-sequences `ka(j)` and `kb(j)`:
///
/// - `ka(j) := D1_j + D2_j + ... + D(N/4)_j` for `j in 1..=4`
/// - `kb(j) := (N/4)*D1_j + (N/4 - 1)*D2_j + ... + D(N/4)_j` for `j in 1..=4`
/// - `a = ka(1) + ka(2) + ka(3) + ka(4) + 1`
/// - `b = 4*(kb(1) + kb(2) + kb(3) + kb(4)) - 1*ka(2) - 2*ka(3) - 3*ka(4) + N`
///
/// This unrolling increases instruction-level pipeline parallelism and matches
/// Intel's fast Fletcher/Adler checksum computation technique.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct U32X4 {
    /// Lane 0 accumulator (`j = 1`).
    pub v0: u32 = 0,
    /// Lane 1 accumulator (`j = 2`).
    pub v1: u32 = 0,
    /// Lane 2 accumulator (`j = 3`).
    pub v2: u32 = 0,
    /// Lane 3 accumulator (`j = 4`).
    pub v3: u32 = 0,

    /// Loads 4 consecutive bytes starting at `bytes[offset..offset+4]` into four `u32` lanes.
    pub static fn fromBytes(bytes: []const u8, offset: usize): U32X4 {
        return U32X4 {
            v0: bytes[offset] as u32,
            v1: bytes[offset + 1] as u32,
            v2: bytes[offset + 2] as u32,
            v3: bytes[offset + 3] as u32,
        };
    }

    /// Creates a zero-initialized `U32X4`.
    pub static fn zero(): U32X4 {
        return U32X4 { v0: 0, v1: 0, v2: 0, v3: 0 };
    }

    /// Returns the horizontal sum of all four lanes.
    pub fn horizontalSum(): u32 {
        return _.v0 + _.v1 + _.v2 + _.v3;
    }
}

impl Default for U32X4 {
    static fn default(): U32X4 {
        return U32X4.zero();
    }
}

impl AddAssign<U32X4> for U32X4 {
    pub fn addAssign(*_, other: U32X4) {
        // Primitive lane-wise updates to aid codegen and pipeline scheduling.
        _.v0 += other.v0;
        _.v1 += other.v1;
        _.v2 += other.v2;
        _.v3 += other.v3;
    }
}

impl RemAssign<u32> for U32X4 {
    pub fn remAssign(*_, quotient: u32) {
        _.v0 %= quotient;
        _.v1 %= quotient;
        _.v2 %= quotient;
        _.v3 %= quotient;
    }
}

impl MulAssign<u32> for U32X4 {
    pub fn mulAssign(*_, rhs: u32) {
        _.v0 *= rhs;
        _.v1 *= rhs;
        _.v2 *= rhs;
        _.v3 *= rhs;
    }
}

// ============================================================================
// Adler-32 Checksum Calculator (1:1 port of `adler2/src/lib.rs` + `algo.rs`)
// ============================================================================

/// Adler-32 checksum calculator.
///
/// An instance of this type is equivalent to an Adler-32 checksum: it can be created
/// in the default state via `Adler32.new()` / `Adler32.init()` (or `Default`), or
/// resumed from a precalculated checksum via `Adler32.fromChecksum()` / `fromValue()`,
/// and the currently stored checksum can be fetched via `checksum()` / `finalize()`.
///
/// This type also implements `Hasher`, making it easy to calculate Adler-32 checksums
/// of arbitrary streams or structured values.
///
/// Note: While every checksum is a hash function, Adler-32 is not a cryptographic hash
/// and is not recommended for hash table collision resistance on untrusted inputs.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Adler32 {
    /// Lower 16-bit sum `a` (initialized to 1, kept in range `0..65521`).
    s1: u32 = 1,
    /// Upper 16-bit sum `b` (initialized to 0, kept in range `0..65521`).
    s2: u32 = 0,

    /// Creates a new Adler-32 checksum state initialized to `(s1 = 1, s2 = 0)`.
    pub static fn init(): Adler32 {
        return Adler32 { s1: 1, s2: 0 };
    }

    /// Creates a new Adler-32 instance with default state (Rust `adler2::Adler32::new`).
    pub static fn new(): Adler32 {
        return Adler32.init();
    }

    /// Resumes an Adler-32 state from an existing 32-bit checksum value.
    ///
    /// Reduces both 16-bit halves modulo `65521` so subsequent deferred-modulo
    /// updates remain within valid bounds.
    pub static fn fromValue(value: u32): Adler32 {
        return Adler32 {
            s1: (value & 0xFFFF) % ADLER32_MOD,
            s2: ((value >> 16) & 0xFFFF) % ADLER32_MOD,
        };
    }

    /// Creates an `Adler32` instance from a precomputed Adler-32 checksum
    /// (Rust `adler2::Adler32::from_checksum`).
    ///
    /// This allows resuming checksum calculation across separate phases without
    /// retaining the `Adler32` struct in memory.
    pub static fn fromChecksum(value: u32): Adler32 {
        return Adler32.fromValue(value);
    }

    /// Computes and accumulates the Adler-32 checksum using the `k = 4` parallel
    /// `U32X4` algorithm from `adler2/src/algo.rs`.
    ///
    /// Processes full chunks of `ADLER32_CHUNK_SIZE = 5552 * 4` bytes, then any
    /// remaining 4-byte aligned block, and finally up to 3 trailing bytes serially.
    pub fn compute(*_, bytes: []const u8) {
        let a: u32 = _.s1;
        let b: u32 = _.s2;
        let a_vec: U32X4 = U32X4.zero();
        let b_vec: U32X4 = U32X4.zero();

        const aligned_len: usize = bytes.len - (bytes.len % 4);
        let pos: usize = 0;

        // Process full CHUNK_SIZE (5552 * 4) blocks.
        while (pos + ADLER32_CHUNK_SIZE <= aligned_len) {
            const chunk_end: usize = pos + ADLER32_CHUNK_SIZE;
            let p: usize = pos;
            while (p < chunk_end) {
                const val: U32X4 = U32X4.fromBytes(bytes, p);
                a_vec.addAssign(val);
                b_vec.addAssign(a_vec);
                p += 4;
            }
            b += (ADLER32_CHUNK_SIZE as u32) * a;
            a_vec.remAssign(ADLER32_MOD);
            b_vec.remAssign(ADLER32_MOD);
            b %= ADLER32_MOD;
            pos = chunk_end;
        }

        // Special-case the final 4-byte aligned chunk (shorter than CHUNK_SIZE).
        const rem_chunk_len: usize = aligned_len - pos;
        let p: usize = pos;
        while (p < aligned_len) {
            const val: U32X4 = U32X4.fromBytes(bytes, p);
            a_vec.addAssign(val);
            b_vec.addAssign(a_vec);
            p += 4;
        }
        b += (rem_chunk_len as u32) * a;
        a_vec.remAssign(ADLER32_MOD);
        b_vec.remAssign(ADLER32_MOD);
        b %= ADLER32_MOD;

        // Combine the four sub-sum lanes back into the scalar sums `a` and `b`.
        b_vec.mulAssign(4);
        b_vec.v1 += ADLER32_MOD - a_vec.v1;
        b_vec.v2 += (ADLER32_MOD - a_vec.v2) * 2;
        b_vec.v3 += (ADLER32_MOD - a_vec.v3) * 3;
        a += a_vec.horizontalSum();
        b += b_vec.horizontalSum();

        // Process the remaining 0..3 trailing bytes serially.
        let tail: usize = aligned_len;
        while (tail < bytes.len) {
            a += bytes[tail] as u32;
            b += a;
            tail += 1;
        }

        _.s1 = a % ADLER32_MOD;
        _.s2 = b % ADLER32_MOD;
    }

    /// Feeds a byte slice into the checksum using 16-byte SIMD chunks and `NMAX = 5552`
    /// deferred modulo reduction.
    ///
    /// For best throughput, call with slices containing at least a few thousand bytes.
    pub fn update(*_, data: []const u8) {
        const weights: AdlVec16U32 = [16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1];
        let s1: u32 = _.s1;
        let s2: u32 = _.s2;
        let pos: usize = 0;
        const n: usize = data.len;
        while (pos < n) {
            let chunk: usize = n - pos;
            if (chunk > NMAX) {
                chunk = NMAX;
            }
            const end: usize = pos + chunk;
            while (pos + 16 <= end) {
                const v8: AdlVec16U8 = data[pos .. pos + 16][0..16].*;
                const v32: AdlVec16U32 = v8;
                s2 += s1 * 16 + @reduce(.Add, v32 * weights);
                s1 += @reduce(.Add, v32);
                pos += 16;
            }
            while (pos < end) {
                s1 = s1 + (data[pos] as u32);
                s2 = s2 + s1;
                pos += 1;
            }
            s1 = s1 % ADLER32_MOD;
            s2 = s2 % ADLER32_MOD;
        }
        _.s1 = s1;
        _.s2 = s2;
    }

    /// Adds `data` to the checksum calculation (Rust `adler2::Adler32::write_slice`).
    ///
    /// If efficiency matters, this should be called with byte slices containing at
    /// least a few thousand bytes.
    pub fn writeSlice(*_, data: []const u8) {
        _.update(data);
    }

    /// Feeds a UTF-8 string into the checksum.
    pub fn writeStr(*_, s: string) {
        _.update(s);
    }

    /// Feeds a single byte into the checksum.
    pub fn updateByte(*_, b: u8) {
        let s1: u32 = _.s1 + (b as u32);
        if (s1 >= ADLER32_MOD) {
            s1 -= ADLER32_MOD;
        }
        let s2: u32 = _.s2 + s1;
        if (s2 >= ADLER32_MOD) {
            s2 -= ADLER32_MOD;
        }
        _.s1 = s1;
        _.s2 = s2;
    }

    /// Single-byte streaming update (Rust `adler2::Adler32::write_byte`).
    pub fn writeByte(*_, b: u8) {
        _.updateByte(b);
    }

    /// Feeds a single `u8` into the checksum (mirrors `Hasher::write_u8`).
    pub fn writeU8(*_, v: u8) {
        _.updateByte(v);
    }

    /// Feeds a 16-bit unsigned integer in little-endian byte order (mirrors `Hasher::write_u16`).
    pub fn writeU16(*_, v: u16) {
        _.updateByte((v & 0xFF) as u8);
        _.updateByte(((v >> 8) & 0xFF) as u8);
    }

    /// Feeds a 32-bit unsigned integer in little-endian byte order (mirrors `Hasher::write_u32`).
    pub fn writeU32(*_, v: u32) {
        _.updateByte((v & 0xFF) as u8);
        _.updateByte(((v >> 8) & 0xFF) as u8);
        _.updateByte(((v >> 16) & 0xFF) as u8);
        _.updateByte(((v >> 24) & 0xFF) as u8);
    }

    /// Feeds a 64-bit unsigned integer in little-endian byte order (mirrors `Hasher::write_u64`).
    pub fn writeU64(*_, v: u64) {
        _.writeU32((v & 0xFFFFFFFF) as u32);
        _.writeU32(((v >> 32) & 0xFFFFFFFF) as u32);
    }

    /// Rolling window update: removes the oldest byte `out_byte` and appends `in_byte`
    /// for a sliding window of `window_len` bytes in O(1) time.
    pub fn roll(*_, window_len: usize, out_byte: u8, in_byte: u8) {
        const w: u32 = (window_len % (ADLER32_MOD as usize)) as u32;
        const ob: u32 = out_byte as u32;
        const ib: u32 = in_byte as u32;
        const s1: u32 = (_.s1 + ADLER32_MOD - ob + ib) % ADLER32_MOD;
        const remove_term: u32 = ((w * ob) % ADLER32_MOD);
        const s2: u32 = (_.s2 + ADLER32_MOD + ADLER32_MOD - remove_term + s1 - 1) % ADLER32_MOD;
        _.s1 = s1;
        _.s2 = s2;
    }

    /// Returns the calculated 32-bit Adler-32 checksum `(s2 << 16) | s1`.
    pub fn finalize(): u32 {
        return (_.s2 << 16) | _.s1;
    }

    /// Returns the calculated checksum at this point in time (Rust `adler2::Adler32::checksum`).
    pub fn checksum(): u32 {
        return _.finalize();
    }

    /// Resets the checksum state back to initial `(s1 = 1, s2 = 0)`.
    pub fn reset(*_) {
        _.s1 = 1;
        _.s2 = 0;
    }
}

/// Default Adler-32 state is `(s1 = 1, s2 = 0)` (mirrors `impl Default for Adler32`).
impl Default for Adler32 {
    static fn default(): Adler32 {
        return Adler32 { s1: 1, s2: 0 };
    }
}

/// `Hasher` implementation for `Adler32` (mirrors `impl Hasher for Adler32`).
impl Hasher for Adler32 {
    pub fn finish(): u64 {
        return _.checksum() as u64;
    }

    pub fn write(*_, bytes: []const u8) {
        _.writeSlice(bytes);
    }
}

// ============================================================================
// Buffered Reader & Convenience Functions (`#[cfg(feature = "std")]`)
// ============================================================================

/// Zero-allocation slice-backed `BufRead` adapter yielding chunks of up to `chunk_size` bytes.
///
/// Mirrors `std::io::BufReader<&[u8]>` (default 8 KiB buffer window) for streaming
/// checksum calculation without heap allocation.
@cfg(FEATURE_STD)
@[Copy, Clone, Debug]
pub struct SliceBufReader {
    data: []const u8,
    pos: usize = 0,
    chunk_size: usize = 8192,

    /// Creates a `SliceBufReader` with the default 8192-byte chunk size.
    pub static fn new(data: []const u8): SliceBufReader {
        return SliceBufReader { data: data, pos: 0, chunk_size: 8192 };
    }

    /// Creates a `SliceBufReader` with a custom buffer chunk size (clamped to >= 1).
    pub static fn withCapacity(data: []const u8, capacity: usize): SliceBufReader {
        const cap: usize = if (capacity == 0) 1 else capacity;
        return SliceBufReader { data: data, pos: 0, chunk_size: cap };
    }

    /// Returns the number of unread bytes remaining in the slice.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }
}

@cfg(FEATURE_STD)
impl BufRead for SliceBufReader {
    pub fn fillBuf(*_): []const u8 {
        if (_.pos >= _.data.len) {
            return _.data[_.data.len.._.data.len];
        }
        let end: usize = _.pos + _.chunk_size;
        if (end > _.data.len) {
            end = _.data.len;
        }
        return _.data[_.pos..end];
    }

    pub fn consume(*_, amt: usize) {
        let next: usize = _.pos + amt;
        if (next > _.data.len) {
            next = _.data.len;
        }
        _.pos = next;
    }
}

/// Calculates the Adler-32 checksum of a `SliceBufReader`'s contents until EOF.
///
/// Mirrors Rust `adler2::adler32<R: BufRead>(mut reader: R) -> io::Result<u32>`.
@cfg(FEATURE_STD)
pub fn adler32Reader(reader: *SliceBufReader): u32 {
    let h = Adler32.new();
    while (true) {
        const buf = reader.fillBuf();
        if (buf.len == 0) {
            return h.checksum();
        }
        h.writeSlice(buf);
        reader.consume(buf.len);
    }
}

/// One-shot Adler-32 checksum of a byte slice.
///
/// Convenience wrapper around `Adler32.init()`, `update()`, and `finalize()`.
pub fn adler32(data: []const u8): u32 {
    let h = Adler32.init();
    h.update(data);
    return h.finalize();
}

/// Calculates the Adler-32 checksum of a byte slice (Rust `adler2::adler32_slice`).
pub fn adler32Slice(data: []const u8): u32 {
    return adler32(data);
}

/// One-shot Adler-32 checksum of a UTF-8 string.
pub fn adler32Str(s: string): u32 {
    return adler32(s);
}

/// Combines two Adler-32 checksums: `adler32(A || B)` given `adler32(A)`,
/// `adler32(B)`, and `len(B)`.
///
/// Useful for parallel map-reduce checksum computation over independent blocks.
pub fn combineAdler32(adler1: u32, adler2: u32, len2: u64): u32 {
    const rem: u32 = (len2 % (ADLER32_MOD as u64)) as u32;
    const sum1: u32 = adler1 & 0xFFFF;
    const sum2: u32 = ((rem as u64) * (sum1 as u64) % (ADLER32_MOD as u64)) as u32;
    const s1: u32 = (sum1 + (adler2 & 0xFFFF) + ADLER32_MOD - 1) % ADLER32_MOD;
    const s2: u32 = (sum2 + ((adler1 >> 16) & 0xFFFF) + ((adler2 >> 16) & 0xFFFF) + ADLER32_MOD - rem) % ADLER32_MOD;
    return (s2 << 16) | s1;
}

/// Alias matching zlib/Rust `adler32_combine` naming.
pub fn adler32Combine(adler1: u32, adler2: u32, len2: u64): u32 {
    return combineAdler32(adler1, adler2, len2);
}

export {
    FEATURE_STD,
    ADLER32_MOD,
    ADLER32_NMAX,
    ADLER32_CHUNK_SIZE,
    Default,
    Hasher,
    AddAssign,
    RemAssign,
    MulAssign,
    BufRead,
    U32X4,
    Adler32,
    SliceBufReader,
    adler32Reader,
    adler32,
    adler32Slice,
    adler32Str,
    combineAdler32,
    adler32Combine,
};
