// Type definitions for CP

export fn addWrap64(a: u64, b: u64): u64;
export fn subWrap64(a: u64, b: u64): u64;
export fn addWrap32(a: u32, b: u32): u32;
export fn mulWrap32(a: u32, b: u32): u32;
export fn negWrap32(a: u32): u32;
export fn negWrap64(a: u64): u64;
export fn mulHighU32(a: u32, b: u32): u32;
export class U128Pair {
    lo: u64,
    hi: u64,
    fn fromParts(hi: u64, lo: u64): U128Pair;
    fn fromU64(v: u64): U128Pair;
    fn isZero(): bool;
    fn lt(other: U128Pair): bool;
    fn le(other: U128Pair): bool;
    fn addWrap(other: U128Pair): U128Pair;
    fn subWrap(other: U128Pair): U128Pair;
    fn bitXor(other: U128Pair): U128Pair;
}

export fn mulWide64(a: u64, b: u64): U128Pair;
export fn mulHighU64(a: u64, b: u64): u64;
export fn mulWide64Xor(a: u64, b: u64): u64;
export fn mulHighU128(a: U128Pair, b: U128Pair): U128Pair;
export fn mulWrap128(a: U128Pair, b: U128Pair): U128Pair;
export fn i64ToOrderedU64(v: i64): u64;
export fn orderedU64ToI64(u: u64): i64;
export fn i32ToOrderedU32(v: i32): u32;
export fn orderedU32ToI32(u: u32): i32;
export fn i16ToOrderedU16(v: i16): u16;
export fn orderedU16ToI16(u: u16): i16;
export fn i8ToOrderedU8(v: i8): u8;
export fn orderedU8ToI8(u: u8): i8;
export enum BoundKind {
    Unbounded,
    Included,
    Excluded
}

export class U64Bounds {
    start_kind: BoundKind,
    start_val: u64,
    end_kind: BoundKind,
    end_val: u64,
    fn full(): U64Bounds;
    fn halfOpen(lo: u64, hi: u64): U64Bounds;
    fn inclusive(lo: u64, hi: u64): U64Bounds;
}

export class I64Bounds {
    start_kind: BoundKind,
    start_val: i64,
    end_kind: BoundKind,
    end_val: i64,
    fn full(): I64Bounds;
    fn halfOpen(lo: i64, hi: i64): I64Bounds;
    fn inclusive(lo: i64, hi: i64): I64Bounds;
}

export trait RngCore {
    fn genU32(_: auto): u32;
    fn genU64(_: auto): u64;
    fn genU128(_: auto): U128Pair;
    fn genModU32(_: auto, n: u32): u32;
    fn genModU64(_: auto, n: u64): u64;
}

export trait DefaultRng {
    fn defaultRng(): Self;
}

export class Rng {
    state: u64,
    fn new(): Rng;
    fn withSeed(seed: u64): Rng;
    fn seed(_: auto, seed: u64);
    fn getSeed(): u64;
    fn cloneRng(): Rng;
    fn nextU64(_: auto): u64;
    fn nextU32(_: auto): u32;
    fn nextBool(_: auto): bool;
    fn boolVal(_: auto): bool;
    fn fork(_: auto): Rng;
    fn u64Below(_: auto, bound: u64): u64;
    fn nextChance(_: auto, numerator: u32, denominator: u32): bool;
    fn u8Full(_: auto): u8;
    fn u8Range(_: auto, lo: u8, hi_exclusive: u8): u8;
    fn u8Inclusive(_: auto, lo: u8, hi_inclusive: u8): u8;
    fn u16Full(_: auto): u16;
    fn u16Range(_: auto, lo: u16, hi_exclusive: u16): u16;
    fn u16Inclusive(_: auto, lo: u16, hi_inclusive: u16): u16;
    fn u32Full(_: auto): u32;
    fn u32Range(_: auto, lo: u32, hi_exclusive: u32): u32;
    fn u32Inclusive(_: auto, lo: u32, hi_inclusive: u32): u32;
    fn u64Range(_: auto, lo: u64, hi_exclusive: u64): u64;
    fn u64Inclusive(_: auto, lo: u64, hi_inclusive: u64): u64;
    fn u64Bounds(_: auto, bounds: U64Bounds): u64;
    fn u128Full(_: auto): U128Pair;
    fn i8Full(_: auto): i8;
    fn i8Range(_: auto, lo: i8, hi_inclusive: i8): i8;
    fn i16Full(_: auto): i16;
    fn i16Range(_: auto, lo: i16, hi_inclusive: i16): i16;
    fn i32Full(_: auto): i32;
    fn i32Range(_: auto, lo: i32, hi_inclusive: i32): i32;
    fn i64Range(_: auto, lo: i64, hi_inclusive: i64): i64;
    fn i64Bounds(_: auto, bounds: I64Bounds): i64;
    fn usizeRange(_: auto, lo: usize, hi_exclusive: usize): usize;
    fn usizeInclusive(_: auto, lo: usize, hi_inclusive: usize): usize;
    fn isizeRange(_: auto, lo: isize, hi_inclusive: isize): isize;
    fn f32Unit(_: auto): f32;
    fn f64Unit(_: auto): f64;
    fn alphabetic(_: auto): u8;
    fn alphanumericChar(_: auto): u8;
    fn lowercase(_: auto): u8;
    fn uppercase(_: auto): u8;
    fn digit(_: auto, base: u32): u8;
    fn charRange(_: auto, lo_in: u32, hi_in: u32): u32;
    fn fillBytes(_: auto, buf: []u8);
    fn fill(_: auto, slice: []u8);
    fn shuffleU64(_: auto, slice: []u64);
    fn shuffle(_: auto, slice: []T);
    fn choice(_: auto, slice: &[]T): T?;
    fn chooseMultiple(_: auto, source: &[]T, out: []T): usize;
    fn alphanumeric(_: auto, out: []u8): string;
}

export fn globalFork(): Rng;
export fn seed(s: u64);
export fn getSeed(): u64;
export fn randBool(): bool;
export fn alphabetic(): u8;
export fn alphanumeric(): u8;
export fn lowercase(): u8;
export fn uppercase(): u8;
export fn digit(base: u32): u8;
export fn choice(slice: &[]T): T?;
export fn shuffle(slice: []T);
export fn fill(slice: []u8);
export fn chooseMultiple(source: &[]T, out: []T): usize;
export fn randU8(lo: u8, hi_exclusive: u8): u8;
export fn randI8(lo: i8, hi_inclusive: i8): i8;
export fn randU16(lo: u16, hi_exclusive: u16): u16;
export fn randI16(lo: i16, hi_inclusive: i16): i16;
export fn randU32(lo: u32, hi_exclusive: u32): u32;
export fn randI32(lo: i32, hi_inclusive: i32): i32;
export fn randU64(lo: u64, hi_exclusive: u64): u64;
export fn randI64(lo: i64, hi_inclusive: i64): i64;
export fn randU128(): U128Pair;
export fn randUsize(lo: usize, hi_exclusive: usize): usize;
export fn randIsize(lo: isize, hi_inclusive: isize): isize;
export fn randChar(lo: u32, hi_inclusive: u32): u32;
export fn randF32(): f32;
export fn randF64(): f64;
export fn platformSeedHint(): u64;
