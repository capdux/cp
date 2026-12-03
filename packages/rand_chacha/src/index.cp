// Source: crates.io/rand_chacha, crates.io/ppv-lite86 (https://github.com/rust-random/rand)
// packages/rand_chacha/src/index.cp
// 1:1 pure CP port of crates.io:rand_chacha 0.9.0 (lib.rs, chacha.rs, guts.rs).
// Zero-allocation RFC 8439 ChaCha8 / ChaCha12 / ChaCha20 core block & CSPRNG.

/// The ChaCha random number generators.
///
/// These are native CP implementations of RNGs derived from the
/// ChaCha stream ciphers by Daniel J. Bernstein.
///
/// ## Generators
///
/// This module provides 8-, 12- and 20-round variants of generators via a "core"
/// implementation (of `BlockRngCore`), each with an associated "RNG" type
/// (implementing `RngCore`, `SeedableRng`, and `CryptoRng`).
///
/// These generators are all deterministic and portable, with testing against
/// official RFC 8439 / draft-nir-cfrg-chacha20-poly1305 reference vectors.
///
/// ## Cryptographic (secure) usage
///
/// Where secure unpredictable generators are required, it is suggested to use
/// `ChaCha12Rng` or `ChaCha20Rng` seeded from a cryptographically secure source.

// ============================================================================
// Constants (guts.rs & chacha.rs)
// ============================================================================

/// Number of 32-bit words per ChaCha block (fixed by algorithm definition).
pub const BLOCK: usize = 16;

/// Number of 32-bit words per ChaCha block as `u64`.
pub const BLOCK64: u64 = 16;

/// Base-2 logarithm of the number of blocks generated per wide refill.
pub const LOG2_BUFBLOCKS: u64 = 2;

/// Number of ChaCha blocks generated per wide refill (`1 << LOG2_BUFBLOCKS = 4`).
pub const BUFBLOCKS: u64 = 4;

/// Total number of `u32` words in a 4-block wide refill buffer (`64`).
pub const BUFSZ64: u64 = 64;

/// Total number of `u32` words in a 4-block wide refill buffer as `usize` (`64`).
pub const BUFSZ: usize = 64;

/// Number of blocks in the `BlockRng` output buffer (must stay consistent with `Array64`).
pub const BUF_BLOCKS: u8 = 4;

/// Number of 32-bit words per ChaCha block as `u8`.
pub const BLOCK_WORDS: u8 = 16;

/// Stream parameter selector for the 64-bit block counter (words 0..2 of row `d`).
pub const STREAM_PARAM_BLOCK: u32 = 0;

/// Stream parameter selector for the 64-bit stream/nonce identifier (words 2..4 of row `d`).
pub const STREAM_PARAM_NONCE: u32 = 1;

/// RFC 8439 ChaCha constant word 0: `"expa"` (`0x61707865`).
pub const CHACHA_CONST_0: u32 = 0x61707865;
/// RFC 8439 ChaCha constant word 1: `"nd 3"` (`0x3320646E`).
pub const CHACHA_CONST_1: u32 = 0x3320646E;
/// RFC 8439 ChaCha constant word 2: `"2-by"` (`0x79622D32`).
pub const CHACHA_CONST_2: u32 = 0x79622D32;
/// RFC 8439 ChaCha constant word 3: `"te k"` (`0x6B206574`).
pub const CHACHA_CONST_3: u32 = 0x6B206574;

/// Feature-gated std marker mirroring `#[cfg(feature = "std")]`.
@cfg(feature = "std")
pub const RAND_CHACHA_HAS_STD: bool = true;

/// Feature-gated serde marker mirroring `#[cfg(feature = "serde")]`.
@cfg(feature = "serde")
pub const RAND_CHACHA_HAS_SERDE: bool = true;

// ============================================================================
// Core Traits (rand_core parity)
// ============================================================================

/// Core random number generation trait mirroring `rand_core::RngCore`.
///
/// Implementors provide unbounded 32-bit, 64-bit, and byte-slice random output.
pub trait RngCore {
    /// Return the next random `u32`.
    pub fn next_u32(*_): u32;

    /// Return the next random `u64`.
    pub fn next_u64(*_): u64;

    /// Fill `dest` with random bytes.
    pub fn fill_bytes(*_, dest: []u8);
}

/// Seedable random number generator trait mirroring `rand_core::SeedableRng`.
///
/// Generators implementing this trait can be constructed deterministically from
/// a 256-bit (`[32]u8`) seed or a 64-bit integer seed.
pub trait SeedableRng {
    /// Create a new PRNG using the given 32-byte seed.
    pub static fn from_seed(seed: [32]u8): Self;

    /// Create a new PRNG using a `u64` seed expanded via PCG32 (matching `rand_core`).
    pub static fn seed_from_u64(state: u64): Self;
}

/// Block-based random number generator core trait mirroring `rand_core::block::BlockRngCore`.
///
/// Generates a full `Array64` (64 `u32` words = 256 bytes = 4 ChaCha blocks) per call.
pub trait BlockRngCore {
    /// Generate the next 64 `u32` words into `results`.
    pub fn generate(*_, results: *Array64);
}

/// Marker trait indicating that an RNG is considered cryptographically secure
/// (mirroring `rand_core::CryptoRng`).
pub trait CryptoRng {
    /// Returns `true` to confirm cryptographic security marker conformance.
    pub fn is_crypto_rng(): bool;
}

/// Marker trait indicating that a `BlockRngCore` is considered cryptographically secure
/// (mirroring `rand_core::block::CryptoBlockRng`).
pub trait CryptoBlockRng {
    /// Returns `true` to confirm cryptographic block core conformance.
    pub fn is_crypto_block_rng(): bool;
}

// ============================================================================
// Low-level Bit & Little-Endian Arithmetic Helpers
// ============================================================================

fn crAdd32(a: u32, b: u32): u32 {
    return (((a as u64) + (b as u64)) & (0xFFFFFFFF as u64)) as u32;
}

fn crAdd64(a: u64, b: u64): u64 {
    return a +% b;
}

fn crSub64(a: u64, b: u64): u64 {
    return a -% b;
}

fn crRotl32(x: u32, bits: u32): u32 {
    const s1 = bits as u5;
    const s2 = ((32 as u32) - bits) as u5;
    return (x << s1) | (x >> s2);
}

fn crRotr32(x: u32, bits: u32): u32 {
    const s1 = bits as u5;
    const s2 = ((32 as u32) - bits) as u5;
    return (x >> s1) | (x << s2);
}

fn crReadLe32(data: []const u8, offset: usize): u32 {
    let v: u32 = data[offset + 0] as u32;
    v = v | ((data[offset + 1] as u32) << (8 as u5));
    v = v | ((data[offset + 2] as u32) << (16 as u5));
    v = v | ((data[offset + 3] as u32) << (24 as u5));
    return v;
}

fn crWriteLe32(out: []u8, offset: usize, v: u32) {
    out[offset + 0] = (v & (0xFF as u32)) as u8;
    out[offset + 1] = ((v >> (8 as u5)) & (0xFF as u32)) as u8;
    out[offset + 2] = ((v >> (16 as u5)) & (0xFF as u32)) as u8;
    out[offset + 3] = ((v >> (24 as u5)) & (0xFF as u32)) as u8;
}

