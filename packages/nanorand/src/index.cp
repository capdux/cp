// Source: crates.io/nanorand@0.8.0 (https://github.com/Absolucy/nanorand-rs, Zlib) | Upstream LOC: 1102 -> CP LOC: 1045 (94.8%)

pub err EntropyError {
    InsufficientEntropy,
}

let g_entropy_state: u64 = 0x9e3779b97f4a7c15;

fn nextEntropyWord(): u64 {
    g_entropy_state = g_entropy_state +% 0x9e3779b97f4a7c15;
    let z: u64 = g_entropy_state;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

pub fn seedSystemEntropy(seed: u64) {
    g_entropy_state = seed ^ 0x9e3779b97f4a7c15;
}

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

pub fn rdseedEntropy(out: []u8): usize? {
    * = out;
    return null;
}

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

pub enum BoundKind {
    Included,
    Excluded,
    Unbounded,
}

pub struct RangeBoundsU64 {
    pub start_kind: BoundKind,
    pub start_val: u64,
    pub end_kind: BoundKind,
    pub end_val: u64,
    pub static fn halfOpen(start: u64, end: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }
    pub static fn inclusive(start: u64, end: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Included,
            end_val: end,
        };
    }
    pub static fn from(start: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Unbounded,
            end_val: 0,
        };
    }
    pub static fn to(end: u64): RangeBoundsU64 {
        return RangeBoundsU64 {
            start_kind: BoundKind.Unbounded,
            start_val: 0,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }
}

pub struct RangeBoundsI64 {
    pub start_kind: BoundKind,
    pub start_val: i64,
    pub end_kind: BoundKind,
    pub end_val: i64,
    pub static fn halfOpen(start: i64, end: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }
    pub static fn inclusive(start: i64, end: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Included,
            end_val: end,
        };
    }
    pub static fn from(start: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Included,
            start_val: start,
            end_kind: BoundKind.Unbounded,
            end_val: 0,
        };
    }
    pub static fn to(end: i64): RangeBoundsI64 {
        return RangeBoundsI64 {
            start_kind: BoundKind.Unbounded,
            start_val: 0,
            end_kind: BoundKind.Excluded,
            end_val: end,
        };
    }
}

pub trait Rng {
    fn fillBytes(*_, buffer: []u8);
    fn generateU8(*_): u8;
    fn generateU16(*_): u16;
    fn generateU32(*_): u32;
    fn generateU64(*_): u64;
    fn generateU128(*_): u128;
    fn generateBool(*_): bool;
    fn generateF32(*_): f32;
    fn generateF64(*_): f64;
    fn generateRange(*_, lower: u64, upper: u64): u64;
    fn shuffle(*_, target: []u64);
}

pub trait SeedableRng {
    fn reseedBytes(*_, seed: []const u8);
}

pub trait RandomGen {
    fn fromRandomBytes(bytes: []const u8): Self;
}

pub trait RandomRange {
    fn fromRangeSample(sample: u64, lower: u64, upper: u64): u64;
}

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

pub const CHACHA_TAU: [16]u8 = [
    'e', 'x', 'p', 'a', 'n', 'd', ' ', '3',
    '2', '-', 'b', 'y', 't', 'e', ' ', 'k',
];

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

pub fn chachaPack(unpacked: []const u8, idx: usize): u32 {
    return (unpacked[idx] as u32)
        | ((unpacked[idx + 1] as u32) << 8)
        | ((unpacked[idx + 2] as u32) << 16)
        | ((unpacked[idx + 3] as u32) << 24);
}

