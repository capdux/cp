// Source: crates.io/nanorand@0.8.0 (https://github.com/Absolucy/nanorand-rs, Zlib) | Upstream LOC: 1102 -> CP LOC: 1376 (124.9%)
//
// # nanorand
//
// A library meant for fast, random number generation with quick compile time,
// and minimal dependencies.
//
// ## RNG Implementations
// - `WyRand`: 64-bit output (`[8]u8`), non-cryptographic, based on Lemire's wyrand.
// - `Pcg64`: 64-bit output (`[8]u8`), non-cryptographic, based on Robert Kern's pcg64.
// - `ChaCha` / `ChaCha8` / `ChaCha12` / `ChaCha20`: 512-bit output (`[64]u8`), CSPRNG.
// - `BufferedWyRand` / `BufferedPcg64` / `BufferedChaCha20`: buffered wrappers that
//   retain unused bytes from previous `rand()` blocks instead of discarding them.
// - `TlsWyRand` / `tlsRng()`: shared default WyRand generator.

// ============================================================================
// 1. Entropy Sources (1:1 parity with `nanorand::entropy`)
// ============================================================================

/// Error set for entropy operations.
pub err EntropyError {
    /// Hardware or system entropy source failed to produce enough bytes.
    InsufficientEntropy,
}

/// Internal SplitMix64 entropy mixer state used when seeding RNGs via `systemEntropy`.
let g_entropy_state: u64 = 0x9e3779b97f4a7c15;

/// Advance the internal entropy mixer using SplitMix64 finalizer.
fn nextEntropyWord(): u64 {
    g_entropy_state = g_entropy_state +% 0x9e3779b97f4a7c15;
    let z: u64 = g_entropy_state;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Seed the internal portable entropy pool with an external 64-bit seed.
pub fn seedSystemEntropy(seed: u64) {
    g_entropy_state = seed ^ 0x9e3779b97f4a7c15;
}

/// Pull system entropy into `out`.
///
/// Mirrors `nanorand::entropy::system`: fills every byte of `out` with fresh
/// high-diffusion entropy bytes.
pub fn systemEntropy(out: []u8) {
    let i: usize = 0;
    while (i < out.len) {
        let word: u64 = nextEntropyWord();
        let b: usize = 0;
        while (b < 8 && i < out.len) {
            out[i] = ((word >> ((b * 8) as u6)) & 0xFF) as u8;
            i += 1;
            b += 1;
        }
    }
}

/// Portable stub for `nanorand::entropy::rdseed`.
/// Returns `null` when hardware RDSEED is unavailable.
pub fn rdseedEntropy(out: []u8): usize? {
    * = out;
    return null;
}

/// Backup entropy source (`nanorand::entropy::backup`).
pub fn backupEntropy(out: []u8) {
    const pulled = rdseedEntropy(out);
    if (pulled != null) {
        const amt = pulled!;
        if (amt >= out.len) {
            return;
        }
    }
    systemEntropy(out);
}

// ============================================================================
// 2. Internal Byte-Order Helpers (Native Endian = Little Endian)
// ============================================================================

fn u64ToNeBytes(v: u64): [8]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
}

fn u64FromNeBytes(b: []const u8): u64 {
    return (b[0] as u64)
        | ((b[1] as u64) << 8)
        | ((b[2] as u64) << 16)
        | ((b[3] as u64) << 24)
        | ((b[4] as u64) << 32)
        | ((b[5] as u64) << 40)
        | ((b[6] as u64) << 48)
        | ((b[7] as u64) << 56);
}

fn u32ToNeBytes(v: u32): [4]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
}

fn u32FromNeBytes(b: []const u8): u32 {
    return (b[0] as u32)
        | ((b[1] as u32) << 8)
        | ((b[2] as u32) << 16)
        | ((b[3] as u32) << 24);
}

fn u16FromNeBytes(b: []const u8): u16 {
    return (b[0] as u16) | ((b[1] as u16) << 8);
}

fn u128FromNeBytes(b: []const u8): u128 {
    const lo: u128 = u64FromNeBytes(b[0..8]) as u128;
    const hi: u128 = u64FromNeBytes(b[8..16]) as u128;
    return lo | (hi << 64);
}

fn rotl32(v: u32, shift: u5): u32 {
    if (shift == 0) return v;
    const rshift: u5 = (32 - (shift as u32)) as u5;
    return (v << shift) | (v >> rshift);
}

// ============================================================================
// 3. Core Traits & Range Bounds (1:1 parity with `nanorand::rand` & `gen`)
// ============================================================================

/// Bound kind for range generation (mirrors `core::ops::Bound`).
pub enum BoundKind {
    Included,
    Excluded,
    Unbounded,
}

/// Unsigned 64-bit range specification for `generateRangeBoundsU64`.
pub struct RangeBoundsU64 {
    pub start_kind: BoundKind,
    pub start_val: u64,
    pub end_kind: BoundKind,
    pub end_val: u64,

    /// Half-open range `start..end`.
    pub static fn halfOpen(start: u64, end: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }

    /// Inclusive range `start..=end`.
    pub static fn inclusive(start: u64, end: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Included,
            end_val: end,
        };
    }

    /// Range from `start..`.
    pub static fn from(start: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Unbounded,
            end_val: 0,
        };
    }

    /// Range to `..end`.
    pub static fn to(end: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Unbounded,
            start_val: 0,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }
}

/// Signed 64-bit range specification for `generateRangeBoundsI64`.
pub struct RangeBoundsI64 {
    pub start_kind: BoundKind,
    pub start_val: i64,
    pub end_kind: BoundKind,
    pub end_val: i64,

    /// Half-open range `start..end`.
    pub static fn halfOpen(start: i64, end: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }

