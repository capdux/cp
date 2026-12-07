// The ISAAC-64 random number generator.
//
// Ported 1:1 from `rand_isaac::isaac64` (crates.io/rand_isaac@0.5.1).
//
// ISAAC-64 is the 64-bit variant of Robert Jenkins' ISAAC algorithm (1996).
// Because it operates on 64-bit integers instead of 32-bit, it uses twice as
// much memory to hold its state and results, and uses different shift constants
// and indirect indexing optimized for 64-bit arithmetic.
//
// Overview of the ISAAC-64 algorithm:
//   Input: a, b, c, s[256] // state
//   Output: r[256]         // results
//
//   mix(a, i) = ~(a ^ (a << 21))  if i = 0 mod 4
//                 a ^ (a >> 5)    if i = 1 mod 4
//                 a ^ (a << 12)   if i = 2 mod 4
//                 a ^ (a >> 33)   if i = 3 mod 4
//
//   c = c + 1
//   b = b + c
//   for i in 0..256:
//       x = s[i]
//       a = mix(a, i) + s[(i + 128) mod 256]
//       y = a + b + s[(x >> 3) mod 256]
//       s[i] = y
//       b = x + s[(y >> 11) mod 256]
//       r[255 - i] = b

const std = @import("std");
import { IsaacError, RAND_SIZE, RAND_SIZE_LEN, SEED_SIZE } from "./isaac.cp";

/// Half the size of the ISAAC-64 internal state array (128 64-bit words).
const MIDPOINT64: usize = RAND_SIZE / 2;

/// Number of bytes required to serialize a full `Isaac64Core` (259 u64 words = 2072 bytes).
pub const CORE64_BYTES_LEN: usize = (RAND_SIZE + 3) * 8;

/// Read a little-endian `u64` from `src[offset..offset+8]`.
fn readU64Le(src: []const u8, offset: usize): u64 {
    const b0: u64 = @as(u64, src[offset]);
    const b1: u64 = @as(u64, src[offset + 1]);
    const b2: u64 = @as(u64, src[offset + 2]);
    const b3: u64 = @as(u64, src[offset + 3]);
    const b4: u64 = @as(u64, src[offset + 4]);
    const b5: u64 = @as(u64, src[offset + 5]);
    const b6: u64 = @as(u64, src[offset + 6]);
    const b7: u64 = @as(u64, src[offset + 7]);
    return b0 |
        (b1 << 8) |
        (b2 << 16) |
        (b3 << 24) |
        (b4 << 32) |
        (b5 << 40) |
        (b6 << 48) |
        (b7 << 56);
}

/// Write a `u64` in little-endian byte order into `dst[offset..offset+8]`.
fn writeU64Le(dst: []u8, offset: usize, val: u64) {
    dst[offset] = @as(u8, @truncate(val));
    dst[offset + 1] = @as(u8, @truncate(val >> 8));
    dst[offset + 2] = @as(u8, @truncate(val >> 16));
    dst[offset + 3] = @as(u8, @truncate(val >> 24));
    dst[offset + 4] = @as(u8, @truncate(val >> 32));
    dst[offset + 5] = @as(u8, @truncate(val >> 40));
    dst[offset + 6] = @as(u8, @truncate(val >> 48));
    dst[offset + 7] = @as(u8, @truncate(val >> 56));
}

/// Indirect table lookup: `mem[(v >> amount) mod RAND_SIZE]`.
fn ind64(mem: *const [RAND_SIZE]u64, v: u64, amount: u6): u64 {
    const index: usize = @as(usize, (v >> amount) & 0xFF);
    return mem.*[index];
}

/// Single step of the unrolled ISAAC-64 refill loop.
fn rngstep64(
    mem: *[RAND_SIZE]u64,
    results: *[RAND_SIZE]u64,
    mixVal: u64,
    a: *u64,
    b: *u64,
    base: usize,
    m: usize,
    m2: usize,
) {
    const x: u64 = mem.*[base + m];
    a.* = mixVal +% mem.*[base + m2];
    const y: u64 = a.* +% b.* +% ind64(mem, x, 3);
    mem.*[base + m] = y;
    b.* = x +% ind64(mem, y, 3 + 8);
    results.*[RAND_SIZE - 1 - base - m] = b.*;
}

