// The ISAAC (32-bit) random number generator.
//
// Ported 1:1 from `rand_isaac::isaac` (crates.io/rand_isaac@0.5.1).
//
// ISAAC stands for "Indirection, Shift, Accumulate, Add, and Count" which are
// the principal bitwise operations employed. It is the most advanced of a
// series of array-based random number generators designed by Robert Jenkins
// in 1996.
//
// Overview of the ISAAC algorithm:
//   Input: a, b, c, s[256] // state
//   Output: r[256]         // results
//
//   mix(a, i) = a ^ (a << 13)  if i = 0 mod 4
//               a ^ (a >> 6)   if i = 1 mod 4
//               a ^ (a << 2)   if i = 2 mod 4
//               a ^ (a >> 16)  if i = 3 mod 4
//
//   c = c + 1
//   b = b + c
//   for i in 0..256:
//       x = s[i]
//       a = mix(a, i) + s[(i + 128) mod 256]
//       y = a + b + s[(x >> 2) mod 256]
//       s[i] = y
//       b = x + s[(y >> 10) mod 256]
//       r[255 - i] = b

const std = @import("std");

/// Logarithm (base 2) of the ISAAC internal state array length.
pub const RAND_SIZE_LEN: usize = 8;

/// Length of the ISAAC internal state and result arrays (256 32-bit words).
pub const RAND_SIZE: usize = 256;

/// Half the size of the ISAAC internal state array (128 32-bit words).
const MIDPOINT: usize = RAND_SIZE / 2;

/// Number of bytes in a 256-bit seed accepted by `fromSeed`.
pub const SEED_SIZE: usize = 32;

/// Number of bytes required to serialize a full `IsaacCore` (259 u32 words = 1036 bytes).
pub const CORE_BYTES_LEN: usize = (RAND_SIZE + 3) * 4;

/// Error returned when reconstructing or deserializing an `IsaacRng` state fails.
pub err IsaacError {
    InvalidLength,
    InvalidData,
    DuplicateField,
    MissingField,
}