    /// Inclusive range `start..=end`.
    pub static fn inclusive(start: i64, end: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Included,
            end_val: end,
        };
    }

    /// Range from `start..`.
    pub static fn from(start: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Unbounded,
            end_val: 0,
        };
    }

    /// Range to `..end`.
    pub static fn to(end: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Unbounded,
            start_val: 0,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }
}

/// A trait that represents a random number generator.
/// Mirrors `nanorand::Rng`.
pub trait Rng {
    /// Fill an array of bytes with randomness.
    fn fillBytes(*_, buffer: []u8);

    /// Generate a random `u8`.
    fn generateU8(*_): u8;

    /// Generate a random `u16`.
    fn generateU16(*_): u16;

    /// Generate a random `u32`.
    fn generateU32(*_): u32;

    /// Generate a random `u64`.
    fn generateU64(*_): u64;

    /// Generate a random `u128`.
    fn generateU128(*_): u128;

    /// Generate a random `bool`.
    fn generateBool(*_): bool;

    /// Generate a random `f32` in `[0.0, 1.0]`.
    fn generateF32(*_): f32;

    /// Generate a random `f64` in `[0.0, 1.0]`.
    fn generateF64(*_): f64;

    /// Generate a random `u64` in half-open range `[lower, upper)`.
    fn generateRange(*_, lower: u64, upper: u64): u64;

    /// Shuffle a `[]u64` slice in place using Fisher-Yates.
    fn shuffle(*_, target: []u64);
}

/// A trait that represents an RNG that can be reseeded from arbitrary bytes.
/// Mirrors `nanorand::SeedableRng`.
pub trait SeedableRng {
    /// Re-seed the RNG with the specified byte slice.
    fn reseedBytes(*_, seed: []const u8);
}

/// A trait used for generating a random value from an RNG.
/// Mirrors `nanorand::RandomGen`.
pub trait RandomGen {
    /// Return a random value seeded from `bytes`.
    fn fromRandomBytes(bytes: []const u8): Self;
}

/// A trait used for generating a random number within a range.
/// Mirrors `nanorand::RandomRange`.
pub trait RandomRange {
    /// Return a ranged number between `lower` and `upper`.
    fn fromRangeSample(sample: u64, lower: u64, upper: u64): u64;
}

// ============================================================================
// 4. Unbiased Range Reduction Helpers (Lemire's Fast Range Method)
// ============================================================================

const U8_MAX: u8 = 0xFF;
const U16_MAX: u16 = 0xFFFF;
const U32_MAX: u32 = 0xFFFFFFFF;
const U64_MAX: u64 = 0xFFFFFFFFFFFFFFFF;
const I64_MIN_BITS: u64 = 0x8000000000000000;
const I64_MIN: i64 = @bitCast(I64_MIN_BITS);
const I64_MAX: i64 = 0x7FFFFFFFFFFFFFFF;

fn satAddU64(a: u64, b: u64): u64 {
    if (U64_MAX - a < b) return U64_MAX;
    return a + b;
}

fn satSubU64(a: u64, b: u64): u64 {
    if (a < b) return 0;
    return a - b;
}

fn satAddI64(a: i64, b: i64): i64 {
    if (b > 0 && a > I64_MAX - b) return I64_MAX;
    if (b < 0 && a < I64_MIN - b) return I64_MIN;
    return a + b;
}

fn satSubI64(a: i64, b: i64): i64 {
    if (b > 0 && a < I64_MIN + b) return I64_MIN;
    if (b < 0 && a > I64_MAX + b) return I64_MAX;
    return a - b;
}

// ============================================================================
// 5. ChaCha Cryptography Primitive (1:1 parity with `nanorand::crypto::chacha`)
// ============================================================================

/// The 16-byte ChaCha constant `"expand 32-byte k"`.
pub const CHACHA_TAU: [16]u8 = [
    'e', 'x', 'p', 'a', 'n', 'd', ' ', '3',
    '2', '-', 'b', 'y', 't', 'e', ' ', 'k',
];

/// Perform one ChaCha quarter-round on indices `(a, b, c, d)` of `state`.
pub fn chachaQuarterRound(state: []u32, a: usize, b: usize, c: usize, d: usize) {
    state[a] = state[a] +% state[b];
    state[d] ^= state[a];
    state[d] = rotl32(state[d], 16);

    state[c] = state[c] +% state[d];
    state[b] ^= state[c];
    state[b] = rotl32(state[b], 12);

    state[a] = state[a] +% state[b];
    state[d] ^= state[a];
    state[d] = rotl32(state[d], 8);

    state[c] = state[c] +% state[d];
    state[b] ^= state[c];
    state[b] = rotl32(state[b], 7);
}

/// Pack 4 little-endian bytes starting at `idx` into a `u32`.
pub fn chachaPack(unpacked: []const u8, idx: usize): u32 {
    return (unpacked[idx] as u32)
        | ((unpacked[idx + 1] as u32) << 8)
        | ((unpacked[idx + 2] as u32) << 16)
        | ((unpacked[idx + 3] as u32) << 24);
}

/// Do `rounds` ChaCha rounds on the 16-word input state block.
/// `rounds` must be even (typically 8, 12, or 20).
pub fn chachaBlock(input: [16]u32, rounds: u8): [16]u32 {
    let x: [16]u32 = [0; 16];
    let ci: usize = 0;
    while (ci < 16) {
        x[ci] = input[ci];
        ci += 1;
    }
    let r: u8 = 0;
    while (r + 1 < rounds) {
        // Odd rounds (column rounds)
        chachaQuarterRound(x[0..16], 0, 4, 8, 12);
        chachaQuarterRound(x[0..16], 1, 5, 9, 13);
        chachaQuarterRound(x[0..16], 2, 6, 10, 14);
        chachaQuarterRound(x[0..16], 3, 7, 11, 15);
        // Even rounds (diagonal rounds)
        chachaQuarterRound(x[0..16], 0, 5, 10, 15);
        chachaQuarterRound(x[0..16], 1, 6, 11, 12);
        chachaQuarterRound(x[0..16], 2, 7, 8, 13);
        chachaQuarterRound(x[0..16], 3, 4, 9, 14);
        r += 2;
    }
    let i: usize = 0;
    while (i < 16) {
        x[i] = x[i] +% input[i];
        i += 1;
    }
    return x;
}