/// 8-word mixing function used during ISAAC-64 initialization.
fn mix64(
    a: *u64,
    b: *u64,
    c: *u64,
    d: *u64,
    e: *u64,
    f: *u64,
    g: *u64,
    h: *u64,
) {
    a.* = a.* -% e.*; f.* ^= h.* >> 9;  h.* = h.* +% a.*;
    b.* = b.* -% f.*; g.* ^= a.* << 9;  a.* = a.* +% b.*;
    c.* = c.* -% g.*; h.* ^= b.* >> 23; b.* = b.* +% c.*;
    d.* = d.* -% h.*; a.* ^= c.* << 15; c.* = c.* +% d.*;
    e.* = e.* -% a.*; b.* ^= d.* >> 14; d.* = d.* +% e.*;
    f.* = f.* -% b.*; c.* ^= e.* << 20; e.* = e.* +% f.*;
    g.* = g.* -% c.*; d.* ^= f.* >> 17; f.* = f.* +% g.*;
    h.* = h.* -% d.*; e.* ^= g.* << 14; g.* = g.* +% h.*;
}

/// The core of `Isaac64Rng`, used with `BlockRng64`.
///
/// Holds the 256-word 64-bit internal state array `mem` and the three
/// accumulator registers `a`, `b`, `c`.
pub struct Isaac64Core {
    pub mem: [RAND_SIZE]u64;
    pub a: u64;
    pub b: u64;
    pub c: u64;

    /// Internal initializer: runs `rounds` passes of 8-word `mix64` over
    /// `memInit` starting from the pre-mixed 64-bit golden-ratio constants.
    pub static fn initWithRounds(memInit: [RAND_SIZE]u64, rounds: u32): Isaac64Core {
        let mem: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        let k: usize = 0;
        while (k < RAND_SIZE) {
            mem[k] = memInit[k];
            k += 1;
        }

        // Result of initializing a..h with the fractional part of the golden
        // ratio in binary (0x9e3779b97f4a7c13) and applying mix64() 4 times.
        let a: u64 = 0x647c4677a2884b7c;
        let b: u64 = 0xb9f8b322c73ac862;
        let c: u64 = 0x8c0ea5053d4712a0;
        let d: u64 = 0xb29b2e824a595524;
        let e: u64 = 0x82f053db8355e0ce;
        let f: u64 = 0x48fe4a0fa5a09315;
        let g: u64 = 0xae985bf2cbfc89ed;
        let h: u64 = 0x98f5704f6c44c0ab;

        let r: u32 = 0;
        while (r < rounds) {
            let i: usize = 0;
            while (i < RAND_SIZE) {
                a = a +% mem[i];
                b = b +% mem[i + 1];
                c = c +% mem[i + 2];
                d = d +% mem[i + 3];
                e = e +% mem[i + 4];
                f = f +% mem[i + 5];
                g = g +% mem[i + 6];
                h = h +% mem[i + 7];
                mix64(&a, &b, &c, &d, &e, &f, &g, &h);
                mem[i] = a;
                mem[i + 1] = b;
                mem[i + 2] = c;
                mem[i + 3] = d;
                mem[i + 4] = e;
                mem[i + 5] = f;
                mem[i + 6] = g;
                mem[i + 7] = h;
                i += 8;
            }
            r += 1;
        }

        return Isaac64Core {
            mem: mem,
            a: 0,
            b: 0,
            c: 0,
        };
    }

    /// Create an `Isaac64Core` from a 32-byte (256-bit) seed.
    ///
    /// Reads 4 little-endian `u64` words, zero-extends to 256 words, and runs
    /// two mixing passes.
    pub static fn fromSeed(seed: [SEED_SIZE]u8): Isaac64Core {
        let seedExtended: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        let i: usize = 0;
        while (i < 4) {
            seedExtended[i] = readU64Le(&seed, i * 8);
            i += 1;
        }
        return Isaac64Core.initWithRounds(seedExtended, 2);
    }

    /// Create an `Isaac64Core` from a byte slice of up to 2048 bytes.
    ///
    /// Reads little-endian `u64` words from `bytes` (zero-padding any trailing
    /// partial word or remaining state slots) and runs two mixing passes.
    pub static fn fromSeedSlice(bytes: []const u8): Isaac64Core {
        let seedExtended: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        let maxBytes: usize = if (bytes.len > RAND_SIZE * 8) RAND_SIZE * 8 else bytes.len;
        let wordIdx: usize = 0;
        let offset: usize = 0;
        while (offset + 8 <= maxBytes) {
            seedExtended[wordIdx] = readU64Le(bytes, offset);
            wordIdx += 1;
            offset += 8;
        }
        if (offset < maxBytes && wordIdx < RAND_SIZE) {
            let rem: u64 = 0;
            let shift: u6 = 0;
            while (offset < maxBytes) {
                rem |= @as(u64, bytes[offset]) << shift;
                offset += 1;
                shift += 8;
            }
            seedExtended[wordIdx] = rem;
        }
        return Isaac64Core.initWithRounds(seedExtended, 2);
    }