/// Expand a `u64` into a `[32]u8` seed using the PCG32 algorithm from `rand_core::SeedableRng::seed_from_u64`.
fn pcg32SeedFromU64(initial_state: u64): [32]u8 {
    let state: u64 = initial_state;
    let seed: [32]u8 = [0 as u8; 32];
    const MUL: u64 = 6364136223846793005 as u64;
    const INC: u64 = 11634580027462260723 as u64;

    let i: usize = 0;
    while (i < 8) : (i += 1) {
        state = (state *% MUL) +% INC;
        const xorshifted: u32 = (((state >> (18 as u6)) ^ state) >> (27 as u6)) as u32;
        const rot: u32 = (state >> (59 as u6)) as u32;
        const word: u32 = if (rot == (0 as u32)) xorshifted else crRotr32(xorshifted, rot);
        crWriteLe32(seed[0..32], i * 4, word);
    }
    return seed;
}

/// Expand a `u64` into a legacy `[32]u8` seed (little-endian in bytes `0..8`, zeros in `8..32`).
fn legacySeedFromU64(seed: u64): [32]u8 {
    let raw: [32]u8 = [0 as u8; 32];
    raw[0] = (seed & (0xFF as u64)) as u8;
    raw[1] = ((seed >> (8 as u6)) & (0xFF as u64)) as u8;
    raw[2] = ((seed >> (16 as u6)) & (0xFF as u64)) as u8;
    raw[3] = ((seed >> (24 as u6)) & (0xFF as u64)) as u8;
    raw[4] = ((seed >> (32 as u6)) & (0xFF as u64)) as u8;
    raw[5] = ((seed >> (40 as u6)) & (0xFF as u64)) as u8;
    raw[6] = ((seed >> (48 as u6)) & (0xFF as u64)) as u8;
    raw[7] = ((seed >> (56 as u6)) & (0xFF as u64)) as u8;
    return raw;
}

// ============================================================================
// RFC 8439 Single-Block Quarter Round & Core Function (Backward-Compatible)
// ============================================================================

fn crQuarterRound(st: []u32, a: usize, b: usize, c: usize, d: usize) {
    let va = st[a];
    let vb = st[b];
    let vc = st[c];
    let vd = st[d];

    va = crAdd32(va, vb);
    vd = crRotl32(vd ^ va, 16 as u32);

    vc = crAdd32(vc, vd);
    vb = crRotl32(vb ^ vc, 12 as u32);

    va = crAdd32(va, vb);
    vd = crRotl32(vd ^ va, 8 as u32);

    vc = crAdd32(vc, vd);
    vb = crRotl32(vb ^ vc, 7 as u32);

    st[a] = va;
    st[b] = vb;
    st[c] = vc;
    st[d] = vd;
}

/// RFC 8439 ChaCha core block function supporting ChaCha8 (`rounds = 8`),
/// ChaCha12 (`rounds = 12`), and ChaCha20 (`rounds = 20`).
/// Writes 64 little-endian keystream bytes into `out[0..64]`. No-op if `out.len < 64`.
pub fn chachaBlock(key: [8]u32, counter: u32, nonce: [3]u32, rounds: u32, out: []u8) {
    if (out.len < 64) {
        return;
    }

    let initial: [16]u32 = undefined;
    // RFC 8439 constants: "expand 32-byte k"
    initial[0] = CHACHA_CONST_0;
    initial[1] = CHACHA_CONST_1;
    initial[2] = CHACHA_CONST_2;
    initial[3] = CHACHA_CONST_3;

    let ki: usize = 0;
    while (ki < 8) {
        initial[4 + ki] = key[ki];
        ki += 1;
    }
    initial[12] = counter;
    initial[13] = nonce[0];
    initial[14] = nonce[1];
    initial[15] = nonce[2];

    let work: [16]u32 = undefined;
    let wi: usize = 0;
    while (wi < 16) {
        work[wi] = initial[wi];
        wi += 1;
    }

    const doubleRounds = rounds / (2 as u32);
    let r: u32 = 0 as u32;
    while (r < doubleRounds) {
        // Column rounds
        crQuarterRound(work[0..16], 0, 4, 8, 12);
        crQuarterRound(work[0..16], 1, 5, 9, 13);
        crQuarterRound(work[0..16], 2, 6, 10, 14);
        crQuarterRound(work[0..16], 3, 7, 11, 15);
        // Diagonal rounds
        crQuarterRound(work[0..16], 0, 5, 10, 15);
        crQuarterRound(work[0..16], 1, 6, 11, 12);
        crQuarterRound(work[0..16], 2, 7, 8, 13);
        crQuarterRound(work[0..16], 3, 4, 9, 14);
        r += 1 as u32;
    }

    let oi: usize = 0;
    while (oi < 16) {
        const word = crAdd32(work[oi], initial[oi]);
        crWriteLe32(out, oi * 4, word);
        oi += 1;
    }
}

// ============================================================================
// Portable 128-bit & 4x128-bit Vector Primitives (guts.rs / ppv-lite86 parity)
// ============================================================================