pub fn chachaBlock(input: [16]u32, rounds: u8): [16]u32 {
    let x: [16]u32 = [0; 16];
    let ci: usize = 0;
    while (ci < 16) {
        x[ci] = input[ci];
        ci += 1;
    }
    let r: u8 = 0;
    while (r + 1 < rounds) {
        chachaQuarterRound(x[0..16], 0, 4, 8, 12);
        chachaQuarterRound(x[0..16], 1, 5, 9, 13);
        chachaQuarterRound(x[0..16], 2, 6, 10, 14);
        chachaQuarterRound(x[0..16], 3, 7, 11, 15);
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
    state[12] = chachaPack(ctr[0..8], 0);
    state[13] = chachaPack(ctr[0..8], 4);
    state[14] = chachaPack(nonce[0..8], 0);
    state[15] = chachaPack(nonce[0..8], 4);
    return state;
}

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

pub struct WyRand {
    pub seed: u64,
    pub static fn new(): WyRand {
        let entropy: [8]u8 = [0; 8];
        systemEntropy(entropy[0..8]);
        return WyRand { seed: u64FromNeBytes(entropy[0..8]) };
    }
    pub static fn newSeed(seed: u64): WyRand {
        return WyRand { seed: seed };
    }
    pub fn rand(*_): [8]u8 {
        _.seed = _.seed +% 0xa0761d6478bd642f;
        const t: u128 = (_.seed as u128) *% ((_.seed ^ 0xe7037ed1a0b428db) as u128);
        const ret: u64 = ((t >> 64) ^ t) as u64;
        return u64ToNeBytes(ret);
    }
    pub fn reseed(*_, seed: [8]u8) {
        _.seed = u64FromNeBytes(seed[0..8]);
    }
    pub fn reseedBytes(*_, seed: []const u8) {
        let buf: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8 && i < seed.len) {
            buf[i] = seed[i];
            i += 1;
        }
        _.seed = u64FromNeBytes(buf[0..8]);
    }
    pub fn clone(): WyRand {
        return WyRand { seed: _.seed };
    }
    pub fn zeroize(*_) {
        _.seed = 0;
    }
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
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }
    pub fn generateU16(*_): u16 {
        let b: [2]u8 = [0; 2];
        _.fillBytes(b[0..2]);
        return u16FromNeBytes(b[0..2]);
    }
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }
    pub fn generateU64(*_): u64 {
        const b = _.rand();
        return u64FromNeBytes(b[0..8]);
    }
    pub fn generateU128(*_): u128 {
        let b: [16]u8 = [0; 16];
        _.fillBytes(b[0..16]);
        return u128FromNeBytes(b[0..16]);
    }
    pub fn generateI8(*_): i8 {
        return @bitCast(_.generateU8());
    }
    pub fn generateI16(*_): i16 {
        return @bitCast(_.generateU16());
    }
    pub fn generateI32(*_): i32 {
        return @bitCast(_.generateU32());
    }
    pub fn generateI64(*_): i64 {
        return @bitCast(_.generateU64());
    }
    pub fn generateI128(*_): i128 {
        return @bitCast(_.generateU128());
    }
    pub fn generateBool(*_): bool {
        return _.generateU8() < 0x80;
    }
    pub fn generateF32(*_): f32 {
        return (_.generateU32() as f32) / (U32_MAX as f32);
    }
    pub fn generateF64(*_): f64 {
        return (_.generateU64() as f64) / (U64_MAX as f64);
    }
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
    pub fn generateRangeInclusive(*_, lower: u64, upper: u64): u64 {
        if (upper <= lower) return lower;
        if (lower == 0 && upper == U64_MAX) return _.generateU64();
        return _.generateRange(lower, satAddU64(upper, 1));
    }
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
    pub fn generateRangeI64(*_, lower: i64, upper: i64): i64 {
        if (upper <= lower) return lower;
        const adj_upper: i64 = satSubI64(upper, 1);
        const u_lower: u64 = @bitCast(lower -% I64_MIN);
        const u_upper: u64 = @bitCast(adj_upper -% I64_MIN);
        const sampled: u64 = _.generateRangeInclusive(u_lower, u_upper);
        const min_u: u64 = I64_MIN_BITS;
        return @bitCast(sampled +% min_u);
    }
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