    /// Create an ISAAC-64 core using a `u64` as seed.
    ///
    /// If `seed == 0`, this produces the same stream of random numbers as the
    /// reference implementation when used unseeded.
    pub static fn seedFromU64(seed: u64): Isaac64Core {
        let key: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        key[0] = seed;
        return Isaac64Core.initWithRounds(key, 1);
    }

    /// Create an `Isaac64Core` seeded with a full 2048-byte (256 x u64) state
    /// generated from another `Isaac64Rng`.
    pub static fn fromRng(rng: *Isaac64Rng): Isaac64Core {
        let rawBytes: [RAND_SIZE * 8]u8 = std.mem.zeroes([RAND_SIZE * 8]u8);
        rng.fillBytes(&rawBytes);
        let seedWords: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            seedWords[i] = readU64Le(&rawBytes, i * 8);
            i += 1;
        }
        return Isaac64Core.initWithRounds(seedWords, 2);
    }

    /// Refills the output buffer `results` with 256 new 64-bit random words.
    ///
    /// Results are filled in reverse order to remain compatible with the
    /// reference C implementation while allowing forward sequential reads.
    pub fn generate(*_, results: *[RAND_SIZE]u64) {
        _.c = _.c +% 1;
        let a: u64 = _.a;
        let b: u64 = _.b +% _.c;

        let m: usize = 0;
        let m2: usize = MIDPOINT64;
        let i: usize = 0;
        while (i < MIDPOINT64) {
            rngstep64(&_.mem, results, ~(a ^ (a << 21)), &a, &b, i + 0, m, m2);
            rngstep64(&_.mem, results, a ^ (a >> 5), &a, &b, i + 1, m, m2);
            rngstep64(&_.mem, results, a ^ (a << 12), &a, &b, i + 2, m, m2);
            rngstep64(&_.mem, results, a ^ (a >> 33), &a, &b, i + 3, m, m2);
            i += 4;
        }

        m = MIDPOINT64;
        m2 = 0;
        i = 0;
        while (i < MIDPOINT64) {
            rngstep64(&_.mem, results, ~(a ^ (a << 21)), &a, &b, i + 0, m, m2);
            rngstep64(&_.mem, results, a ^ (a >> 5), &a, &b, i + 1, m, m2);
            rngstep64(&_.mem, results, a ^ (a << 12), &a, &b, i + 2, m, m2);
            rngstep64(&_.mem, results, a ^ (a >> 33), &a, &b, i + 3, m, m2);
            i += 4;
        }

        _.a = a;
        _.b = b;
    }

    /// Compare two `Isaac64Core` instances for exact state equality.
    pub fn eql(other: Isaac64Core): bool {
        if (_.a != other.a || _.b != other.b || _.c != other.c) {
            return false;
        }
        let i: usize = 0;
        while (i < RAND_SIZE) {
            if (_.mem[i] != other.mem[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Return a deep copy of this `Isaac64Core`.
    pub fn clone(): Isaac64Core {
        let memCopy: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            memCopy[i] = _.mem[i];
            i += 1;
        }
        return Isaac64Core {
            mem: memCopy,
            a: _.a,
            b: _.b,
            c: _.c,
        };
    }

    /// Custom debug representation that does not expose internal state.
    pub fn debugStr(): []const u8 {
        return "Isaac64Core {}";
    }

    /// Serialize this `Isaac64Core` into a 2072-byte little-endian buffer.
    pub fn toBytes(): [CORE64_BYTES_LEN]u8 {
        let out: [CORE64_BYTES_LEN]u8 = std.mem.zeroes([CORE64_BYTES_LEN]u8);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            writeU64Le(&out, i * 8, _.mem[i]);
            i += 1;
        }
        writeU64Le(&out, RAND_SIZE * 8, _.a);
        writeU64Le(&out, (RAND_SIZE + 1) * 8, _.b);
        writeU64Le(&out, (RAND_SIZE + 2) * 8, _.c);
        return out;
    }

    /// Deserialize an `Isaac64Core` from a 2072-byte little-endian slice.
    pub static fn fromBytes(src: []const u8): Isaac64Core! {
        if (src.len != CORE64_BYTES_LEN) {
            return IsaacError.InvalidLength;
        }
        let mem: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            mem[i] = readU64Le(src, i * 8);
            i += 1;
        }
        const aVal: u64 = readU64Le(src, RAND_SIZE * 8);
        const bVal: u64 = readU64Le(src, (RAND_SIZE + 1) * 8);
        const cVal: u64 = readU64Le(src, (RAND_SIZE + 2) * 8);
        return Isaac64Core {
            mem: mem,
            a: aVal,
            b: bVal,
            c: cVal,
        };
    }
}