/// Portable 128-bit vector of four `u32` words mirroring `ppv_lite86::vec128_storage`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Vec128Storage {
    pub words: [4]u32,

    /// Construct a `Vec128Storage` from four `u32` words.
    pub static fn fromWords(w0: u32, w1: u32, w2: u32, w3: u32): Vec128Storage {
        return Vec128Storage{ words: [w0, w1, w2, w3] };
    }

    /// Construct a zero-initialized `Vec128Storage`.
    pub static fn zero(): Vec128Storage {
        return Vec128Storage{ words: [0 as u32, 0 as u32, 0 as u32, 0 as u32] };
    }

    /// Read 16 little-endian bytes into four `u32` lanes.
    pub static fn readLe(bytes: []const u8): Vec128Storage {
        return Vec128Storage{
            words: [
                crReadLe32(bytes, 0),
                crReadLe32(bytes, 4),
                crReadLe32(bytes, 8),
                crReadLe32(bytes, 12),
            ],
        };
    }

    /// Write all four `u32` lanes as 16 little-endian bytes.
    pub fn writeLe(out: []u8) {
        crWriteLe32(out, 0, _.words[0]);
        crWriteLe32(out, 4, _.words[1]);
        crWriteLe32(out, 8, _.words[2]);
        crWriteLe32(out, 12, _.words[3]);
    }

    /// Extract lane `idx` (`0..4`).
    pub fn extract(idx: u32): u32 {
        return _.words[idx as usize];
    }

    /// Return a copy with lane `idx` replaced by `val`.
    pub fn insert(val: u32, idx: u32): Vec128Storage {
        let out = _.words;
        out[idx as usize] = val;
        return Vec128Storage{ words: out };
    }

    /// Lane-wise wrapping 32-bit addition.
    pub fn add(rhs: Vec128Storage): Vec128Storage {
        return Vec128Storage{
            words: [
                crAdd32(_.words[0], rhs.words[0]),
                crAdd32(_.words[1], rhs.words[1]),
                crAdd32(_.words[2], rhs.words[2]),
                crAdd32(_.words[3], rhs.words[3]),
            ],
        };
    }

    /// Lane-wise bitwise XOR.
    pub fn xor(rhs: Vec128Storage): Vec128Storage {
        return Vec128Storage{
            words: [
                _.words[0] ^ rhs.words[0],
                _.words[1] ^ rhs.words[1],
                _.words[2] ^ rhs.words[2],
                _.words[3] ^ rhs.words[3],
            ],
        };
    }

    /// Rotate each 32-bit lane right by 16 bits (equivalent to left by 16).
    pub fn rotateEachWordRight16(): Vec128Storage {
        return Vec128Storage{
            words: [
                crRotr32(_.words[0], 16 as u32),
                crRotr32(_.words[1], 16 as u32),
                crRotr32(_.words[2], 16 as u32),
                crRotr32(_.words[3], 16 as u32),
            ],
        };
    }

    /// Rotate each 32-bit lane right by 20 bits (equivalent to left by 12).
    pub fn rotateEachWordRight20(): Vec128Storage {
        return Vec128Storage{
            words: [
                crRotr32(_.words[0], 20 as u32),
                crRotr32(_.words[1], 20 as u32),
                crRotr32(_.words[2], 20 as u32),
                crRotr32(_.words[3], 20 as u32),
            ],
        };
    }

    /// Rotate each 32-bit lane right by 24 bits (equivalent to left by 8).
    pub fn rotateEachWordRight24(): Vec128Storage {
        return Vec128Storage{
            words: [
                crRotr32(_.words[0], 24 as u32),
                crRotr32(_.words[1], 24 as u32),
                crRotr32(_.words[2], 24 as u32),
                crRotr32(_.words[3], 24 as u32),
            ],
        };
    }

    /// Rotate each 32-bit lane right by 25 bits (equivalent to left by 7).
    pub fn rotateEachWordRight25(): Vec128Storage {
        return Vec128Storage{
            words: [
                crRotr32(_.words[0], 25 as u32),
                crRotr32(_.words[1], 25 as u32),
                crRotr32(_.words[2], 25 as u32),
                crRotr32(_.words[3], 25 as u32),
            ],
        };
    }

    /// Permute lanes `[w0, w1, w2, w3]` -> `[w1, w2, w3, w0]` (matching `shuffle_lane_words3012`).
    pub fn shuffleLaneWords3012(): Vec128Storage {
        return Vec128Storage{
            words: [_.words[1], _.words[2], _.words[3], _.words[0]],
        };
    }

    /// Permute lanes `[w0, w1, w2, w3]` -> `[w2, w3, w0, w1]` (matching `shuffle_lane_words2301`).
    pub fn shuffleLaneWords2301(): Vec128Storage {
        return Vec128Storage{
            words: [_.words[2], _.words[3], _.words[0], _.words[1]],
        };
    }

    /// Permute lanes `[w0, w1, w2, w3]` -> `[w3, w0, w1, w2]` (matching `shuffle_lane_words1230`).
    pub fn shuffleLaneWords1230(): Vec128Storage {
        return Vec128Storage{
            words: [_.words[3], _.words[0], _.words[1], _.words[2]],
        };
    }
}

/// 4-way wide vector (`4 x Vec128Storage`) mirroring `Mach::u32x4x4` in `guts.rs`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Vec128x4 {
    pub lanes: [4]Vec128Storage,

    /// Construct from four 128-bit lanes.
    pub static fn fromLanes(l0: Vec128Storage, l1: Vec128Storage, l2: Vec128Storage, l3: Vec128Storage): Vec128x4 {
        return Vec128x4{ lanes: [l0, l1, l2, l3] };
    }

    /// Broadcast a single 128-bit vector across all 4 block lanes.
    pub static fn splat(v: Vec128Storage): Vec128x4 {
        return Vec128x4{ lanes: [v, v, v, v] };
    }

    /// Lane-wise wrapping addition across all 4 blocks.
    pub fn add(rhs: Vec128x4): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].add(rhs.lanes[0]),
                _.lanes[1].add(rhs.lanes[1]),
                _.lanes[2].add(rhs.lanes[2]),
                _.lanes[3].add(rhs.lanes[3]),
            ],
        };
    }

    /// Lane-wise XOR across all 4 blocks.
    pub fn xor(rhs: Vec128x4): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].xor(rhs.lanes[0]),
                _.lanes[1].xor(rhs.lanes[1]),
                _.lanes[2].xor(rhs.lanes[2]),
                _.lanes[3].xor(rhs.lanes[3]),
            ],
        };
    }

    /// Rotate each word right by 16 bits across all 4 blocks.
    pub fn rotateEachWordRight16(): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].rotateEachWordRight16(),
                _.lanes[1].rotateEachWordRight16(),
                _.lanes[2].rotateEachWordRight16(),
                _.lanes[3].rotateEachWordRight16(),
            ],
        };
    }

    /// Rotate each word right by 20 bits across all 4 blocks.
    pub fn rotateEachWordRight20(): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].rotateEachWordRight20(),
                _.lanes[1].rotateEachWordRight20(),
                _.lanes[2].rotateEachWordRight20(),
                _.lanes[3].rotateEachWordRight20(),
            ],
        };
    }

    /// Rotate each word right by 24 bits across all 4 blocks.
    pub fn rotateEachWordRight24(): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].rotateEachWordRight24(),
                _.lanes[1].rotateEachWordRight24(),
                _.lanes[2].rotateEachWordRight24(),
                _.lanes[3].rotateEachWordRight24(),
            ],
        };
    }

    /// Rotate each word right by 25 bits across all 4 blocks.
    pub fn rotateEachWordRight25(): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].rotateEachWordRight25(),
                _.lanes[1].rotateEachWordRight25(),
                _.lanes[2].rotateEachWordRight25(),
                _.lanes[3].rotateEachWordRight25(),
            ],
        };
    }

    /// Permute words within each block lane (`3012`).
    pub fn shuffleLaneWords3012(): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].shuffleLaneWords3012(),
                _.lanes[1].shuffleLaneWords3012(),
                _.lanes[2].shuffleLaneWords3012(),
                _.lanes[3].shuffleLaneWords3012(),
            ],
        };
    }

    /// Permute words within each block lane (`2301`).
    pub fn shuffleLaneWords2301(): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].shuffleLaneWords2301(),
                _.lanes[1].shuffleLaneWords2301(),
                _.lanes[2].shuffleLaneWords2301(),
                _.lanes[3].shuffleLaneWords2301(),
            ],
        };
    }

    /// Permute words within each block lane (`1230`).
    pub fn shuffleLaneWords1230(): Vec128x4 {
        return Vec128x4{
            lanes: [
                _.lanes[0].shuffleLaneWords1230(),
                _.lanes[1].shuffleLaneWords1230(),
                _.lanes[2].shuffleLaneWords1230(),
                _.lanes[3].shuffleLaneWords1230(),
            ],
        };
    }
}