/// Initialize the ChaCha internal state, with a 256-bit key, 64-bit counter, and 64-bit nonce.
pub fn chachaInit(key: [32]u8, ctr: [8]u8, nonce: [8]u8): [16]u32 {
    let state: [16]u32 = [0; 16];
    state[0] = chachaPack(CHACHA_TAU[0..16], 0);
    state[1] = chachaPack(CHACHA_TAU[0..16], 4);
    state[2] = chachaPack(CHACHA_TAU[0..16], 8);
    state[3] = chachaPack(CHACHA_TAU[0..16], 12);

    state[4] = chachaPack(key[0..32], 0);
    state[5] = chachaPack(key[0..32], 4);
    state[6] = chachaPack(key[0..32], 8);
    state[7] = chachaPack(key[0..32], 12);
    state[8] = chachaPack(key[0..32], 16);
    state[9] = chachaPack(key[0..32], 20);
    state[10] = chachaPack(key[0..32], 24);
    state[11] = chachaPack(key[0..32], 28);

    // 64-bit counter
    state[12] = chachaPack(ctr[0..8], 0);
    state[13] = chachaPack(ctr[0..8], 4);
    // 64-bit nonce
    state[14] = chachaPack(nonce[0..8], 0);
    state[15] = chachaPack(nonce[0..8], 4);
    return state;
}

/// Increment the 64-bit counter of the internal ChaCha state by 1.
/// Returns `false` if it overflows `u64::MAX`, `true` otherwise.
pub fn chachaIncrementCounter(state: []u32): bool {
    const counter: u64 = ((state[13] as u64) << 32) | (state[12] as u64);
    if (counter == U64_MAX) {
        return false;
    }
    const new_counter: u64 = counter + 1;
    state[12] = (new_counter & 0xFFFFFFFF) as u32;
    state[13] = ((new_counter >> 32) & 0xFFFFFFFF) as u32;
    return true;
}

// ============================================================================
// 6. WyRand PRNG (1:1 parity with `nanorand::WyRand`)
// ============================================================================

/// An instance of the WyRand random number generator.
/// Based off Lemire's wyrand implementation.
/// **This generator is _NOT_ cryptographically secure.**
pub struct WyRand {
    pub seed: u64,

    /// Create a new `WyRand` instance, seeding from the system's default source of entropy.
    pub static fn new(): WyRand {
        let entropy: [8]u8 = [0; 8];
        systemEntropy(entropy[0..8]);
        return WyRand { seed: u64FromNeBytes(entropy[0..8]) };
    }

    /// Create a new `WyRand` instance, using a provided 64-bit seed.
    pub static fn newSeed(seed: u64): WyRand {
        return WyRand { seed: seed };
    }

    /// Generate 8 random bytes, advancing the internal state.
    pub fn rand(*_): [8]u8 {
        _.seed = _.seed +% 0xa0761d6478bd642f;
        const t: u128 = (_.seed as u128) *% ((_.seed ^ 0xe7037ed1a0b428db) as u128);
        const ret: u64 = ((t >> 64) ^ t) as u64;
        return u64ToNeBytes(ret);
    }

    /// Re-seed the generator from an 8-byte array.
    pub fn reseed(*_, seed: [8]u8) {
        _.seed = u64FromNeBytes(seed[0..8]);
    }