/// Read a little-endian `u32` from `src[offset..offset+4]`.
fn readU32Le(src: []const u8, offset: usize): u32 {
    const b0: u32 = @as(u32, src[offset]);
    const b1: u32 = @as(u32, src[offset + 1]);
    const b2: u32 = @as(u32, src[offset + 2]);
    const b3: u32 = @as(u32, src[offset + 3]);
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

/// Write a `u32` in little-endian byte order into `dst[offset..offset+4]`.
fn writeU32Le(dst: []u8, offset: usize, val: u32) {
    dst[offset] = @as(u8, @truncate(val));
    dst[offset + 1] = @as(u8, @truncate(val >> 8));
    dst[offset + 2] = @as(u8, @truncate(val >> 16));
    dst[offset + 3] = @as(u8, @truncate(val >> 24));
}

/// Indirect table lookup: `mem[(v >> amount) mod RAND_SIZE]`.
fn ind32(mem: *const [RAND_SIZE]u32, v: u32, amount: u5): u32 {
    const index: usize = @as(usize, (v >> amount) & 0xFF);
    return mem.*[index];
}

/// Single step of the unrolled ISAAC-32 refill loop.
fn rngstep32(
    mem: *[RAND_SIZE]u32,
    results: *[RAND_SIZE]u32,
    mixVal: u32,
    a: *u32,
    b: *u32,
    base: usize,
    m: usize,
    m2: usize,
) {
    const x: u32 = mem.*[base + m];
    a.* = mixVal +% mem.*[base + m2];
    const y: u32 = a.* +% b.* +% ind32(mem, x, 2);
    mem.*[base + m] = y;
    b.* = x +% ind32(mem, y, 2 + 8);
    results.*[RAND_SIZE - 1 - base - m] = b.*;
}

/// 8-word mixing function used during ISAAC-32 initialization.
fn mix32(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    f: *u32,
    g: *u32,
    h: *u32,
) {
    a.* ^= b.* << 11; d.* = d.* +% a.*; b.* = b.* +% c.*;
    b.* ^= c.* >> 2;  e.* = e.* +% b.*; c.* = c.* +% d.*;
    c.* ^= d.* << 8;  f.* = f.* +% c.*; d.* = d.* +% e.*;
    d.* ^= e.* >> 16; g.* = g.* +% d.*; e.* = e.* +% f.*;
    e.* ^= f.* << 10; h.* = h.* +% e.*; f.* = f.* +% g.*;
    f.* ^= g.* >> 4;  a.* = a.* +% f.*; g.* = g.* +% h.*;
    g.* ^= h.* << 8;  b.* = b.* +% g.*; h.* = h.* +% a.*;
    h.* ^= a.* >> 9;  c.* = c.* +% h.*; a.* = a.* +% b.*;
}

/// The core of `IsaacRng`, used with `BlockRng32`.
///
/// Holds the 256-word internal state array `mem` and the three accumulator
/// registers `a`, `b`, `c`.
pub struct IsaacCore {
    pub mem: [RAND_SIZE]u32;
    pub a: u32;
    pub b: u32;
    pub c: u32;

    /// Internal initializer: runs `rounds` passes of 8-word `mix32` over `memInit`
    /// starting from the pre-mixed golden-ratio constants.
    ///
    /// Normally uses `rounds = 2` so that all of the seed affects all of `mem`.
    /// When seeded from a single `u64`, `rounds = 1` matches the reference
    /// implementation when `seed == 0`.
    pub static fn initWithRounds(memInit: [RAND_SIZE]u32, rounds: u32): IsaacCore {
        let mem: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        let k: usize = 0;
        while (k < RAND_SIZE) {
            mem[k] = memInit[k];
            k += 1;
        }

        // Result of initializing a..h with the fractional part of the golden
        // ratio in binary (0x9e3779b9) and applying mix32() 4 times.
        let a: u32 = 0x1367df5a;
        let b: u32 = 0x95d90059;
        let c: u32 = 0xc3163e4b;
        let d: u32 = 0x0f421ad8;
        let e: u32 = 0xd92a4a78;
        let f: u32 = 0xa51a3c49;
        let g: u32 = 0xc4efea1b;
        let h: u32 = 0x30609119;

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
                mix32(&a, &b, &c, &d, &e, &f, &g, &h);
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

        return IsaacCore {
            mem: mem,
            a: 0,
            b: 0,
            c: 0,
        };
    }

    /// Create an `IsaacCore` from a 32-byte (256-bit) seed.
    ///
    /// Reads 8 little-endian `u32` words, zero-extends to 256 words, and runs
    /// two mixing passes.
    pub static fn fromSeed(seed: [SEED_SIZE]u8): IsaacCore {
        let seedExtended: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        let i: usize = 0;
        while (i < 8) {
            seedExtended[i] = readU32Le(&seed, i * 4);
            i += 1;
        }
        return IsaacCore.initWithRounds(seedExtended, 2);
    }

    /// Create an `IsaacCore` from a byte slice of up to 1024 bytes.
    ///
    /// Reads little-endian `u32` words from `bytes` (zero-padding any trailing
    /// partial word or remaining state slots) and runs two mixing passes.
    pub static fn fromSeedSlice(bytes: []const u8): IsaacCore {
        let seedExtended: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        let maxBytes: usize = if (bytes.len > RAND_SIZE * 4) RAND_SIZE * 4 else bytes.len;
        let wordIdx: usize = 0;
        let offset: usize = 0;
        while (offset + 4 <= maxBytes) {
            seedExtended[wordIdx] = readU32Le(bytes, offset);
            wordIdx += 1;
            offset += 4;
        }
        if (offset < maxBytes && wordIdx < RAND_SIZE) {
            let rem: u32 = 0;
            let shift: u5 = 0;
            while (offset < maxBytes) {
                rem |= @as(u32, bytes[offset]) << shift;
                offset += 1;
                shift += 8;
            }
            seedExtended[wordIdx] = rem;
        }
        return IsaacCore.initWithRounds(seedExtended, 2);
    }

    /// Create an ISAAC core using a `u64` as seed.
    ///
    /// If `seed == 0`, this produces the same stream of random numbers as the
    /// reference implementation when used unseeded.
    pub static fn seedFromU64(seed: u64): IsaacCore {
        let key: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        key[0] = @as(u32, @truncate(seed));
        key[1] = @as(u32, @truncate(seed >> 32));
        return IsaacCore.initWithRounds(key, 1);
    }

    /// Create an `IsaacCore` seeded with a full 1024-byte (256 x u32) state
    /// generated from another `IsaacRng`.
    pub static fn fromRng(rng: *IsaacRng): IsaacCore {
        let rawBytes: [RAND_SIZE * 4]u8 = std.mem.zeroes([RAND_SIZE * 4]u8);
        rng.fillBytes(&rawBytes);
        let seedWords: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            seedWords[i] = readU32Le(&rawBytes, i * 4);
            i += 1;
        }
        return IsaacCore.initWithRounds(seedWords, 2);
    }

    /// Refills the output buffer `results` with 256 new 32-bit random words.
    ///
    /// Results are filled in reverse order to remain compatible with the
    /// reference C implementation while allowing forward sequential reads.
    pub fn generate(*_, results: *[RAND_SIZE]u32) {
        _.c = _.c +% 1;
        let a: u32 = _.a;
        let b: u32 = _.b +% _.c;

        let m: usize = 0;
        let m2: usize = MIDPOINT;
        let i: usize = 0;
        while (i < MIDPOINT) {
            rngstep32(&_.mem, results, a ^ (a << 13), &a, &b, i + 0, m, m2);
            rngstep32(&_.mem, results, a ^ (a >> 6), &a, &b, i + 1, m, m2);
            rngstep32(&_.mem, results, a ^ (a << 2), &a, &b, i + 2, m, m2);
            rngstep32(&_.mem, results, a ^ (a >> 16), &a, &b, i + 3, m, m2);
            i += 4;
        }

        m = MIDPOINT;
        m2 = 0;
        i = 0;
        while (i < MIDPOINT) {
            rngstep32(&_.mem, results, a ^ (a << 13), &a, &b, i + 0, m, m2);
            rngstep32(&_.mem, results, a ^ (a >> 6), &a, &b, i + 1, m, m2);
            rngstep32(&_.mem, results, a ^ (a << 2), &a, &b, i + 2, m, m2);
            rngstep32(&_.mem, results, a ^ (a >> 16), &a, &b, i + 3, m, m2);
            i += 4;
        }

        _.a = a;
        _.b = b;
    }

    /// Compare two `IsaacCore` instances for exact state equality.
    pub fn eql(other: IsaacCore): bool {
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

    /// Return a deep copy of this `IsaacCore`.
    pub fn clone(): IsaacCore {
        let memCopy: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            memCopy[i] = _.mem[i];
            i += 1;
        }
        return IsaacCore {
            mem: memCopy,
            a: _.a,
            b: _.b,
            c: _.c,
        };
    }

    /// Custom debug representation that does not expose internal state.
    pub fn debugStr(): []const u8 {
        return "IsaacCore {}";
    }

    /// Serialize this `IsaacCore` into a 1036-byte little-endian buffer.
    pub fn toBytes(): [CORE_BYTES_LEN]u8 {
        let out: [CORE_BYTES_LEN]u8 = std.mem.zeroes([CORE_BYTES_LEN]u8);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            writeU32Le(&out, i * 4, _.mem[i]);
            i += 1;
        }
        writeU32Le(&out, RAND_SIZE * 4, _.a);
        writeU32Le(&out, (RAND_SIZE + 1) * 4, _.b);
        writeU32Le(&out, (RAND_SIZE + 2) * 4, _.c);
        return out;
    }

    /// Deserialize an `IsaacCore` from a 1036-byte little-endian slice.
    pub static fn fromBytes(src: []const u8): IsaacCore! {
        if (src.len != CORE_BYTES_LEN) {
            return IsaacError.InvalidLength;
        }
        let mem: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            mem[i] = readU32Le(src, i * 4);
            i += 1;
        }
        const aVal: u32 = readU32Le(src, RAND_SIZE * 4);
        const bVal: u32 = readU32Le(src, (RAND_SIZE + 1) * 4);
        const cVal: u32 = readU32Le(src, (RAND_SIZE + 2) * 4);
        return IsaacCore {
            mem: mem,
            a: aVal,
            b: bVal,
            c: cVal,
        };
    }
}