/// Serializable snapshot of an `Isaac64Rng` (core + remaining buffered results).
pub struct Isaac64State {
    pub core: Isaac64Core;
    pub results: [RAND_SIZE]u64;
    pub len: usize;

    /// Reconstruct an `Isaac64Rng` from this snapshot.
    pub fn toRng(): Isaac64Rng! {
        if (_.len > RAND_SIZE) {
            return IsaacError.InvalidLength;
        }
        return Isaac64Rng.reconstruct(_.core.clone(), _.results[0.._.len]);
    }
}

/// Block-buffered wrapper around `Isaac64Core` matching `rand_core::block::BlockRng`.
pub struct BlockRng64 {
    pub results: [RAND_SIZE]u64;
    pub index: usize;
    pub core: Isaac64Core;

    /// Create a new `BlockRng64` wrapping `core`, initially empty (refills on first draw).
    pub static fn init(core: Isaac64Core): BlockRng64 {
        return BlockRng64 {
            results: std.mem.zeroes([RAND_SIZE]u64),
            index: RAND_SIZE,
            core: core,
        };
    }

    /// Reconstruct a `BlockRng64` from a saved `core` and the slice of remaining results.
    pub static fn reconstruct(core: Isaac64Core, remaining: []const u64): BlockRng64! {
        if (remaining.len > RAND_SIZE) {
            return IsaacError.InvalidLength;
        }
        let buf: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        const startIdx: usize = RAND_SIZE - remaining.len;
        let i: usize = 0;
        while (i < remaining.len) {
            buf[startIdx + i] = remaining[i];
            i += 1;
        }
        return BlockRng64 {
            results: buf,
            index: startIdx,
            core: core,
        };
    }

    /// Return the index into `results` of the next word to be consumed.
    pub fn wordOffset(): usize {
        return _.index;
    }

    /// Return the number of unconsumed 64-bit words remaining in the current block.
    pub fn remainingCount(): usize {
        if (_.index >= RAND_SIZE) {
            return 0;
        }
        return RAND_SIZE - _.index;
    }

    /// Reset the results buffer so that the next call triggers a fresh `generate`.
    pub fn reset(*_) {
        _.index = RAND_SIZE;
    }

    /// Generate the next 64-bit word, refilling the block buffer when exhausted.
    pub fn nextWord(*_): u64 {
        if (_.index >= RAND_SIZE) {
            _.core.generate(&_.results);
            _.index = 0;
        }
        const value: u64 = _.results[_.index];
        _.index += 1;
        return value;
    }

    /// Fill `dest` with random bytes derived from 64-bit words in little-endian order.
    pub fn fillBytes(*_, dest: []u8) {
        let offset: usize = 0;
        while (offset + 8 <= dest.len) {
            const w: u64 = _.nextWord();
            writeU64Le(dest, offset, w);
            offset += 8;
        }
        if (offset < dest.len) {
            let w: u64 = _.nextWord();
            while (offset < dest.len) {
                dest[offset] = @as(u8, @truncate(w));
                w >>= 8;
                offset += 1;
            }
        }
    }