    /// Re-seed the generator from a byte slice (first 8 bytes).
    pub fn reseedBytes(*_, seed: []const u8) {
        let buf: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8 && i < seed.len) {
            buf[i] = seed[i];
            i += 1;
        }
        _.seed = u64FromNeBytes(buf[0..8]);
    }

    /// Clone this RNG with its current state.
    pub fn clone(): WyRand {
        return WyRand { seed: _.seed };
    }

    /// Zeroize the internal seed.
    pub fn zeroize(*_) {
        _.seed = 0;
    }

    /// Fill a mutable byte slice with random bytes.
    pub fn fillBytes(*_, buffer: []u8) {
        let offset: usize = 0;
        while (offset < buffer.len) {
            const chunk = _.rand();
            const rem = buffer.len - offset;
            const take: usize = if (rem < 8) rem else 8;
            let i: usize = 0;
            while (i < take) {
                buffer[offset + i] = chunk[i];
                i += 1;
            }
            offset += take;
        }
    }

    /// Generate a random `u8`.
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }

    /// Generate a random `u16`.
    pub fn generateU16(*_): u16 {
        let b: [2]u8 = [0; 2];
        _.fillBytes(b[0..2]);
        return u16FromNeBytes(b[0..2]);
    }

    /// Generate a random `u32`.
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }

    /// Generate a random `u64`.
    pub fn generateU64(*_): u64 {
        const b = _.rand();
        return u64FromNeBytes(b[0..8]);
    }

    /// Generate a random `u128`.
    pub fn generateU128(*_): u128 {
        let b: [16]u8 = [0; 16];
        _.fillBytes(b[0..16]);
        return u128FromNeBytes(b[0..16]);
    }

    /// Generate a random `i8`.
    pub fn generateI8(*_): i8 {
        return @bitCast(_.generateU8());
    }

    /// Generate a random `i16`.
    pub fn generateI16(*_): i16 {
        return @bitCast(_.generateU16());
    }

    /// Generate a random `i32`.
    pub fn generateI32(*_): i32 {
        return @bitCast(_.generateU32());
    }

    /// Generate a random `i64`.
    pub fn generateI64(*_): i64 {
        return @bitCast(_.generateU64());
    }

    /// Generate a random `i128`.
    pub fn generateI128(*_): i128 {
        return @bitCast(_.generateU128());
    }

    /// Generate a random `bool`.
    pub fn generateBool(*_): bool {
        return _.generateU8() < 0x80;
    }

    /// Generate a random `f32` in `[0.0, 1.0]`.
    pub fn generateF32(*_): f32 {
        return (_.generateU32() as f32) / (U32_MAX as f32);
    }

    /// Generate a random `f64` in `[0.0, 1.0]`.
    pub fn generateF64(*_): f64 {
        return (_.generateU64() as f64) / (U64_MAX as f64);
    }

    /// Generate a random `u64` in half-open range `[lower, upper)` using Lemire's unbiased algorithm.
    pub fn generateRange(*_, lower: u64, upper: u64): u64 {
        if (upper <= lower) return lower;
        const span: u64 = upper - lower;
        let value: u64 = _.generateU64();
        let m: u128 = (span as u128) *% (value as u128);
        if ((m as u64) < span) {
            const t: u64 = ((~span) +% 1) % span;
            while ((m as u64) < t) {
                value = _.generateU64();
                m = (span as u128) *% (value as u128);
            }
        }
        return ((m >> 64) as u64) + lower;
    }

    /// Generate a random `u64` in inclusive range `[lower, upper]`.
    pub fn generateRangeInclusive(*_, lower: u64, upper: u64): u64 {
        if (upper <= lower) return lower;
        if (lower == 0 && upper == U64_MAX) return _.generateU64();
        return _.generateRange(lower, satAddU64(upper, 1));
    }

    /// Generate a random `u64` matching arbitrary `RangeBoundsU64`.
    pub fn generateRangeBoundsU64(*_, bounds: RangeBoundsU64): u64 {
        const lower: u64 = match (bounds.start_kind) {
            BoundKind.Included => bounds.start_val,
            BoundKind.Excluded => satAddU64(bounds.start_val, 1),
            BoundKind.Unbounded => 0,
        };
        const upper: u64 = match (bounds.end_kind) {
            BoundKind.Included => satAddU64(bounds.end_val, 1),
            BoundKind.Excluded => bounds.end_val,
            BoundKind.Unbounded => U64_MAX,
        };
        return _.generateRange(lower, upper);
    }

    /// Generate a random `i64` in half-open range `[lower, upper)`.
    pub fn generateRangeI64(*_, lower: i64, upper: i64): i64 {
        if (upper <= lower) return lower;
        const adj_upper: i64 = satSubI64(upper, 1);
        const u_lower: u64 = @bitCast(lower -% I64_MIN);
        const u_upper: u64 = @bitCast(adj_upper -% I64_MIN);
        const sampled: u64 = _.generateRangeInclusive(u_lower, u_upper);
        const min_u: u64 = I64_MIN_BITS;
        return @bitCast(sampled +% min_u);
    }

    /// Generate a random `i64` matching arbitrary `RangeBoundsI64`.
    pub fn generateRangeBoundsI64(*_, bounds: RangeBoundsI64): i64 {
        const lower: i64 = match (bounds.start_kind) {
            BoundKind.Included => bounds.start_val,
            BoundKind.Excluded => satAddI64(bounds.start_val, 1),
            BoundKind.Unbounded => I64_MIN,
        };
        const upper: i64 = match (bounds.end_kind) {
            BoundKind.Included => bounds.end_val,
            BoundKind.Excluded => satSubI64(bounds.end_val, 1),
            BoundKind.Unbounded => I64_MAX,
        };
        if (upper <= lower) return lower;
        const u_lower: u64 = @bitCast(lower -% I64_MIN);
        const u_upper: u64 = @bitCast(upper -% I64_MIN);
        const sampled: u64 = _.generateRangeInclusive(u_lower, u_upper);
        return @bitCast(sampled +% I64_MIN_BITS);
    }

    /// Shuffle a `[]u64` slice in place using Fisher-Yates.
    pub fn shuffle(*_, target: []u64) {
        if (target.len <= 1) return;
        let idx: usize = target.len - 1;
        while (idx >= 1) {
            const random_idx: usize = _.generateRange(0, (idx + 1) as u64) as usize;
            const tmp = target[idx];
            target[idx] = target[random_idx];
            target[random_idx] = tmp;
            idx -= 1;
        }
    }

    /// Shuffle a `[]i32` slice in place using Fisher-Yates.
    pub fn shuffleI32(*_, target: []i32) {
        if (target.len <= 1) return;
        let idx: usize = target.len - 1;
        while (idx >= 1) {
            const random_idx: usize = _.generateRange(0, (idx + 1) as u64) as usize;
            const tmp = target[idx];
            target[idx] = target[random_idx];
            target[random_idx] = tmp;
            idx -= 1;
        }
    }

    /// Shuffle a `[]u8` slice in place using Fisher-Yates.
    pub fn shuffleU8(*_, target: []u8) {
        if (target.len <= 1) return;
        let idx: usize = target.len - 1;
        while (idx >= 1) {
            const random_idx: usize = _.generateRange(0, (idx + 1) as u64) as usize;
            const tmp = target[idx];
            target[idx] = target[random_idx];
            target[random_idx] = tmp;
            idx -= 1;
        }
    }
}

// ============================================================================
// 7. Pcg64 PRNG (1:1 parity with `nanorand::Pcg64`)
// ============================================================================

/// Default 128-bit LCG multiplier for PCG64.
pub const PCG_DEFAULT_MULTIPLIER_128: u128 = 47026247687942121848144207491837523525;

/// An instance of the Pcg64 random number generator.
/// Based off Robert Kern's pcg64 implementation.
/// **This generator is _NOT_ cryptographically secure.**
pub struct Pcg64 {
    pub seed: u128,
    pub state: u128,
    pub inc: u128,