/// Single-block 4-row ChaCha working state mirroring `guts::State<vec128_storage>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ChaChaState {
    pub a: Vec128Storage,
    pub b: Vec128Storage,
    pub c: Vec128Storage,
    pub d: Vec128Storage,

    /// Execute one quarter-round across all 4 columns (matching `guts::round`).
    pub fn round(): ChaChaState {
        let a = _.a.add(_.b);
        let d = _.d.xor(a).rotateEachWordRight16();
        let c = _.c.add(d);
        let b = _.b.xor(c).rotateEachWordRight20();
        let a2 = a.add(b);
        let d2 = d.xor(a2).rotateEachWordRight24();
        let c2 = c.add(d2);
        let b2 = b.xor(c2).rotateEachWordRight25();
        return ChaChaState{ a: a2, b: b2, c: c2, d: d2 };
    }

    /// Align diagonal elements into columns (matching `guts::diagonalize`).
    pub fn diagonalize(): ChaChaState {
        return ChaChaState{
            a: _.a,
            b: _.b.shuffleLaneWords3012(),
            c: _.c.shuffleLaneWords2301(),
            d: _.d.shuffleLaneWords1230(),
        };
    }

    /// Restore column alignment after a diagonal round (matching `guts::undiagonalize`).
    pub fn undiagonalize(): ChaChaState {
        return ChaChaState{
            a: _.a,
            b: _.b.shuffleLaneWords1230(),
            c: _.c.shuffleLaneWords2301(),
            d: _.d.shuffleLaneWords3012(),
        };
    }

    /// Execute one full double-round (column round + diagonal round).
    pub fn doubleRound(): ChaChaState {
        const col = _.round();
        return col.diagonalize().round().undiagonalize();
    }
}

/// 4-block parallel ChaCha working state mirroring `guts::State<Mach::u32x4x4>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ChaChaState4 {
    pub a: Vec128x4,
    pub b: Vec128x4,
    pub c: Vec128x4,
    pub d: Vec128x4,

    /// Execute one quarter-round in parallel across 4 blocks (matching `guts::round`).
    pub fn round(): ChaChaState4 {
        let a = _.a.add(_.b);
        let d = _.d.xor(a).rotateEachWordRight16();
        let c = _.c.add(d);
        let b = _.b.xor(c).rotateEachWordRight20();
        let a2 = a.add(b);
        let d2 = d.xor(a2).rotateEachWordRight24();
        let c2 = c.add(d2);
        let b2 = b.xor(c2).rotateEachWordRight25();
        return ChaChaState4{ a: a2, b: b2, c: c2, d: d2 };
    }

    /// Align diagonal elements into columns across all 4 blocks.
    pub fn diagonalize(): ChaChaState4 {
        return ChaChaState4{
            a: _.a,
            b: _.b.shuffleLaneWords3012(),
            c: _.c.shuffleLaneWords2301(),
            d: _.d.shuffleLaneWords1230(),
        };
    }

    /// Restore column alignment after a diagonal round across all 4 blocks.
    pub fn undiagonalize(): ChaChaState4 {
        return ChaChaState4{
            a: _.a,
            b: _.b.shuffleLaneWords1230(),
            c: _.c.shuffleLaneWords2301(),
            d: _.d.shuffleLaneWords3012(),
        };
    }

    /// Execute one full double-round across all 4 blocks.
    pub fn doubleRound(): ChaChaState4 {
        const col = _.round();
        return col.diagonalize().round().undiagonalize();
    }
}

// ============================================================================
// Low-Level ChaCha Engine (`guts::ChaCha`)
// ============================================================================

/// Increment the 64-bit little-endian block counter stored in words `[0, 1]` of `d0` by `i`.
fn addPos(d0: Vec128Storage, i: u64): Vec128Storage {
    const pos0: u64 = ((d0.extract(1 as u32) as u64) << (32 as u6)) | (d0.extract(0 as u32) as u64);
    const pos: u64 = crAdd64(pos0, i);
    return d0
        .insert((pos >> (32 as u6)) as u32, 1 as u32)
        .insert((pos & (0xFFFFFFFF as u64)) as u32, 0 as u32);
}

/// Build the 4 consecutive block counter vectors `d+0, d+1, d+2, d+3` (matching `guts::d0123`).
fn d0123(d0: Vec128Storage): Vec128x4 {
    const d1 = addPos(d0, 1 as u64);
    const d2 = addPos(d0, 2 as u64);
    const d3 = addPos(d0, 3 as u64);
    return Vec128x4.fromLanes(d0, d1, d2, d3);
}

/// Write a single 16-word ChaCha block (rows `a, b, c, d`) into `out[offset..offset+16]`.
fn writeBlockWords(out: []u32, offset: usize, a: Vec128Storage, b: Vec128Storage, c: Vec128Storage, d: Vec128Storage) {
    out[offset + 0] = a.words[0];
    out[offset + 1] = a.words[1];
    out[offset + 2] = a.words[2];
    out[offset + 3] = a.words[3];
    out[offset + 4] = b.words[0];
    out[offset + 5] = b.words[1];
    out[offset + 6] = b.words[2];
    out[offset + 7] = b.words[3];
    out[offset + 8] = c.words[0];
    out[offset + 9] = c.words[1];
    out[offset + 10] = c.words[2];
    out[offset + 11] = c.words[3];
    out[offset + 12] = d.words[0];
    out[offset + 13] = d.words[1];
    out[offset + 14] = d.words[2];
    out[offset + 15] = d.words[3];
}