pub const PCG_DEFAULT_MULTIPLIER_128: u128 = 47026247687942121848144207491837523525;

pub struct Pcg64 {
    pub seed: u128,
    pub state: u128,
    pub inc: u128,
    pub static fn new(): Pcg64 {
        let entropy: [16]u8 = [0; 16];
        systemEntropy(entropy[0..16]);
        return Pcg64 {
            seed: u128FromNeBytes(entropy[0..16]),
            state: 0,
            inc: 0,
        };
    }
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
    pub fn rand(*_): [8]u8 {
        const ret: u64 = _.rand128();
        _.seed = _.state ^ ((ret as u128) >> 64);
        return u64ToNeBytes(ret);
    }
    pub fn reseed(*_, seed: [16]u8) {
        _.seed = u128FromNeBytes(seed[0..16]);
    }
    pub fn reseedBytes(*_, seed: []const u8) {
        let buf: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16 && i < seed.len) {
            buf[i] = seed[i];
            i += 1;
        }
        _.seed = u128FromNeBytes(buf[0..16]);
    }
    pub fn clone(): Pcg64 {
        return Pcg64 { seed: _.seed, state: _.state, inc: _.inc };
    }
    pub fn zeroize(*_) {
        _.seed = 0;
        _.state = 0;
        _.inc = 0;
    }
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
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }
    pub fn generateU16(*_): u16 {
        let b: [2]u8 = [0; 2];
        _.fillBytes(b[0..2]);
        return u16FromNeBytes(b[0..2]);
    }
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }
    pub fn generateU64(*_): u64 {
        const b = _.rand();
        return u64FromNeBytes(b[0..8]);
    }
    pub fn generateU128(*_): u128 {
        let b: [16]u8 = [0; 16];
        _.fillBytes(b[0..16]);
        return u128FromNeBytes(b[0..16]);
    }
    pub fn generateBool(*_): bool {
        return _.generateU8() < 0x80;
    }
    pub fn generateF32(*_): f32 {
        return (_.generateU32() as f32) / (U32_MAX as f32);
    }
    pub fn generateF64(*_): f64 {
        return (_.generateU64() as f64) / (U64_MAX as f64);
    }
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

pub struct ChaCha {
    pub state: [16]u32,
    pub rounds: u8,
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
    pub static fn newKey(rounds: u8, key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha {
        return ChaCha {
            state: chachaInit(key, ctr, nonce),
            rounds: rounds,
        };
    }
    pub fn counter(): u64 {
        return ((_.state[13] as u64) << 32) | (_.state[12] as u64);
    }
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
    pub fn reseedBytes(*_, seed: []const u8) {
        let buf: [40]u8 = [0; 40];
        let i: usize = 0;
        while (i < 40 && i < seed.len) {
            buf[i] = seed[i];
            i += 1;
        }
        _.reseed(buf);
    }
    pub fn clone(): ChaCha {
        return ChaCha { state: _.state, rounds: _.rounds };
    }
    pub fn zeroize(*_) {
        let i: usize = 0;
        while (i < 16) {
            _.state[i] = 0;
            i += 1;
        }
    }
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
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }
    pub fn generateU16(*_): u16 {
        let b: [2]u8 = [0; 2];
        _.fillBytes(b[0..2]);
        return u16FromNeBytes(b[0..2]);
    }
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }
    pub fn generateU64(*_): u64 {
        let b: [8]u8 = [0; 8];
        _.fillBytes(b[0..8]);
        return u64FromNeBytes(b[0..8]);
    }
    pub fn generateU128(*_): u128 {
        let b: [16]u8 = [0; 16];
        _.fillBytes(b[0..16]);
        return u128FromNeBytes(b[0..16]);
    }
    pub fn generateBool(*_): bool {
        return _.generateU8() < 0x80;
    }
    pub fn generateF32(*_): f32 {
        return (_.generateU32() as f32) / (U32_MAX as f32);
    }
    pub fn generateF64(*_): f64 {
        return (_.generateU64() as f64) / (U64_MAX as f64);
    }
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