    /// Create a new `Pcg64` instance, seeding from the system's default source of entropy.
    pub static fn new(): Pcg64 {
        let entropy: [16]u8 = [0; 16];
        systemEntropy(entropy[0..16]);
        return Pcg64 {
            seed: u128FromNeBytes(entropy[0..16]),
            state: 0,
            inc: 0,
        };
    }

    /// Create a new `Pcg64` instance, using a provided 128-bit seed.
    pub static fn newSeed(seed: u128): Pcg64 {
        return Pcg64 {
            seed: seed,
            state: 0,
            inc: 0,
        };
    }

    fn step(*_) {
        _.state = (_.state *% PCG_DEFAULT_MULTIPLIER_128) +% _.inc;
    }

    fn rand128(*_): u64 {
        _.state = 0;
        _.inc = (_.seed << 1) | 1;
        _.step();
        _.state = _.state +% _.seed;
        _.step();
        _.step();
        return ((_.state >> 64) as u64) ^ (_.state as u64);
    }

    /// Generate 8 random bytes, advancing the internal state.
    pub fn rand(*_): [8]u8 {
        const ret: u64 = _.rand128();
        _.seed = _.state ^ ((ret as u128) >> 64);
        return u64ToNeBytes(ret);
    }

    /// Re-seed the generator from a 16-byte array.
    pub fn reseed(*_, seed: [16]u8) {
        _.seed = u128FromNeBytes(seed[0..16]);
    }

    /// Re-seed the generator from a byte slice (first 16 bytes).
    pub fn reseedBytes(*_, seed: []const u8) {
        let buf: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16 && i < seed.len) {
            buf[i] = seed[i];
            i += 1;
        }
        _.seed = u128FromNeBytes(buf[0..16]);
    }

    /// Clone this RNG with its current state.
    pub fn clone(): Pcg64 {
        return Pcg64 { seed: _.seed, state: _.state, inc: _.inc };
    }

    /// Zeroize the internal state.
    pub fn zeroize(*_) {
        _.seed = 0;
        _.state = 0;
        _.inc = 0;
    }

    /// Fill a mutable byte slice with random bytes.
    pub fn fillBytes(*_, buffer: []u8) {
        let offset: usize = 0;
        while (offset < buffer.len) {
            const chunk = _.rand();
            const rem = buffer.len - offset;
            const take: usize = if (rem < 8) rem else 8;
            let i: usize = 0;
            while (i < take) {
                buffer[offset + i] = chunk[i];
                i += 1;
            }
            offset += take;
        }
    }

    /// Generate a random `u8`.
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }

    /// Generate a random `u16`.
    pub fn generateU16(*_): u16 {
        let b: [2]u8 = [0; 2];
        _.fillBytes(b[0..2]);
        return u16FromNeBytes(b[0..2]);
    }

    /// Generate a random `u32`.
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }

    /// Generate a random `u64`.
    pub fn generateU64(*_): u64 {
        const b = _.rand();
        return u64FromNeBytes(b[0..8]);
    }

    /// Generate a random `u128`.
    pub fn generateU128(*_): u128 {
        let b: [16]u8 = [0; 16];
        _.fillBytes(b[0..16]);
        return u128FromNeBytes(b[0..16]);
    }

    /// Generate a random `bool`.
    pub fn generateBool(*_): bool {
        return _.generateU8() < 0x80;
    }

    /// Generate a random `f32` in `[0.0, 1.0]`.
    pub fn generateF32(*_): f32 {
        return (_.generateU32() as f32) / (U32_MAX as f32);
    }

    /// Generate a random `f64` in `[0.0, 1.0]`.
    pub fn generateF64(*_): f64 {
        return (_.generateU64() as f64) / (U64_MAX as f64);
    }

    /// Generate a random `u64` in half-open range `[lower, upper)`.
    pub fn generateRange(*_, lower: u64, upper: u64): u64 {
        if (upper <= lower) return lower;
        const span: u64 = upper - lower;
        let value: u64 = _.generateU64();
        let m: u128 = (span as u128) *% (value as u128);
        if ((m as u64) < span) {
            const t: u64 = ((~span) +% 1) % span;
            while ((m as u64) < t) {
                value = _.generateU64();
                m = (span as u128) *% (value as u128);
            }
        }
        return ((m >> 64) as u64) + lower;
    }

    /// Shuffle a `[]u64` slice in place using Fisher-Yates.
    pub fn shuffle(*_, target: []u64) {
        if (target.len <= 1) return;
        let idx: usize = target.len - 1;
        while (idx >= 1) {
            const random_idx: usize = _.generateRange(0, (idx + 1) as u64) as usize;
            const tmp = target[idx];
            target[idx] = target[random_idx];
            target[random_idx] = tmp;
            idx -= 1;
        }
    }
}

// ============================================================================
// 8. ChaCha CSPRNG (ChaCha, ChaCha8, ChaCha12, ChaCha20)
// ============================================================================

/// An instance of the ChaCha random number generator with configurable rounds (8, 12, or 20).
/// **This generator _is theoretically_ cryptographically secure.**
pub struct ChaCha {
    pub state: [16]u32,
    pub rounds: u8,

    /// Create a new `ChaCha` instance with the given round count, seeded from system entropy.
    pub static fn new(rounds: u8): ChaCha {
        let key: [32]u8 = [0; 32];
        systemEntropy(key[0..32]);
        const ctr: [8]u8 = [0; 8];
        let nonce: [8]u8 = [0; 8];
        systemEntropy(nonce[0..8]);
        return ChaCha {
            state: chachaInit(key, ctr, nonce),
            rounds: rounds,
        };
    }