    /// Return a deep copy of this `BlockRng64`.
    pub fn clone(): BlockRng64 {
        let resCopy: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            resCopy[i] = _.results[i];
            i += 1;
        }
        return BlockRng64 {
            results: resCopy,
            index: _.index,
            core: _.core.clone(),
        };
    }

    /// Compare two `BlockRng64` instances for exact state equality.
    pub fn eql(other: BlockRng64): bool {
        if (_.index != other.index) {
            return false;
        }
        if (!_.core.eql(other.core)) {
            return false;
        }
        let i: usize = _.index;
        while (i < RAND_SIZE) {
            if (_.results[i] != other.results[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// A random number generator that uses the ISAAC-64 algorithm.
///
/// Numbers are generated in blocks of 256 64-bit words using `BlockRng64`.
pub struct Isaac64Rng {
    pub inner: BlockRng64;

    /// Create an `Isaac64Rng` from a 32-byte (256-bit) seed.
    pub static fn fromSeed(seed: [SEED_SIZE]u8): Isaac64Rng {
        return Isaac64Rng {
            inner: BlockRng64.init(Isaac64Core.fromSeed(seed)),
        };
    }

    /// Create an `Isaac64Rng` from an arbitrary byte slice (up to 2048 bytes).
    pub static fn fromSeedSlice(bytes: []const u8): Isaac64Rng {
        return Isaac64Rng {
            inner: BlockRng64.init(Isaac64Core.fromSeedSlice(bytes)),
        };
    }

    /// Create an `Isaac64Rng` using a `u64` as seed.
    ///
    /// If `seed == 0`, this produces the same stream of random numbers as the
    /// reference implementation when used unseeded.
    pub static fn seedFromU64(seed: u64): Isaac64Rng {
        return Isaac64Rng {
            inner: BlockRng64.init(Isaac64Core.seedFromU64(seed)),
        };
    }

    /// Create an `Isaac64Rng` seeded from another `Isaac64Rng`.
    pub static fn fromRng(rng: *Isaac64Rng): Isaac64Rng {
        return Isaac64Rng {
            inner: BlockRng64.init(Isaac64Core.fromRng(rng)),
        };
    }

    /// Fallible counterpart to `fromRng` (mirrors `SeedableRng::try_from_rng`).
    pub static fn tryFromRng(rng: *Isaac64Rng): Isaac64Rng! {
        return Isaac64Rng.fromRng(rng);
    }

    /// Reconstruct an `Isaac64Rng` from an `Isaac64Core` and remaining results slice.
    pub static fn reconstruct(core: Isaac64Core, remaining: []const u64): Isaac64Rng! {
        const blk = BlockRng64.reconstruct(core, remaining)?;
        return Isaac64Rng { inner: blk };
    }

    /// Return the next random `u32` (low 32 bits of the next 64-bit word).
    pub fn nextU32(*_): u32 {
        return @as(u32, @truncate(_.inner.nextWord()));
    }

    /// Fallible counterpart to `nextU32` (mirrors `TryRng::try_next_u32`).
    pub fn tryNextU32(*_): u32! {
        return @as(u32, @truncate(_.inner.nextWord()));
    }

    /// Return the next random `u64`.
    pub fn nextU64(*_): u64 {
        return _.inner.nextWord();
    }

    /// Fallible counterpart to `nextU64` (mirrors `TryRng::try_next_u64`).
    pub fn tryNextU64(*_): u64! {
        return _.inner.nextWord();
    }

    /// Fill `dest` with random bytes.
    pub fn fillBytes(*_, dest: []u8) {
        _.inner.fillBytes(dest);
    }

    /// Fallible counterpart to `fillBytes` (mirrors `TryRng::try_fill_bytes`).
    pub fn tryFillBytes(*_, dest: []u8): bool! {
        _.inner.fillBytes(dest);
        return true;
    }

    /// Capture a serializable `Isaac64State` snapshot (mirrors serde `Serialize`).
    pub fn toState(): Isaac64State {
        let res: [RAND_SIZE]u64 = std.mem.zeroes([RAND_SIZE]u64);
        const remCount: usize = _.inner.remainingCount();
        let i: usize = 0;
        while (i < remCount) {
            res[i] = _.inner.results[_.inner.index + i];
            i += 1;
        }
        return Isaac64State {
            core: _.inner.core.clone(),
            results: res,
            len: remCount,
        };
    }

    /// Restore an `Isaac64Rng` from an `Isaac64State` snapshot (mirrors serde `Deserialize`).
    pub static fn fromState(state: Isaac64State): Isaac64Rng! {
        return state.toRng();
    }

    /// Return a deep copy of this `Isaac64Rng`.
    pub fn clone(): Isaac64Rng {
        return Isaac64Rng {
            inner: _.inner.clone(),
        };
    }

    /// Compare two `Isaac64Rng` instances for exact state equality.
    pub fn eql(other: Isaac64Rng): bool {
        return _.inner.eql(other.inner);
    }

    /// Custom debug representation that does not expose internal state.
    pub fn debugStr(): []const u8 {
        return "Isaac64Rng(BlockRng { core: Isaac64Core {} })";
    }
}