/// Core ChaCha cipher state storing the 256-bit key (`b`, `c`) and 128-bit counter+stream (`d`).
/// Mirrors `rand_chacha::guts::ChaCha`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ChaCha {
    pub b: Vec128Storage,
    pub c: Vec128Storage,
    pub d: Vec128Storage,

    /// Initialize a `ChaCha` state from a 32-byte key and an 8- or 12-byte nonce
    /// (matching `guts::init_chacha`).
    pub static fn new(key: [32]u8, nonce: []const u8): ChaCha {
        const w1: u32 = if (nonce.len == 12) crReadLe32(nonce, 0) else (0 as u32);
        const w2: u32 = if (nonce.len >= 8) crReadLe32(nonce, nonce.len - 8) else (0 as u32);
        const w3: u32 = if (nonce.len >= 4) crReadLe32(nonce, nonce.len - 4) else (0 as u32);
        return ChaCha{
            b: Vec128Storage.readLe(key[0..16]),
            c: Vec128Storage.readLe(key[16..32]),
            d: Vec128Storage.fromWords(0 as u32, w1, w2, w3),
        };
    }

    /// Initialize an XChaCha state from a 32-byte key, 24-byte nonce, and double-round count
    /// (matching `guts::init_chacha_x`).
    pub static fn newX(key: [32]u8, nonce: [24]u8, drounds: u32): ChaCha {
        let state = ChaCha{
            b: Vec128Storage.readLe(key[0..16]),
            c: Vec128Storage.readLe(key[16..32]),
            d: Vec128Storage.readLe(nonce[0..16]),
        };
        const x = state.refillNarrowRounds(drounds);
        state.b = x.a;
        state.c = x.d;
        state.d = Vec128Storage.fromWords(
            0 as u32,
            0 as u32,
            crReadLe32(nonce[0..24], 16),
            crReadLe32(nonce[0..24], 20),
        );
        return state;
    }

    /// Single-block, rounds-only ChaCha permutation (matching `guts::refill_narrow_rounds`).
    pub fn refillNarrowRounds(drounds: u32): ChaChaState {
        const k = Vec128Storage.fromWords(CHACHA_CONST_0, CHACHA_CONST_1, CHACHA_CONST_2, CHACHA_CONST_3);
        let x = ChaChaState{
            a: k,
            b: _.b,
            c: _.c,
            d: _.d,
        };
        let r: u32 = 0 as u32;
        while (r < drounds) : (r += 1 as u32) {
            x = x.doubleRound();
        }
        return x;
    }

    /// Produce 4 consecutive 16-word blocks (64 `u32` words) of output and advance the
    /// 64-bit block counter by 4 (matching `guts::ChaCha::refill4`).
    pub fn refill4(*_, drounds: u32, out: []u32) {
        if (out.len < BUFSZ) {
            return;
        }
        const k = Vec128Storage.fromWords(CHACHA_CONST_0, CHACHA_CONST_1, CHACHA_CONST_2, CHACHA_CONST_3);
        const kk = Vec128x4.splat(k);
        const sb = Vec128x4.splat(_.b);
        const sc = Vec128x4.splat(_.c);
        const sd = d0123(_.d);

        let x = ChaChaState4{
            a: kk,
            b: sb,
            c: sc,
            d: sd,
        };
        let r: u32 = 0 as u32;
        while (r < drounds) : (r += 1 as u32) {
            x = x.doubleRound();
        }

        const fa = x.a.add(kk);
        const fb = x.b.add(sb);
        const fc = x.c.add(sc);
        const fd = x.d.add(sd);

        writeBlockWords(out, 0, fa.lanes[0], fb.lanes[0], fc.lanes[0], fd.lanes[0]);
        writeBlockWords(out, 16, fa.lanes[1], fb.lanes[1], fc.lanes[1], fd.lanes[1]);
        writeBlockWords(out, 32, fa.lanes[2], fb.lanes[2], fc.lanes[2], fd.lanes[2]);
        writeBlockWords(out, 48, fa.lanes[3], fb.lanes[3], fc.lanes[3], fd.lanes[3]);

        _.d = addPos(_.d, 4 as u64);
    }

    /// Set a 64-bit stream parameter (`STREAM_PARAM_BLOCK` or `STREAM_PARAM_NONCE`).
    pub fn setStreamParam(*_, param: u32, value: u64) {
        const lo_idx: u32 = param << (1 as u5);
        const hi_idx: u32 = lo_idx | (1 as u32);
        const d1: Vec128Storage = _.d.insert((value >> (32 as u6)) as u32, hi_idx);
        _.d = d1.insert((value & (0xFFFFFFFF as u64)) as u32, lo_idx);
    }

    /// Get a 64-bit stream parameter (`STREAM_PARAM_BLOCK` or `STREAM_PARAM_NONCE`).
    pub fn getStreamParam(param: u32): u64 {
        const lo_idx: u32 = param << (1 as u5);
        const hi_idx: u32 = lo_idx | (1 as u32);
        const hi: u64 = _.d.extract(hi_idx) as u64;
        const lo: u64 = _.d.extract(lo_idx) as u64;
        return (hi << (32 as u6)) | lo;
    }

    /// Set the 64-bit block counter position.
    pub fn set_block_pos(*_, value: u64) {
        _.setStreamParam(STREAM_PARAM_BLOCK, value);
    }

    /// Get the current 64-bit block counter position.
    pub fn get_block_pos(): u64 {
        return _.getStreamParam(STREAM_PARAM_BLOCK);
    }

    /// Set the 64-bit stream/nonce identifier.
    pub fn set_nonce(*_, value: u64) {
        _.setStreamParam(STREAM_PARAM_NONCE, value);
    }

    /// Get the current 64-bit stream/nonce identifier.
    pub fn get_nonce(): u64 {
        return _.getStreamParam(STREAM_PARAM_NONCE);
    }

    /// Recover the 32-byte seed (key) in little-endian byte order.
    pub fn get_seed(): [32]u8 {
        let key: [32]u8 = [0 as u8; 32];
        _.b.writeLe(key[0..16]);
        _.c.writeLe(key[16..32]);
        return key;
    }
}

// ============================================================================
// Fixed 64-Word Output Buffer (`Array64<u32>`)
// ============================================================================

/// Fixed-size 64-word (`256`-byte) output buffer for 4-block ChaCha generation.
/// Mirrors `rand_chacha::chacha::Array64<u32>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Array64 {
    pub data: [64]u32,

    /// Create a zero-initialized `Array64`.
    pub static fn default(): Array64 {
        return Array64{ data: [0 as u32; 64] };
    }

    /// Return the number of `u32` words (`64`).
    pub fn len(): usize {
        return 64;
    }

    /// Read the word at `index`.
    pub fn get(index: usize): u32 {
        return _.data[index];
    }

    /// Write `val` at `index`.
    pub fn set(*_, index: usize, val: u32) {
        _.data[index] = val;
    }
}

// ============================================================================
// BlockRng Buffered Word-Stream Engine (mirrors `rand_core::block::BlockRng`)
// ============================================================================

/// Shared helper to compute the 68-bit word position from `block_end` and buffer `index`.
fn computeWordPos(buf_end_block: u64, index: usize): u128 {
    const buf_start_block: u64 = crSub64(buf_end_block, BUF_BLOCKS as u64);
    const buf_offset_words: u64 = index as u64;
    const blocks_part: u64 = buf_offset_words / (BLOCK_WORDS as u64);
    const words_part: u64 = buf_offset_words % (BLOCK_WORDS as u64);
    const pos_block: u64 = crAdd64(buf_start_block, blocks_part);
    const pos_block_words: u128 = (pos_block as u128) * (BLOCK_WORDS as u128);
    return pos_block_words + (words_part as u128);
}

/// Shared helper to consume bytes from a 64-word `Array64` buffer, refilling via `ChaCha::refill4`.
fn blockRngFillBytes(state: *ChaCha, drounds: u32, results: *Array64, index: *usize, dest: []u8) {
    let off: usize = 0;
    while (off < dest.len) {
        if (index.* >= BUFSZ) {
            state.refill4(drounds, results.data[0..64]);
            index.* = 0;
        }
        const word = results.data[index.*];
        index.* += 1;
        const remaining = dest.len - off;
        if (remaining >= 4) {
            crWriteLe32(dest, off, word);
            off += 4;
        } else {
            let tmp: [4]u8 = [0 as u8; 4];
            crWriteLe32(tmp[0..4], 0, word);
            let k: usize = 0;
            while (k < remaining) : (k += 1) {
                dest[off + k] = tmp[k];
            }
            off += remaining;
        }
    }
}

/// Shared helper to read the next `u32` from a 64-word `Array64` buffer.
fn blockRngNextU32(state: *ChaCha, drounds: u32, results: *Array64, index: *usize): u32 {
    if (index.* >= BUFSZ) {
        state.refill4(drounds, results.data[0..64]);
        index.* = 0;
    }
    const val = results.data[index.*];
    index.* += 1;
    return val;
}