/// Serializable snapshot of an `IsaacRng` (core + remaining buffered results).
pub struct IsaacState {
    pub core: IsaacCore;
    pub results: [RAND_SIZE]u32;
    pub len: usize;

    /// Reconstruct an `IsaacRng` from this snapshot.
    pub fn toRng(): IsaacRng! {
        if (_.len > RAND_SIZE) {
            return IsaacError.InvalidLength;
        }
        return IsaacRng.reconstruct(_.core.clone(), _.results[0.._.len]);
    }
}

/// Block-buffered wrapper around `IsaacCore` matching `rand_core::block::BlockRng`.
pub struct BlockRng32 {
    pub results: [RAND_SIZE]u32;
    pub index: usize;
    pub core: IsaacCore;

    /// Create a new `BlockRng32` wrapping `core`, initially empty (refills on first draw).
    pub static fn init(core: IsaacCore): BlockRng32 {
        return BlockRng32 {
            results: std.mem.zeroes([RAND_SIZE]u32),
            index: RAND_SIZE,
            core: core,
        };
    }

    /// Reconstruct a `BlockRng32` from a saved `core` and the slice of remaining results.
    pub static fn reconstruct(core: IsaacCore, remaining: []const u32): BlockRng32! {
        if (remaining.len > RAND_SIZE) {
            return IsaacError.InvalidLength;
        }
        let buf: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        const startIdx: usize = RAND_SIZE - remaining.len;
        let i: usize = 0;
        while (i < remaining.len) {
            buf[startIdx + i] = remaining[i];
            i += 1;
        }
        return BlockRng32 {
            results: buf,
            index: startIdx,
            core: core,
        };
    }