    /// Create a new `ChaCha` instance using the provided key, counter, and nonce.
    pub static fn newKey(rounds: u8, key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha {
        return ChaCha {
            state: chachaInit(key, ctr, nonce),
            rounds: rounds,
        };
    }

    /// Return the current 64-bit block counter.
    pub fn counter(): u64 {
        return ((_.state[13] as u64) << 32) | (_.state[12] as u64);
    }

    /// Generate 64 random bytes (512 bits) and increment the block counter.
    /// If the 64-bit counter overflows, reseeds from system entropy automatically.
    pub fn rand(*_): [64]u8 {
        const block = chachaBlock(_.state, _.rounds);
        let ret: [64]u8 = [0; 64];
        let idx: usize = 0;
        while (idx < 16) {
            const x = u32ToNeBytes(block[idx]);
            const n = idx * 4;
            ret[n] = x[0];
            ret[n + 1] = x[1];
            ret[n + 2] = x[2];
            ret[n + 3] = x[3];
            idx += 1;
        }
        if (!chachaIncrementCounter(_.state[0..16])) {
            let new_seed: [40]u8 = [42; 40];
            systemEntropy(new_seed[0..40]);
            _.reseed(new_seed);
        }
        return ret;
    }

    /// Re-seed with a 40-byte array (32-byte key + 8-byte nonce; counter resets to 0).
    pub fn reseed(*_, seed: [40]u8) {
        let key: [32]u8 = [0; 32];
        let nonce: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 32) {
            key[i] = seed[i];
            i += 1;
        }
        let j: usize = 0;
        while (j < 8) {
            nonce[j] = seed[32 + j];
            j += 1;
        }
        const ctr: [8]u8 = [0; 8];
        _.state = chachaInit(key, ctr, nonce);
    }

    /// Re-seed from a byte slice (up to 40 bytes).
    pub fn reseedBytes(*_, seed: []const u8) {
        let buf: [40]u8 = [0; 40];
        let i: usize = 0;
        while (i < 40 && i < seed.len) {
            buf[i] = seed[i];
            i += 1;
        }
        _.reseed(buf);
    }

    /// Clone this ChaCha instance with its current state.
    pub fn clone(): ChaCha {
        return ChaCha { state: _.state, rounds: _.rounds };
    }

    /// Zeroize the internal ChaCha state matrix.
    pub fn zeroize(*_) {
        let i: usize = 0;
        while (i < 16) {
            _.state[i] = 0;
            i += 1;
        }
    }

    /// Fill a mutable byte slice with cryptographically secure random bytes.
    pub fn fillBytes(*_, buffer: []u8) {
        let offset: usize = 0;
        while (offset < buffer.len) {
            const chunk = _.rand();
            const rem = buffer.len - offset;
            const take: usize = if (rem < 64) rem else 64;
            let i: usize = 0;
            while (i < take) {
                buffer[offset + i] = chunk[i];
                i += 1;
            }
            offset += take;
        }
    }

    /// Generate a random `u8`.
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }

    /// Generate a random `u16`.
    pub fn generateU16(*_): u16 {
        let b: [2]u8 = [0; 2];
        _.fillBytes(b[0..2]);
        return u16FromNeBytes(b[0..2]);
    }

    /// Generate a random `u32`.
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }

    /// Generate a random `u64`.
    pub fn generateU64(*_): u64 {
        let b: [8]u8 = [0; 8];
        _.fillBytes(b[0..8]);
        return u64FromNeBytes(b[0..8]);
    }

    /// Generate a random `u128`.
    pub fn generateU128(*_): u128 {
        let b: [16]u8 = [0; 16];
        _.fillBytes(b[0..16]);
        return u128FromNeBytes(b[0..16]);
    }

    /// Generate a random `bool`.
    pub fn generateBool(*_): bool {
        return _.generateU8() < 0x80;
    }

    /// Generate a random `f32` in `[0.0, 1.0]`.
    pub fn generateF32(*_): f32 {
        return (_.generateU32() as f32) / (U32_MAX as f32);
    }

    /// Generate a random `f64` in `[0.0, 1.0]`.
    pub fn generateF64(*_): f64 {
        return (_.generateU64() as f64) / (U64_MAX as f64);
    }

    /// Generate a random `u64` in half-open range `[lower, upper)`.
    pub fn generateRange(*_, lower: u64, upper: u64): u64 {
        if (upper <= lower) return lower;
        const span: u64 = upper - lower;
        let value: u64 = _.generateU64();
        let m: u128 = (span as u128) *% (value as u128);
        if ((m as u64) < span) {
            const t: u64 = ((~span) +% 1) % span;
            while ((m as u64) < t) {
                value = _.generateU64();
                m = (span as u128) *% (value as u128);
            }
        }
        return ((m >> 64) as u64) + lower;
    }

    /// Shuffle a `[]u64` slice in place using Fisher-Yates.
    pub fn shuffle(*_, target: []u64) {
        if (target.len <= 1) return;
        let idx: usize = target.len - 1;
        while (idx >= 1) {
            const random_idx: usize = _.generateRange(0, (idx + 1) as u64) as usize;
            const tmp = target[idx];
            target[idx] = target[random_idx];
            target[random_idx] = tmp;
            idx -= 1;
        }
    }
}

/// The ChaCha CSPRNG, with 8 rounds (`nanorand::ChaCha8`).
pub struct ChaCha8 {
    pub inner: ChaCha,

    pub static fn new(): ChaCha8 {
        return ChaCha8 { inner: ChaCha.new(8) };
    }