/// Shared helper to read the next `u64` from a 64-word `Array64` buffer.
fn blockRngNextU64(state: *ChaCha, drounds: u32, results: *Array64, index: *usize): u64 {
    const lo: u64 = blockRngNextU32(state, drounds, results, index) as u64;
    const hi: u64 = blockRngNextU32(state, drounds, results, index) as u64;
    return (hi << (32 as u6)) | lo;
}

// ============================================================================
// Macro Expansion of Rust `macro_rules! chacha_impl!`
// Variants:
//   1. ChaCha20Core / ChaCha20Rng (10 double rounds = 20 rounds, abstract20)
//   2. ChaCha12Core / ChaCha12Rng ( 6 double rounds = 12 rounds, abstract12)
//   3. ChaCha8Core  / ChaCha8Rng  ( 4 double rounds =  8 rounds, abstract8)
// ============================================================================

// ----------------------------------------------------------------------------
// 1. ChaCha20 (20 rounds = 10 double rounds)
// ----------------------------------------------------------------------------

/// ChaCha with 20 rounds (low-level `BlockRngCore` implementation).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ChaCha20Core {
    pub state: ChaCha,
}

impl BlockRngCore for ChaCha20Core {
    pub fn generate(*_, results: *Array64) {
        _.state.refill4(10 as u32, results.data[0..64]);
    }
}

impl SeedableRng for ChaCha20Core {
    pub static fn from_seed(seed: [32]u8): ChaCha20Core {
        const zero_nonce: [8]u8 = [0 as u8; 8];
        return ChaCha20Core{
            state: ChaCha.new(seed, zero_nonce[0..8]),
        };
    }

    pub static fn seed_from_u64(state: u64): ChaCha20Core {
        return ChaCha20Core.from_seed(pcg32SeedFromU64(state));
    }
}

impl CryptoBlockRng for ChaCha20Core {
    pub fn is_crypto_block_rng(): bool {
        return true;
    }
}

/// Abstract semver-stable state of a `ChaCha20Rng` stream (mirrors `mod abstract20`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AbstractChaCha20Rng {
    pub seed: [32]u8,
    pub stream: u64,
    pub word_pos: u128,

    /// Construct an abstract snapshot from a concrete `ChaCha20Rng`.
    pub static fn fromRng(r: ChaCha20Rng): AbstractChaCha20Rng {
        return AbstractChaCha20Rng{
            seed: r.get_seed(),
            stream: r.get_stream(),
            word_pos: r.get_word_pos(),
        };
    }

    /// Reconstruct a concrete `ChaCha20Rng` from this abstract state.
    pub fn toRng(): ChaCha20Rng {
        let r = ChaCha20Rng.from_seed(_.seed);
        r.set_stream(_.stream);
        r.set_word_pos(_.word_pos);
        return r;
    }
}

/// A cryptographically secure random number generator that uses the ChaCha20 algorithm.
///
/// ChaCha is a stream cipher designed by Daniel J. Bernstein, used here as an RNG.
/// Uses a 64-bit block counter and 64-bit stream identifier over 64-byte (16-word) blocks,
/// allowing 1 ZiB of output per stream and 2^64 unique streams per seed.
@[Copy, Clone, Debug]
pub struct ChaCha20Rng {
    pub core: ChaCha20Core,
    pub results: Array64,
    pub index: usize,
    pub byte_buf: [64]u8,
    pub byte_pos: usize,

    /// Construct a `ChaCha20Rng` directly from a `ChaCha20Core` (mirrors `From<ChaCha20Core>`).
    pub static fn fromCore(core: ChaCha20Core): ChaCha20Rng {
        return ChaCha20Rng{
            core: core,
            results: Array64.default(),
            index: BUFSZ,
            byte_buf: [0 as u8; 64],
            byte_pos: 64,
        };
    }

    /// Initialize a ChaCha20 CSPRNG from a 32-byte (256-bit) seed (backward-compatible alias).
    pub static fn fromSeed(seed: [32]u8): ChaCha20Rng {
        const zero_nonce: [8]u8 = [0 as u8; 8];
        return ChaCha20Rng.fromCore(ChaCha20Core{
            state: ChaCha.new(seed, zero_nonce[0..8]),
        });
    }

    /// Initialize a ChaCha20 CSPRNG deterministically from a 64-bit integer seed.
    pub static fn fromU64(seed: u64): ChaCha20Rng {
        return ChaCha20Rng.fromSeed(legacySeedFromU64(seed));
    }

    /// Get the offset from the start of the stream, in 32-bit words (68-bit number).
    pub fn get_word_pos(): u128 {
        return computeWordPos(_.core.state.get_block_pos(), _.index);
    }

    /// Set the offset from the start of the stream, in 32-bit words (68-bit number).
    pub fn set_word_pos(*_, word_offset: u128) {
        const block: u64 = (word_offset / (BLOCK_WORDS as u128)) as u64;
        const rem: usize = (word_offset % (BLOCK_WORDS as u128)) as usize;
        _.core.state.set_block_pos(block);
        _.core.state.refill4(10 as u32, _.results.data[0..64]);
        _.index = rem;
        _.byte_pos = 64;
    }

    /// Seek the stream directly to the given 64-byte block counter (backward-compatible).
    pub fn setWordPos(*_, block_counter: u32) {
        _.core.state.set_block_pos(block_counter as u64);
        _.index = BUFSZ;
        _.byte_pos = 64;
    }

    /// Set the 64-bit stream number (nonce).
    pub fn set_stream(*_, stream: u64) {
        _.core.state.set_nonce(stream);
        if (_.index != BUFSZ) {
            const wp = _.get_word_pos();
            _.set_word_pos(wp);
        }
        _.byte_pos = 64;
    }

    /// Get the 64-bit stream number (nonce).
    pub fn get_stream(): u64 {
        return _.core.state.get_nonce();
    }

    /// Get the 32-byte seed.
    pub fn get_seed(): [32]u8 {
        return _.core.state.get_seed();
    }

