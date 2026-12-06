// Type definitions for CP

export error EntropyError { InsufficientEntropy }

export fn nextEntropyWord(): u64;
export fn seedSystemEntropy(seed: u64);
export fn systemEntropy(out: []u8);
export fn rdseedEntropy(out: []u8): usize?;
export fn backupEntropy(out: []u8);
export fn u64ToNeBytes(v: u64): [8]u8;
export fn u64FromNeBytes(b: &[]u8): u64;
export fn u32ToNeBytes(v: u32): [4]u8;
export fn u32FromNeBytes(b: &[]u8): u32;
export fn u16FromNeBytes(b: &[]u8): u16;
export fn u128FromNeBytes(b: &[]u8): u128;
export fn rotl32(v: u32, shift: u5): u32;
export enum BoundKind {
    Included,
    Excluded,
    Unbounded
}

export class RangeBoundsU64 {
    start_kind: BoundKind,
    start_val: u64,
    end_kind: BoundKind,
    end_val: u64,
    fn halfOpen(start: u64, end: u64): RangeBoundsU64;
    fn inclusive(start: u64, end: u64): RangeBoundsU64;
    fn from(start: u64): RangeBoundsU64;
    fn to(end: u64): RangeBoundsU64;
}

export class RangeBoundsI64 {
    start_kind: BoundKind,
    start_val: i64,
    end_kind: BoundKind,
    end_val: i64,
    fn halfOpen(start: i64, end: i64): RangeBoundsI64;
    fn inclusive(start: i64, end: i64): RangeBoundsI64;
    fn from(start: i64): RangeBoundsI64;
    fn to(end: i64): RangeBoundsI64;
}

export trait Rng {
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU8(_: auto): u8;
    fn generateU16(_: auto): u16;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
    fn generateU128(_: auto): u128;
    fn generateBool(_: auto): bool;
    fn generateF32(_: auto): f32;
    fn generateF64(_: auto): f64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn shuffle(_: auto, target: []u64);
}

export trait SeedableRng {
    fn reseedBytes(_: auto, seed: &[]u8);
}

export trait RandomGen {
    fn fromRandomBytes(bytes: &[]u8): Self;
}

export trait RandomRange {
    fn fromRangeSample(sample: u64, lower: u64, upper: u64): u64;
}

export fn satAddU64(a: u64, b: u64): u64;
export fn satSubU64(a: u64, b: u64): u64;
export fn satAddI64(a: i64, b: i64): i64;
export fn satSubI64(a: i64, b: i64): i64;
export fn chachaQuarterRound(state: []u32, a: usize, b: usize, c: usize, d: usize);
export fn chachaPack(unpacked: &[]u8, idx: usize): u32;
export fn chachaBlock(input: [16]u32, rounds: u8): [16]u32;
export fn chachaInit(key: [32]u8, ctr: [8]u8, nonce: [8]u8): [16]u32;
export fn chachaIncrementCounter(state: []u32): bool;
export class WyRand {
    seed: u64,
    fn new(): WyRand;
    fn newSeed(seed: u64): WyRand;
    fn rand(_: auto): [8]u8;
    fn reseed(_: auto, seed: [8]u8);
    fn reseedBytes(_: auto, seed: &[]u8);
    fn clone(): WyRand;
    fn zeroize(_: auto);
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU8(_: auto): u8;
    fn generateU16(_: auto): u16;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
    fn generateU128(_: auto): u128;
    fn generateI8(_: auto): i8;
    fn generateI16(_: auto): i16;
    fn generateI32(_: auto): i32;
    fn generateI64(_: auto): i64;
    fn generateI128(_: auto): i128;
    fn generateBool(_: auto): bool;
    fn generateF32(_: auto): f32;
    fn generateF64(_: auto): f64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn generateRangeInclusive(_: auto, lower: u64, upper: u64): u64;
    fn generateRangeBoundsU64(_: auto, bounds: RangeBoundsU64): u64;
    fn generateRangeI64(_: auto, lower: i64, upper: i64): i64;
    fn generateRangeBoundsI64(_: auto, bounds: RangeBoundsI64): i64;
    fn shuffle(_: auto, target: []u64);
    fn shuffleI32(_: auto, target: []i32);
    fn shuffleU8(_: auto, target: []u8);
}

export class Pcg64 {
    seed: u128,
    state: u128,
    inc: u128,
    fn new(): Pcg64;
    fn newSeed(seed: u128): Pcg64;
    fn step(_: auto);
    fn rand128(_: auto): u64;
    fn rand(_: auto): [8]u8;
    fn reseed(_: auto, seed: [16]u8);
    fn reseedBytes(_: auto, seed: &[]u8);
    fn clone(): Pcg64;
    fn zeroize(_: auto);
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU8(_: auto): u8;
    fn generateU16(_: auto): u16;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
    fn generateU128(_: auto): u128;
    fn generateBool(_: auto): bool;
    fn generateF32(_: auto): f32;
    fn generateF64(_: auto): f64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn shuffle(_: auto, target: []u64);
}