pub struct BufferedWyRand {
    pub rng: WyRand,
    buf: [8]u8,
    buf_pos: usize,
    buf_len: usize,
    pub static fn new(rng: WyRand): BufferedWyRand {
        return BufferedWyRand {
            rng: rng,
            buf: [0; 8],
            buf_pos: 0,
            buf_len: 0,
        };
    }
    pub fn intoInner(): WyRand {
        return _.rng;
    }
    pub fn buffered(): usize {
        return _.buf_len - _.buf_pos;
    }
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
    pub fn rand(*_): [8]u8 {
        let out: [8]u8 = [0; 8];
        _.fillBytes(out[0..8]);
        return out;
    }
    pub fn reseed(*_, seed: [8]u8) {
        _.rng.reseed(seed);
    }
    pub fn generateU8(*_): u8 {
        let b: [1]u8 = [0; 1];
        _.fillBytes(b[0..1]);
        return b[0];
    }
    pub fn generateU32(*_): u32 {
        let b: [4]u8 = [0; 4];
        _.fillBytes(b[0..4]);
        return u32FromNeBytes(b[0..4]);
    }
    pub fn generateU64(*_): u64 {
        let b: [8]u8 = [0; 8];
        _.fillBytes(b[0..8]);
        return u64FromNeBytes(b[0..8]);
    }
}

pub struct BufferedChaCha20 {
    pub rng: ChaCha20,
    buf: [64]u8,
    buf_pos: usize,
    buf_len: usize,
    pub static fn new(rng: ChaCha20): BufferedChaCha20 {
        return BufferedChaCha20 {
            rng: rng,
            buf: [0; 64],
            buf_pos: 0,
            buf_len: 0,
        };
    }
    pub fn intoInner(): ChaCha20 {
        return _.rng;
    }
    pub fn buffered(): usize {
        return _.buf_len - _.buf_pos;
    }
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
    pub fn rand(*_): [64]u8 {
        let out: [64]u8 = [0; 64];
        _.fillBytes(out[0..64]);
        return out;
    }
    pub fn reseed(*_, seed: [40]u8) {
        _.rng.reseed(seed);
    }
}

let g_tls_wyrand_inited: bool = false;
let g_tls_wyrand_seed: u64 = 0x243f6a8885a308d3;

pub struct TlsWyRand {
    pub dummy: u8,
    pub fn rand(*_): [8]u8 {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        const out = tmp.rand();
        g_tls_wyrand_seed = tmp.seed;
        return out;
    }
    pub fn reseed(*_, seed: [8]u8) {
        g_tls_wyrand_seed = u64FromNeBytes(seed[0..8]);
        g_tls_wyrand_inited = true;
    }
    pub fn fillBytes(*_, buffer: []u8) {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        tmp.fillBytes(buffer);
        g_tls_wyrand_seed = tmp.seed;
    }
    pub fn generateU64(*_): u64 {
        const b = _.rand();
        return u64FromNeBytes(b[0..8]);
    }
    pub fn generateRange(*_, lower: u64, upper: u64): u64 {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        const val = tmp.generateRange(lower, upper);
        g_tls_wyrand_seed = tmp.seed;
        return val;
    }
    pub fn shuffle(*_, target: []u64) {
        let tmp = WyRand.newSeed(g_tls_wyrand_seed);
        tmp.shuffle(target);
        g_tls_wyrand_seed = tmp.seed;
    }
}

pub fn tlsRng(): TlsWyRand {
    if (!g_tls_wyrand_inited) {
        let fresh = WyRand.new();
        g_tls_wyrand_seed = fresh.seed;
        g_tls_wyrand_inited = true;
    }
    return TlsWyRand { dummy: 0 };
}