    /// Compare two `ChaCha20Rng` instances by abstract stream state (matching `PartialEq`).
    pub fn eqState(other: ChaCha20Rng): bool {
        const a = AbstractChaCha20Rng.fromRng(_);
        const b = AbstractChaCha20Rng.fromRng(other);
        if (a.stream != b.stream || a.word_pos != b.word_pos) {
            return false;
        }
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.seed[i] != b.seed[i]) {
                return false;
            }
        }
        return true;
    }

    /// Fill `out` with cryptographically strong ChaCha20 keystream bytes (byte-streaming compatible).
    pub fn fillBytes(*_, out: []u8) {
        let off: usize = 0;
        while (off < out.len) {
            if (_.byte_pos >= 64) {
                let b_i: usize = 0;
                while (b_i < 16) : (b_i += 1) {
                    const w = blockRngNextU32(&_.core.state, 10 as u32, &_.results, &_.index);
                    crWriteLe32(_.byte_buf[0..64], b_i * 4, w);
                }
                _.byte_pos = 0;
            }
            const avail: usize = (64 as usize) - _.byte_pos;
            let take = out.len - off;
            if (take > avail) {
                take = avail;
            }
            let i: usize = 0;
            while (i < take) : (i += 1) {
                out[off + i] = _.byte_buf[_.byte_pos + i];
            }
            _.byte_pos += take;
            off += take;
        }
    }

    /// Generate the next little-endian `u32` (backward-compatible camelCase alias).
    pub fn nextU32(*_): u32 {
        let tmp: [4]u8 = [0 as u8; 4];
        _.fillBytes(tmp[0..4]);
        return crReadLe32(tmp[0..4], 0);
    }

    /// Generate the next little-endian `u64` (backward-compatible camelCase alias).
    pub fn nextU64(*_): u64 {
        let tmp: [8]u8 = [0 as u8; 8];
        _.fillBytes(tmp[0..8]);
        const lo = crReadLe32(tmp[0..8], 0) as u64;
        const hi = crReadLe32(tmp[0..8], 4) as u64;
        return (hi << (32 as u6)) | lo;
    }

    /// Generate a uniform `f64` in `[0.0, 1.0)` using 53 bits of precision.
    pub fn nextF64(*_): f64 {
        const bits = _.nextU64() >> (11 as u6);
        return (bits as f64) / (9007199254740992.0 as f64);
    }
}

impl SeedableRng for ChaCha20Rng {
    pub static fn from_seed(seed: [32]u8): ChaCha20Rng {
        return ChaCha20Rng.fromCore(ChaCha20Core.from_seed(seed));
    }

    pub static fn seed_from_u64(state: u64): ChaCha20Rng {
        return ChaCha20Rng.from_seed(pcg32SeedFromU64(state));
    }
}

impl RngCore for ChaCha20Rng {
    pub fn next_u32(*_): u32 {
        return blockRngNextU32(&_.core.state, 10 as u32, &_.results, &_.index);
    }

    pub fn next_u64(*_): u64 {
        return blockRngNextU64(&_.core.state, 10 as u32, &_.results, &_.index);
    }

    pub fn fill_bytes(*_, dest: []u8) {
        blockRngFillBytes(&_.core.state, 10 as u32, &_.results, &_.index, dest);
    }
}

impl CryptoRng for ChaCha20Rng {
    pub fn is_crypto_rng(): bool {
        return true;
    }
}

// ----------------------------------------------------------------------------
// 2. ChaCha12 (12 rounds = 6 double rounds)
// ----------------------------------------------------------------------------

/// ChaCha with 12 rounds (low-level `BlockRngCore` implementation).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ChaCha12Core {
    pub state: ChaCha,
}

impl BlockRngCore for ChaCha12Core {
    pub fn generate(*_, results: *Array64) {
        _.state.refill4(6 as u32, results.data[0..64]);
    }
}

impl SeedableRng for ChaCha12Core {
    pub static fn from_seed(seed: [32]u8): ChaCha12Core {
        const zero_nonce: [8]u8 = [0 as u8; 8];
        return ChaCha12Core{
            state: ChaCha.new(seed, zero_nonce[0..8]),
        };
    }

    pub static fn seed_from_u64(state: u64): ChaCha12Core {
        return ChaCha12Core.from_seed(pcg32SeedFromU64(state));
    }
}

impl CryptoBlockRng for ChaCha12Core {
    pub fn is_crypto_block_rng(): bool {
        return true;
    }
}

/// Abstract semver-stable state of a `ChaCha12Rng` stream (mirrors `mod abstract12`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AbstractChaCha12Rng {
    pub seed: [32]u8,
    pub stream: u64,
    pub word_pos: u128,

    /// Construct an abstract snapshot from a concrete `ChaCha12Rng`.
    pub static fn fromRng(r: ChaCha12Rng): AbstractChaCha12Rng {
        return AbstractChaCha12Rng{
            seed: r.get_seed(),
            stream: r.get_stream(),
            word_pos: r.get_word_pos(),
        };
    }

    /// Reconstruct a concrete `ChaCha12Rng` from this abstract state.
    pub fn toRng(): ChaCha12Rng {
        let r = ChaCha12Rng.from_seed(_.seed);
        r.set_stream(_.stream);
        r.set_word_pos(_.word_pos);
        return r;
    }
}

/// A cryptographically secure random number generator that uses the ChaCha12 algorithm.
///
/// Uses 12 rounds (6 double rounds), offering a high-throughput security/performance balance.
@[Copy, Clone, Debug]
pub struct ChaCha12Rng {
    pub core: ChaCha12Core,
    pub results: Array64,
    pub index: usize,

    /// Construct a `ChaCha12Rng` directly from a `ChaCha12Core`.
    pub static fn fromCore(core: ChaCha12Core): ChaCha12Rng {
        return ChaCha12Rng{
            core: core,
            results: Array64.default(),
            index: BUFSZ,
        };
    }

    /// Get the offset from the start of the stream, in 32-bit words (68-bit number).
    pub fn get_word_pos(): u128 {
        return computeWordPos(_.core.state.get_block_pos(), _.index);
    }

    /// Set the offset from the start of the stream, in 32-bit words (68-bit number).
    pub fn set_word_pos(*_, word_offset: u128) {
        const block: u64 = (word_offset / (BLOCK_WORDS as u128)) as u64;
        const rem: usize = (word_offset % (BLOCK_WORDS as u128)) as usize;
        _.core.state.set_block_pos(block);
        _.core.state.refill4(6 as u32, _.results.data[0..64]);
        _.index = rem;
    }

    /// Set the 64-bit stream number (nonce).
    pub fn set_stream(*_, stream: u64) {
        _.core.state.set_nonce(stream);
        if (_.index != BUFSZ) {
            const wp = _.get_word_pos();
            _.set_word_pos(wp);
        }
    }

    /// Get the 64-bit stream number (nonce).
    pub fn get_stream(): u64 {
        return _.core.state.get_nonce();
    }

    /// Get the 32-byte seed.
    pub fn get_seed(): [32]u8 {
        return _.core.state.get_seed();
    }

    /// Compare two `ChaCha12Rng` instances by abstract stream state (matching `PartialEq`).
    pub fn eqState(other: ChaCha12Rng): bool {
        const a = AbstractChaCha12Rng.fromRng(_);
        const b = AbstractChaCha12Rng.fromRng(other);
        if (a.stream != b.stream || a.word_pos != b.word_pos) {
            return false;
        }
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.seed[i] != b.seed[i]) {
                return false;
            }
        }
        return true;
    }
}

impl SeedableRng for ChaCha12Rng {
    pub static fn from_seed(seed: [32]u8): ChaCha12Rng {
        return ChaCha12Rng.fromCore(ChaCha12Core.from_seed(seed));
    }

    pub static fn seed_from_u64(state: u64): ChaCha12Rng {
        return ChaCha12Rng.from_seed(pcg32SeedFromU64(state));
    }
}

impl RngCore for ChaCha12Rng {
    pub fn next_u32(*_): u32 {
        return blockRngNextU32(&_.core.state, 6 as u32, &_.results, &_.index);
    }

    pub fn next_u64(*_): u64 {
        return blockRngNextU64(&_.core.state, 6 as u32, &_.results, &_.index);
    }