export class ChaCha {
    state: [16]u32,
    rounds: u8,
    fn new(rounds: u8): ChaCha;
    fn newKey(rounds: u8, key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha;
    fn counter(): u64;
    fn rand(_: auto): [64]u8;
    fn reseed(_: auto, seed: [40]u8);
    fn reseedBytes(_: auto, seed: &[]u8);
    fn clone(): ChaCha;
    fn zeroize(_: auto);
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU8(_: auto): u8;
    fn generateU16(_: auto): u16;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
    fn generateU128(_: auto): u128;
    fn generateBool(_: auto): bool;
    fn generateF32(_: auto): f32;
    fn generateF64(_: auto): f64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn shuffle(_: auto, target: []u64);
}

export class ChaCha8 {
    inner: ChaCha,
    fn new(): ChaCha8;
    fn newKey(key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha8;
    fn rand(_: auto): [64]u8;
    fn reseed(_: auto, seed: [40]u8);
    fn reseedBytes(_: auto, seed: &[]u8);
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU8(_: auto): u8;
    fn generateU16(_: auto): u16;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
    fn generateU128(_: auto): u128;
    fn generateBool(_: auto): bool;
    fn generateF32(_: auto): f32;
    fn generateF64(_: auto): f64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn shuffle(_: auto, target: []u64);
    fn counter(): u64;
    fn clone(): ChaCha8;
    fn zeroize(_: auto);
}

export class ChaCha12 {
    inner: ChaCha,
    fn new(): ChaCha12;
    fn newKey(key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha12;
    fn rand(_: auto): [64]u8;
    fn reseed(_: auto, seed: [40]u8);
    fn reseedBytes(_: auto, seed: &[]u8);
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU8(_: auto): u8;
    fn generateU16(_: auto): u16;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
    fn generateU128(_: auto): u128;
    fn generateBool(_: auto): bool;
    fn generateF32(_: auto): f32;
    fn generateF64(_: auto): f64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn shuffle(_: auto, target: []u64);
    fn counter(): u64;
    fn clone(): ChaCha12;
    fn zeroize(_: auto);
}

export class ChaCha20 {
    inner: ChaCha,
    fn new(): ChaCha20;
    fn newKey(key: [32]u8, ctr: [8]u8, nonce: [8]u8): ChaCha20;
    fn rand(_: auto): [64]u8;
    fn reseed(_: auto, seed: [40]u8);
    fn reseedBytes(_: auto, seed: &[]u8);
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU8(_: auto): u8;
    fn generateU16(_: auto): u16;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
    fn generateU128(_: auto): u128;
    fn generateBool(_: auto): bool;
    fn generateF32(_: auto): f32;
    fn generateF64(_: auto): f64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn shuffle(_: auto, target: []u64);
    fn counter(): u64;
    fn clone(): ChaCha20;
    fn zeroize(_: auto);
}

export class BufferedWyRand {
    rng: WyRand,
    buf: [8]u8,
    buf_pos: usize,
    buf_len: usize,
    fn new(rng: WyRand): BufferedWyRand;
    fn intoInner(): WyRand;
    fn buffered(): usize;
    fn fillBytes(_: auto, output: []u8);
    fn rand(_: auto): [8]u8;
    fn reseed(_: auto, seed: [8]u8);
    fn generateU8(_: auto): u8;
    fn generateU32(_: auto): u32;
    fn generateU64(_: auto): u64;
}

export class BufferedChaCha20 {
    rng: ChaCha20,
    buf: [64]u8,
    buf_pos: usize,
    buf_len: usize,
    fn new(rng: ChaCha20): BufferedChaCha20;
    fn intoInner(): ChaCha20;
    fn buffered(): usize;
    fn fillBytes(_: auto, output: []u8);
    fn rand(_: auto): [64]u8;
    fn reseed(_: auto, seed: [40]u8);
}

export class TlsWyRand {
    dummy: u8,
    fn rand(_: auto): [8]u8;
    fn reseed(_: auto, seed: [8]u8);
    fn fillBytes(_: auto, buffer: []u8);
    fn generateU64(_: auto): u64;
    fn generateRange(_: auto, lower: u64, upper: u64): u64;
    fn shuffle(_: auto, target: []u64);
}

export fn tlsRng(): TlsWyRand;
