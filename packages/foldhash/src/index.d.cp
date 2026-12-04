// Type definitions for CP

import { readU64LE } from "cap:bin";
export fn makeU64(hi: u32, lo: u32): u64;
export fn addWrap64(a: u64, b: u64): u64;
export fn foldedMultiply(x: u64, y: u64): u64;
export fn foldedMultiply32BitApprox(x: u64, y: u64): u64;
export fn rotateRight(x: u64, r: u32): u64;
export fn rotateRight32Halves(x: u64, r: u32): u64;
export fn loadU64(bytes: &[]u8, offset: usize): u64;
export fn loadU32(bytes: &[]u8, offset: usize): u32;
export fn byteShift64(idx: u8): u64;
export fn initFoldSeed(seed: u64): u64;
export fn initAccum(seed: u64): u64;
export fn hashBytesShort(bytes: &[]u8, accumulator: u64, seeds: [6]u64): u64;
export fn hashBytesMedium(bytes: &[]u8, accumulator: u64, seeds: [6]u64): u64;
export fn hashBytesLong(bytes: &[]u8, accumulator: u64, seeds: [6]u64): u64;
export fn mixSeed(x: u64): u64;
export fn mixSeed3(x: u64): u64;
export class SharedSeed {
    seeds: [6]u64,
    fn globalFixed(): SharedSeed;
    fn globalRandom(): SharedSeed;
    fn fromU64(seed: u64): SharedSeed;
}

export fn genPerHasherSeed(): u64;
export fn generateGlobalSeed(): SharedSeed;
export class GlobalSeed {
    initialized: u8,
    fn new(): GlobalSeed;
    fn get(): SharedSeed;
}

export trait Hasher {
    fn finish(): u64;
    fn write(_: auto, bytes: &[]u8);
    fn writeU8(_: auto, i: u8);
    fn writeU16(_: auto, i: u16);
    fn writeU32(_: auto, i: u32);
    fn writeU64(_: auto, i: u64);
    fn writeU128(_: auto, lo: u64, hi: u64);
    fn writeUsize(_: auto, i: usize);
    fn writeStr(_: auto, s: string);
}

export trait BuildHasher {
    fn buildHasher(): H;
    fn hashOneBytes(bytes: &[]u8): u64;
    fn hashOneU64(v: u64): u64;
}

export trait HashMapExt {
    fn newMap(): Self;
    fn withCapacity(capacity: usize): Self;
}

export trait HashSetExt {
    fn newSet(): Self;
    fn withCapacity(capacity: usize): Self;
}

export class FastFoldHasher {
    accumulator: u64,
    sponge_lo: u64,
    sponge_hi: u64,
    sponge_len: u8,
    seeds: [6]u64,
    fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed): FastFoldHasher;
    fn writeNum(_: auto, x: u64, bits: u8);
}

export class FastRandomState {
    per_hasher_seed: u64,
    global_seed: GlobalSeed,
    fn default(): FastRandomState;
}

export class FastSeedableRandomState {
    per_hasher_seed: u64,
    shared_seed: SharedSeed,
    fn default(): FastSeedableRandomState;
    fn random(): FastSeedableRandomState;
    fn fixed(): FastSeedableRandomState;
    fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed): FastSeedableRandomState;
}

export class FastFixedState {
    per_hasher_seed: u64,
    fn default(): FastFixedState;
    fn withSeed(per_hasher_seed: u64): FastFixedState;
}

export class QualityFoldHasher {
    inner: FastFoldHasher,
    fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed): QualityFoldHasher;
}

export class QualityRandomState {
    inner: FastRandomState,
    fn default(): QualityRandomState;
}

export class QualitySeedableRandomState {
    inner: FastSeedableRandomState,
    fn default(): QualitySeedableRandomState;
    fn random(): QualitySeedableRandomState;
    fn fixed(): QualitySeedableRandomState;
    fn withSeed(per_hasher_seed: u64, shared_seed: SharedSeed): QualitySeedableRandomState;
}

export class QualityFixedState {
    inner: FastFixedState,
    fn default(): QualityFixedState;
    fn withSeed(per_hasher_seed: u64): QualityFixedState;
}

export class FoldHasher {
    accum: u64,
    sponge: u64,
    sponge_len: u8,
    fold_seed: u64,
    quality: bool,
    total_len: u64,
    fn initFast(seed: u64): FoldHasher;
    fn initQuality(seed: u64): FoldHasher;
    fn writeU8(_: auto, v: u8);
    fn writeU32(_: auto, v: u32);
    fn writeU64(_: auto, v: u64);
    fn writeBytes(_: auto, data: &[]u8);
    fn finish(): u64;
}

export fn hashBytesFast(data: &[]u8, seed: u64): u64;
export fn hashBytesQuality(data: &[]u8, seed: u64): u64;
export fn hashU64(v: u64, seed: u64): u64;
export fn defaultFastRandomState(): FastRandomState;
export fn defaultQualityRandomState(): QualityRandomState;