    pub fn fill_bytes(*_, dest: []u8) {
        blockRngFillBytes(&_.core.state, 6 as u32, &_.results, &_.index, dest);
    }
}

impl CryptoRng for ChaCha12Rng {
    pub fn is_crypto_rng(): bool {
        return true;
    }
}

// ----------------------------------------------------------------------------
// 3. ChaCha8 (8 rounds = 4 double rounds)
// ----------------------------------------------------------------------------

/// ChaCha with 8 rounds (low-level `BlockRngCore` implementation).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ChaCha8Core {
    pub state: ChaCha,
}

impl BlockRngCore for ChaCha8Core {
    pub fn generate(*_, results: *Array64) {
        _.state.refill4(4 as u32, results.data[0..64]);
    }
}

impl SeedableRng for ChaCha8Core {
    pub static fn from_seed(seed: [32]u8): ChaCha8Core {
        const zero_nonce: [8]u8 = [0 as u8; 8];
        return ChaCha8Core{
            state: ChaCha.new(seed, zero_nonce[0..8]),
        };
    }

    pub static fn seed_from_u64(state: u64): ChaCha8Core {
        return ChaCha8Core.from_seed(pcg32SeedFromU64(state));
    }
}

impl CryptoBlockRng for ChaCha8Core {
    pub fn is_crypto_block_rng(): bool {
        return true;
    }
}

/// Abstract semver-stable state of a `ChaCha8Rng` stream (mirrors `mod abstract8`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AbstractChaCha8Rng {
    pub seed: [32]u8,
    pub stream: u64,
    pub word_pos: u128,

    /// Construct an abstract snapshot from a concrete `ChaCha8Rng`.
    pub static fn fromRng(r: ChaCha8Rng): AbstractChaCha8Rng {
        return AbstractChaCha8Rng{
            seed: r.get_seed(),
            stream: r.get_stream(),
            word_pos: r.get_word_pos(),
        };
    }

    /// Reconstruct a concrete `ChaCha8Rng` from this abstract state.
    pub fn toRng(): ChaCha8Rng {
        let r = ChaCha8Rng.from_seed(_.seed);
        r.set_stream(_.stream);
        r.set_word_pos(_.word_pos);
        return r;
    }
}

/// A cryptographically secure random number generator that uses the ChaCha8 algorithm.
///
/// Uses 8 rounds (4 double rounds), the minimum potentially secure ChaCha configuration.
@[Copy, Clone, Debug]
pub struct ChaCha8Rng {
    pub core: ChaCha8Core,
    pub results: Array64,
    pub index: usize,

    /// Construct a `ChaCha8Rng` directly from a `ChaCha8Core`.
    pub static fn fromCore(core: ChaCha8Core): ChaCha8Rng {
        return ChaCha8Rng{
            core: core,
            results: Array64.default(),
            index: BUFSZ,
        };
    }

    /// Get the offset from the start of the stream, in 32-bit words (68-bit number).
    pub fn get_word_pos(): u128 {
        return computeWordPos(_.core.state.get_block_pos(), _.index);
    }

    /// Set the offset from the start of the stream, in 32-bit words (68-bit number).
    pub fn set_word_pos(*_, word_offset: u128) {
        const block: u64 = (word_offset / (BLOCK_WORDS as u128)) as u64;
        const rem: usize = (word_offset % (BLOCK_WORDS as u128)) as usize;
        _.core.state.set_block_pos(block);
        _.core.state.refill4(4 as u32, _.results.data[0..64]);
        _.index = rem;
    }

    /// Set the 64-bit stream number (nonce).
    pub fn set_stream(*_, stream: u64) {
        _.core.state.set_nonce(stream);
        if (_.index != BUFSZ) {
            const wp = _.get_word_pos();
            _.set_word_pos(wp);
        }
    }

    /// Get the 64-bit stream number (nonce).
    pub fn get_stream(): u64 {
        return _.core.state.get_nonce();
    }

    /// Get the 32-byte seed.
    pub fn get_seed(): [32]u8 {
        return _.core.state.get_seed();
    }

    /// Compare two `ChaCha8Rng` instances by abstract stream state (matching `PartialEq`).
    pub fn eqState(other: ChaCha8Rng): bool {
        const a = AbstractChaCha8Rng.fromRng(_);
        const b = AbstractChaCha8Rng.fromRng(other);
        if (a.stream != b.stream || a.word_pos != b.word_pos) {
            return false;
        }
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.seed[i] != b.seed[i]) {
                return false;
            }
        }
        return true;
    }
}

impl SeedableRng for ChaCha8Rng {
    pub static fn from_seed(seed: [32]u8): ChaCha8Rng {
        return ChaCha8Rng.fromCore(ChaCha8Core.from_seed(seed));
    }

    pub static fn seed_from_u64(state: u64): ChaCha8Rng {
        return ChaCha8Rng.from_seed(pcg32SeedFromU64(state));
    }
}

impl RngCore for ChaCha8Rng {
    pub fn next_u32(*_): u32 {
        return blockRngNextU32(&_.core.state, 4 as u32, &_.results, &_.index);
    }

    pub fn next_u64(*_): u64 {
        return blockRngNextU64(&_.core.state, 4 as u32, &_.results, &_.index);
    }

    pub fn fill_bytes(*_, dest: []u8) {
        blockRngFillBytes(&_.core.state, 4 as u32, &_.results, &_.index, dest);
    }
}

impl CryptoRng for ChaCha8Rng {
    pub fn is_crypto_rng(): bool {
        return true;
    }
}

// ============================================================================
// Type Aliases & Public Exports (`lib.rs`)
// ============================================================================

/// ChaCha with 20 rounds (default alias mirroring `rand_chacha::ChaChaRng`).
pub type ChaChaRng = ChaCha20Rng;

/// ChaCha with 20 rounds, low-level interface (mirroring `rand_chacha::ChaChaCore`).
pub type ChaChaCore = ChaCha20Core;

export {
    BLOCK,
    BLOCK64,
    LOG2_BUFBLOCKS,
    BUFBLOCKS,
    BUFSZ64,
    BUFSZ,
    BUF_BLOCKS,
    BLOCK_WORDS,
    STREAM_PARAM_BLOCK,
    STREAM_PARAM_NONCE,
    CHACHA_CONST_0,
    CHACHA_CONST_1,
    CHACHA_CONST_2,
    CHACHA_CONST_3,
    RAND_CHACHA_HAS_STD,
    RAND_CHACHA_HAS_SERDE,
    RngCore,
    SeedableRng,
    BlockRngCore,
    CryptoRng,
    CryptoBlockRng,
    chachaBlock,
    Vec128Storage,
    Vec128x4,
    ChaChaState,
    ChaChaState4,
    ChaCha,
    Array64,
    ChaCha20Core,
    ChaCha20Rng,
    AbstractChaCha20Rng,
    ChaCha12Core,
    ChaCha12Rng,
    AbstractChaCha12Rng,
    ChaCha8Core,
    ChaCha8Rng,
    AbstractChaCha8Rng,
    ChaChaRng,
    ChaChaCore,
};