    /// Return the index into `results` of the next word to be consumed.
    pub fn wordOffset(): usize {
        return _.index;
    }

    /// Return the number of unconsumed 32-bit words remaining in the current block.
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

    /// Generate the next 32-bit word, refilling the block buffer when exhausted.
    pub fn nextWord(*_): u32 {
        if (_.index >= RAND_SIZE) {
            _.core.generate(&_.results);
            _.index = 0;
        }
        const value: u32 = _.results[_.index];
        _.index += 1;
        return value;
    }

    /// Generate a 64-bit word by combining two 32-bit words in little-endian order.
    pub fn nextU64FromU32(*_): u64 {
        const lo: u64 = @as(u64, _.nextWord());
        const hi: u64 = @as(u64, _.nextWord());
        return lo | (hi << 32);
    }

    /// Fill `dest` with random bytes derived from 32-bit words in little-endian order.
    pub fn fillBytes(*_, dest: []u8) {
        let offset: usize = 0;
        while (offset + 4 <= dest.len) {
            const w: u32 = _.nextWord();
            writeU32Le(dest, offset, w);
            offset += 4;
        }
        if (offset < dest.len) {
            let w: u32 = _.nextWord();
            while (offset < dest.len) {
                dest[offset] = @as(u8, @truncate(w));
                w >>= 8;
                offset += 1;
            }
        }
    }

    /// Return a deep copy of this `BlockRng32`.
    pub fn clone(): BlockRng32 {
        let resCopy: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        let i: usize = 0;
        while (i < RAND_SIZE) {
            resCopy[i] = _.results[i];
            i += 1;
        }
        return BlockRng32 {
            results: resCopy,
            index: _.index,
            core: _.core.clone(),
        };
    }