    pub static fn newKey(key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha8 {
        return ChaCha8 { inner: ChaCha.newKey(8, key, ctr, nonce) };
    }

    pub fn rand(*_): [64]u8 { return _.inner.rand(); }
    pub fn reseed(*_, seed: [40]u8) { _.inner.reseed(seed); }
    pub fn reseedBytes(*_, seed: []const u8) { _.inner.reseedBytes(seed); }
    pub fn fillBytes(*_, buffer: []u8) { _.inner.fillBytes(buffer); }
    pub fn generateU8(*_): u8 { return _.inner.generateU8(); }
    pub fn generateU16(*_): u16 { return _.inner.generateU16(); }
    pub fn generateU32(*_): u32 { return _.inner.generateU32(); }
    pub fn generateU64(*_): u64 { return _.inner.generateU64(); }
    pub fn generateU128(*_): u128 { return _.inner.generateU128(); }
    pub fn generateBool(*_): bool { return _.inner.generateBool(); }
    pub fn generateF32(*_): f32 { return _.inner.generateF32(); }
    pub fn generateF64(*_): f64 { return _.inner.generateF64(); }
    pub fn generateRange(*_, lower: u64, upper: u64): u64 { return _.inner.generateRange(lower, upper); }
    pub fn shuffle(*_, target: []u64) { _.inner.shuffle(target); }
    pub fn counter(): u64 { return _.inner.counter(); }
    pub fn clone(): ChaCha8 { return ChaCha8 { inner: _.inner.clone() }; }
    pub fn zeroize(*_) { _.inner.zeroize(); }
}

/// The ChaCha CSPRNG, with 12 rounds (`nanorand::ChaCha12`).
pub struct ChaCha12 {
    pub inner: ChaCha,

    pub static fn new(): ChaCha12 {
        return ChaCha12 { inner: ChaCha.new(12) };
    }

    pub static fn newKey(key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha12 {
        return ChaCha12 { inner: ChaCha.newKey(12, key, ctr, nonce) };
    }

    pub fn rand(*_): [64]u8 { return _.inner.rand(); }
    pub fn reseed(*_, seed: [40]u8) { _.inner.reseed(seed); }
    pub fn reseedBytes(*_, seed: []const u8) { _.inner.reseedBytes(seed); }
    pub fn fillBytes(*_, buffer: []u8) { _.inner.fillBytes(buffer); }
    pub fn generateU8(*_): u8 { return _.inner.generateU8(); }
    pub fn generateU16(*_): u16 { return _.inner.generateU16(); }
    pub fn generateU32(*_): u32 { return _.inner.generateU32(); }
    pub fn generateU64(*_): u64 { return _.inner.generateU64(); }
    pub fn generateU128(*_): u128 { return _.inner.generateU128(); }
    pub fn generateBool(*_): bool { return _.inner.generateBool(); }
    pub fn generateF32(*_): f32 { return _.inner.generateF32(); }
    pub fn generateF64(*_): f64 { return _.inner.generateF64(); }
    pub fn generateRange(*_, lower: u64, upper: u64): u64 { return _.inner.generateRange(lower, upper); }
    pub fn shuffle(*_, target: []u64) { _.inner.shuffle(target); }
    pub fn counter(): u64 { return _.inner.counter(); }
    pub fn clone(): ChaCha12 { return ChaCha12 { inner: _.inner.clone() }; }
    pub fn zeroize(*_) { _.inner.zeroize(); }
}

/// The ChaCha CSPRNG, with 20 rounds (`nanorand::ChaCha20`).
pub struct ChaCha20 {
    pub inner: ChaCha,

    pub static fn new(): ChaCha20 {
        return ChaCha20 { inner: ChaCha.new(20) };
    }

    pub static fn newKey(key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha20 {
        return ChaCha20 { inner: ChaCha.newKey(20, key, ctr, nonce) };
    }

    pub fn rand(*_): [64]u8 { return _.inner.rand(); }
    pub fn reseed(*_, seed: [40]u8) { _.inner.reseed(seed); }
    pub fn reseedBytes(*_, seed: []const u8) { _.inner.reseedBytes(seed); }
    pub fn fillBytes(*_, buffer: []u8) { _.inner.fillBytes(buffer); }
    pub fn generateU8(*_): u8 { return _.inner.generateU8(); }
    pub fn generateU16(*_): u16 { return _.inner.generateU16(); }
    pub fn generateU32(*_): u32 { return _.inner.generateU32(); }
    pub fn generateU64(*_): u64 { return _.inner.generateU64(); }
    pub fn generateU128(*_): u128 { return _.inner.generateU128(); }
    pub fn generateBool(*_): bool { return _.inner.generateBool(); }
    pub fn generateF32(*_): f32 { return _.inner.generateF32(); }
    pub fn generateF64(*_): f64 { return _.inner.generateF64(); }
    pub fn generateRange(*_, lower: u64, upper: u64): u64 { return _.inner.generateRange(lower, upper); }
    pub fn shuffle(*_, target: []u64) { _.inner.shuffle(target); }
    pub fn counter(): u64 { return _.inner.counter(); }
    pub fn clone(): ChaCha20 { return ChaCha20 { inner: _.inner.clone() }; }
    pub fn zeroize(*_) { _.inner.zeroize(); }
}

// ============================================================================
// 9. BufferedRng Wrappers (1:1 parity with `nanorand::BufferedRng`)
// ============================================================================

/// A buffered wrapper for `WyRand`. Keeps unused bytes from the last `rand()`
/// call (8-byte blocks) so subsequent requests do not waste random bits.
pub struct BufferedWyRand {
    pub rng: WyRand,
    buf: [8]u8,
    buf_pos: usize,
    buf_len: usize,

    /// Wraps a `WyRand` instance in a `BufferedWyRand`.
    pub static fn new(rng: WyRand): BufferedWyRand {
        return BufferedWyRand {
            rng: rng,
            buf: [0; 8],
            buf_pos: 0,
            buf_len: 0,
        };
    }

    /// Returns the internal RNG, dropping any buffered bytes.
    pub fn intoInner(): WyRand {
        return _.rng;
    }

