// Type definitions for CP

import { readU16LE, readU32LE, readU64LE } from "cap:bin";
export trait Hasher {
    fn finish(): u64;
    fn write(_: auto, bytes: &[]u8);
    fn writeU8(_: auto, i: u8);
    fn writeU16(_: auto, i: u16);
    fn writeU32(_: auto, i: u32);
    fn writeU64(_: auto, i: u64);
    fn writeU128(_: auto, i: u128);
    fn writeUsize(_: auto, i: usize);
}

export trait BuildHasher {
    fn buildHasher(): FxHasher;
    fn hashOneU64(val: u64): u64;
    fn hashOneBytes(bytes: &[]u8): u64;
    fn hashOneStr(s: string): u64;
}

export fn fxhMul64(a: u64, b: u64): u64;
export fn fxhMul32(a: u32, b: u32): u32;
export fn fxhRotl64By5(x: u64): u64;
export fn fxhRotl32By5(x: u32): u32;
export fn rotl64By26(x: u64): u64;
export fn rotl32By15(x: u32): u32;
export fn rotr64By32(x: u64): u64;
export fn splitmix64Step(x: u64): u64;
export fn fxhAddWord64(hash: u64, word: u64): u64;
export fn fxhAddWord32(hash: u32, word: u32): u32;
export fn fxhHashSlice64(hash: u64, data: &[]u8): u64;
export fn fxhHashSlice32(hash: u32, data: &[]u8): u32;
export fn multiplyMix64(x: u64, y: u64): u64;
export fn multiplyMix32(x: u64, y: u64): u64;
export fn multiplyMix(x: u64, y: u64): u64;
export fn hashBytes(bytes: &[]u8): u64;
export class FxHasher {
    hash: usize,
    fn withSeed(seed: usize): FxHasher;
    fn new(): FxHasher;
    fn addToHash(_: auto, i: usize);
    fn write(_: auto, bytes: &[]u8);
    fn writeU8(_: auto, i: u8);
    fn writeU16(_: auto, i: u16);
    fn writeU32(_: auto, i: u32);
    fn writeU64(_: auto, i: u64);
    fn writeU128(_: auto, i: u128);
    fn writeUsize(_: auto, i: usize);
    fn writeI8(_: auto, i: i8);
    fn writeI16(_: auto, i: i16);
    fn writeI32(_: auto, i: i32);
    fn writeI64(_: auto, i: i64);
    fn writeI128(_: auto, i: i128);
    fn writeIsize(_: auto, i: isize);
    fn writeLengthPrefix(_: auto, _len: usize);
    fn writeStr(_: auto, s: string);
    fn finish(): u64;
    fn reset(_: auto);
}

export class FxBuildHasher {
    _marker: u8,
    fn new(): FxBuildHasher;
    fn buildHasher(): FxHasher;
    fn hashOneU8(v: u8): u64;
    fn hashOneU16(v: u16): u64;
    fn hashOneU32(v: u32): u64;
    fn hashOneU64(v: u64): u64;
    fn hashOneU128(v: u128): u64;
    fn hashOneUsize(v: usize): u64;
    fn hashOneI64(v: i64): u64;
    fn hashOneBytes(bytes: &[]u8): u64;
    fn hashOneStr(s: string): u64;
}

export class FxSeededState {
    seed: usize,
    fn withSeed(seed: usize): FxSeededState;
    fn buildHasher(): FxHasher;
    fn hashOneU64(val: u64): u64;
    fn hashOneBytes(bytes: &[]u8): u64;
    fn hashOneStr(s: string): u64;
}

export class FxRandomState {
    seed: usize,
    fn new(): FxRandomState;
    fn withEntropy(entropy: usize): FxRandomState;
    fn buildHasher(): FxHasher;
    fn hashOneU64(val: u64): u64;
    fn hashOneBytes(bytes: &[]u8): u64;
    fn hashOneStr(s: string): u64;
}

export class FxHasher64 {
    hash: u64,
    fn new(): FxHasher64;
    fn withSeed(seed: u64): FxHasher64;
    fn writeUsize(_: auto, v: usize);
    fn writeU64(_: auto, v: u64);
    fn writeU32(_: auto, v: u32);
    fn writeBytes(_: auto, data: []u8);
    fn writeStr(_: auto, s: string);
    fn finish(): u64;
    fn reset(_: auto);
}

export class FxHasher32 {
    hash: u32,
    fn new(): FxHasher32;
    fn withSeed(seed: u32): FxHasher32;
    fn writeU32(_: auto, v: u32);
    fn writeBytes(_: auto, data: []u8);
    fn writeStr(_: auto, s: string);
    fn finish(): u32;
    fn reset(_: auto);
}

export fn fxHash64(data: []u8): u64;
export fn fxHash64Str(s: string): u64;
export fn fxHash32(data: []u8): u32;
export fn fxHashOneU64(val: u64): u64;
export fn fxHashOneBytes(bytes: &[]u8): u64;
export fn fxHashOneStr(s: string): u64;
export fn fxBucketIndex(hash: u64, bucket_count: usize): usize;
export fn verifyHashU64(value: u64, expected: u64): bool;
export fn verifyHashBytes(bytes: &[]u8, expected: u64): bool;