    /// Compare two `BlockRng32` instances for exact state equality.
    pub fn eql(other: BlockRng32): bool {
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

/// A random number generator that uses the ISAAC (32-bit) algorithm.
///
/// Numbers are generated in blocks of 256 32-bit words using `BlockRng32`.
pub struct IsaacRng {
    pub inner: BlockRng32;

    /// Create an `IsaacRng` from a 32-byte (256-bit) seed.
    pub static fn fromSeed(seed: [SEED_SIZE]u8): IsaacRng {
        return IsaacRng {
            inner: BlockRng32.init(IsaacCore.fromSeed(seed)),
        };
    }

    /// Create an `IsaacRng` from an arbitrary byte slice (up to 1024 bytes).
    pub static fn fromSeedSlice(bytes: []const u8): IsaacRng {
        return IsaacRng {
            inner: BlockRng32.init(IsaacCore.fromSeedSlice(bytes)),
        };
    }

    /// Create an `IsaacRng` using a `u64` as seed.
    ///
    /// If `seed == 0`, this produces the same stream of random numbers as the
    /// reference implementation when used unseeded.
    pub static fn seedFromU64(seed: u64): IsaacRng {
        return IsaacRng {
            inner: BlockRng32.init(IsaacCore.seedFromU64(seed)),
        };
    }

    /// Create an `IsaacRng` seeded from another `IsaacRng`.
    pub static fn fromRng(rng: *IsaacRng): IsaacRng {
        return IsaacRng {
            inner: BlockRng32.init(IsaacCore.fromRng(rng)),
        };
    }

    /// Fallible counterpart to `fromRng` (mirrors `SeedableRng::try_from_rng`).
    pub static fn tryFromRng(rng: *IsaacRng): IsaacRng! {
        return IsaacRng.fromRng(rng);
    }

    /// Reconstruct an `IsaacRng` from an `IsaacCore` and remaining results slice.
    pub static fn reconstruct(core: IsaacCore, remaining: []const u32): IsaacRng! {
        const blk = BlockRng32.reconstruct(core, remaining)?;
        return IsaacRng { inner: blk };
    }

    /// Return the next random `u32`.
    pub fn nextU32(*_): u32 {
        return _.inner.nextWord();
    }

    /// Fallible counterpart to `nextU32` (mirrors `TryRng::try_next_u32`).
    pub fn tryNextU32(*_): u32! {
        return _.inner.nextWord();
    }

    /// Return the next random `u64` (built from two 32-bit words, little-endian).
    pub fn nextU64(*_): u64 {
        return _.inner.nextU64FromU32();
    }

    /// Fallible counterpart to `nextU64` (mirrors `TryRng::try_next_u64`).
    pub fn tryNextU64(*_): u64! {
        return _.inner.nextU64FromU32();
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

    /// Capture a serializable `IsaacState` snapshot (mirrors serde `Serialize`).
    pub fn toState(): IsaacState {
        let res: [RAND_SIZE]u32 = std.mem.zeroes([RAND_SIZE]u32);
        const remCount: usize = _.inner.remainingCount();
        let i: usize = 0;
        while (i < remCount) {
            res[i] = _.inner.results[_.inner.index + i];
            i += 1;
        }
        return IsaacState {
            core: _.inner.core.clone(),
            results: res,
            len: remCount,
        };
    }

    /// Restore an `IsaacRng` from an `IsaacState` snapshot (mirrors serde `Deserialize`).
    pub static fn fromState(state: IsaacState): IsaacRng! {
        return state.toRng();
    }

    /// Return a deep copy of this `IsaacRng`.
    pub fn clone(): IsaacRng {
        return IsaacRng {
            inner: _.inner.clone(),
        };
    }

    /// Compare two `IsaacRng` instances for exact state equality.
    pub fn eql(other: IsaacRng): bool {
        return _.inner.eql(other.inner);
    }

    /// Custom debug representation that does not expose internal state.
    pub fn debugStr(): []const u8 {
        return "IsaacRng(BlockRng { core: IsaacCore {} })";
    }
}