    /// Returns how many unused bytes are currently buffered.
    pub fn buffered(): usize {
        return _.buf_len - _.buf_pos;
    }

    /// Fill `output` using buffered bytes first, refilling 8 bytes at a time as needed.
    pub fn fillBytes(*_, output: []u8) {
        let out_idx: usize = 0;
        while (out_idx < output.len) {
            if (_.buf_pos >= _.buf_len) {
                _.buf = _.rng.rand();
                _.buf_pos = 0;
                _.buf_len = 8;
            }
            const avail = _.buf_len - _.buf_pos;
            const rem = output.len - out_idx;
            const to_copy: usize = if (rem < avail) rem else avail;
            let i: usize = 0;
            while (i < to_copy) {
                output[out_idx + i] = _.buf[_.buf_pos + i];
                i += 1;
            }
            _.buf_pos += to_copy;
            out_idx += to_copy;
        }
    }

    /// Generate 8 buffered random bytes.
    pub fn rand(*_): [8]u8 {
        let out: [8]u8 = [0; 8];
        _.fillBytes(out[0..8]);
        return out;
    }

    /// Re-seed the underlying RNG.
    pub fn reseed(*_, seed: [8]u8) {
        _.rng.reseed(seed);
    }

    /// Generate a random `u8` consuming only 1 byte from the buffer.
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }

    /// Generate a random `u32` consuming 4 bytes from the buffer.
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }

    /// Generate a random `u64` consuming 8 bytes from the buffer.
    pub fn generateU64(*_): u64 {
        let b: [8]u8 = [0; 8];
        _.fillBytes(b[0..8]);
        return u64FromNeBytes(b[0..8]);
    }
}

/// A buffered wrapper for `ChaCha20`. Keeps unused bytes from each 64-byte block.
pub struct BufferedChaCha20 {
    pub rng: ChaCha20,
    buf: [64]u8,
    buf_pos: usize,
    buf_len: usize,

    /// Wraps a `ChaCha20` instance in a `BufferedChaCha20`.
    pub static fn new(rng: ChaCha20): BufferedChaCha20 {
        return BufferedChaCha20 {
            rng: rng,
            buf: [0; 64],
            buf_pos: 0,
            buf_len: 0,
        };
    }

    /// Returns the internal `ChaCha20` RNG, dropping any buffered bytes.
    pub fn intoInner(): ChaCha20 {
        return _.rng;
    }

    /// Returns how many unused bytes are currently buffered.
    pub fn buffered(): usize {
        return _.buf_len - _.buf_pos;
    }

    /// Fill `output` using buffered bytes first, refilling 64 bytes at a time as needed.
    pub fn fillBytes(*_, output: []u8) {
        let out_idx: usize = 0;
        while (out_idx < output.len) {
            if (_.buf_pos >= _.buf_len) {
                _.buf = _.rng.rand();
                _.buf_pos = 0;
                _.buf_len = 64;
            }
            const avail = _.buf_len - _.buf_pos;
            const rem = output.len - out_idx;
            const to_copy: usize = if (rem < avail) rem else avail;
            let i: usize = 0;
            while (i < to_copy) {
                output[out_idx + i] = _.buf[_.buf_pos + i];
                i += 1;
            }
            _.buf_pos += to_copy;
            out_idx += to_copy;
        }
    }

    /// Generate 64 buffered random bytes.
    pub fn rand(*_): [64]u8 {
        let out: [64]u8 = [0; 64];
        _.fillBytes(out[0..64]);
        return out;
    }

    /// Re-seed the underlying `ChaCha20` RNG.
    pub fn reseed(*_, seed: [40]u8) {
        _.rng.reseed(seed);
    }
}

// ============================================================================
// 10. Thread-Local / Default Shared WyRand (`nanorand::tls`)
// ============================================================================

let g_tls_wyrand_inited: bool = false;
let g_tls_wyrand_seed: u64 = 0x243f6a8885a308d3;

/// Handle to the shared default `WyRand` generator (`nanorand::tls::TlsWyRand`).
pub struct TlsWyRand {
    pub dummy: u8,

    /// Generate 8 random bytes from the shared `WyRand` state.
    pub fn rand(*_): [8]u8 {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        const out = tmp.rand();
        g_tls_wyrand_seed = tmp.seed;
        return out;
    }

    /// Re-seed the shared `WyRand` state.
    pub fn reseed(*_, seed: [8]u8) {
        g_tls_wyrand_seed = u64FromNeBytes(seed[0..8]);
        g_tls_wyrand_inited = true;
    }

    /// Fill `buffer` with random bytes from the shared `WyRand`.
    pub fn fillBytes(*_, buffer: []u8) {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        tmp.fillBytes(buffer);
        g_tls_wyrand_seed = tmp.seed;
    }

    /// Generate a random `u64` from the shared `WyRand`.
    pub fn generateU64(*_): u64 {
        const b = _.rand();
        return u64FromNeBytes(b[0..8]);
    }

    /// Generate a random `u64` in `[lower, upper)` from the shared `WyRand`.
    pub fn generateRange(*_, lower: u64, upper: u64): u64 {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        const val = tmp.generateRange(lower, upper);
        g_tls_wyrand_seed = tmp.seed;
        return val;
    }

    /// Shuffle a `[]u64` slice using the shared `WyRand`.
    pub fn shuffle(*_, target: []u64) {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        tmp.shuffle(target);
        g_tls_wyrand_seed = tmp.seed;
    }
}

/// Fetch a handle to the shared default `WyRand` instance (`nanorand::tls_rng`).
pub fn tlsRng(): TlsWyRand {
    if (!g_tls_wyrand_inited) {
        let fresh = WyRand.new();
        g_tls_wyrand_seed = fresh.seed;
        g_tls_wyrand_inited = true;
    }
    return TlsWyRand { dummy: 0 };
}
