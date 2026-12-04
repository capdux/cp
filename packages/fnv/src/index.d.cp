// Type definitions for CP

import { readU16LE, readU32LE, readU64LE } from "cap:bin";
export trait Default {
    fn default(): Self;
}

export trait Hasher {
    fn finish(): u64;
    fn writeSlice(_: auto, bytes: &[]u8);
    fn writeU8(_: auto, i: u8);
    fn writeU16(_: auto, i: u16);
    fn writeU32(_: auto, i: u32);
    fn writeU64(_: auto, i: u64);
    fn writeUsize(_: auto, i: usize);
}

export trait BuildHasher {
    fn buildHasher(): H;
}

export fn mulWrap32(a: u32, b: u32): u32;
export fn mulWrap64(a: u64, b: u64): u64;
export fn rotl64By5(x: u64): u64;
export class FnvHasher {
    state: u64,
    fn new(): FnvHasher;
    fn withKey(key: u64): FnvHasher;
    fn reset(_: auto);
    fn writeByte(_: auto, b: u8);
    fn write(_: auto, data: string);
    fn writeBytes(_: auto, bytes: &[]u8);
    fn writeI8(_: auto, i: i8);
    fn writeI16(_: auto, i: i16);
    fn writeI32(_: auto, i: i32);
    fn writeI64(_: auto, i: i64);
    fn writeIsize(_: auto, i: isize);
}

export class FnvBuildHasher {
    fn new(): FnvBuildHasher;
    fn hashBytes(bytes: &[]u8): u64;
    fn hashStr(s: string): u64;
    fn hashU64(v: u64): u64;
}

export class Fnv32Hasher {
    state: u32,
    fn init(): Fnv32Hasher;
    fn withKey(key: u32): Fnv32Hasher;
    fn reset(_: auto);
    fn writeByte(_: auto, b: u8);
    fn write(_: auto, data: string);
    fn writeSlice(_: auto, bytes: &[]u8);
    fn writeU16(_: auto, v: u16);
    fn writeU32(_: auto, v: u32);
    fn writeU64(_: auto, v: u64);
    fn finish(): u32;
}

export class Fnv32BuildHasher {
    fn new(): Fnv32BuildHasher;
}

export fn fnv1a32(data: string): u32;
export fn fnv1a32Bytes(data: &[]u8): u32;
export fn fnv1a32WithKey(key: u32, data: &[]u8): u32;
export fn fnv1_32(data: &[]u8): u32;
export class Fnv64Hasher {
    state: u64,
    fn init(): Fnv64Hasher;
    fn withKey(key: u64): Fnv64Hasher;
    fn reset(_: auto);
    fn writeByte(_: auto, b: u8);
    fn write(_: auto, data: string);
    fn writeBytes(_: auto, bytes: &[]u8);
    fn finish(): u64;
}

export fn fnv1a64(data: string): u64;
export fn fnv1a64Bytes(data: &[]u8): u64;
export fn fnv1a64WithKey(key: u64, data: &[]u8): u64;
export fn fnv1_64(data: &[]u8): u64;
export class FxHasher {
    state: u64,
    fn init(): FxHasher;
    fn withSeed(seed: u64): FxHasher;
    fn reset(_: auto);
    fn writeU64(_: auto, v: u64);
    fn writeBytes(_: auto, data: string);
    fn finish(): u64;
}

export class FxBuildHasher {
    fn new(): FxBuildHasher;
}

export fn fxHash64(data: string): u64;
export fn fxHash64Bytes(data: &[]u8): u64;
export fn fxHash64WithSeed(seed: u64, data: &[]u8): u64;
export fn hashCombine64(seed: u64, value: u64): u64;
export class FnvCollectionConfig {
    initial_capacity: usize,
    hasher_builder: FnvBuildHasher,
    fn defaultConfig(): FnvCollectionConfig;
    fn withCapacity(capacity: usize): FnvCollectionConfig;
    fn buildHasher(): FnvHasher;
}

