// konst/src/option.cp — Const Option combinators, unwrap/map/filter/zip/and/or, and OptionIter.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/option.rs`, `src/option/option_iterators.rs`).

import { Ordering, eqBytes, cmpBytes } from "./ordering.cp";

pub struct Opt<T> {
    has_value: bool = false;
    value: T = undefined;

    pub static fn some(v: T): Opt<T> {
        return Opt<T>{ has_value: true, value: v };
    }

    pub static fn none(): Opt<T> {
        return Opt<T>{ has_value: false, value: undefined };
    }

    pub static fn fromNullable(v: T?): Opt<T> {
        if (inner := v) { return Opt<T>.some(inner); }
        return Opt<T>.none();
    }

    pub fn isSome(): bool { return _.has_value; }
    pub fn isNone(): bool { return !_.has_value; }

    pub fn unwrapOr(default_val: T): T {
        if (_.has_value) { return _.value; }
        return default_val;
    }

    pub fn toNullable(): T? {
        if (_.has_value) { return _.value; }
        return null;
    }

    pub fn orOpt(other: Opt<T>): Opt<T> {
        if (_.has_value) { return _; }
        return other;
    }

    pub fn andOpt(other: Opt<T>): Opt<T> {
        if (_.has_value) { return other; }
        return Opt<T>.none();
    }

    pub fn xorOpt(other: Opt<T>): Opt<T> {
        if (_.has_value && !other.has_value) { return _; }
        if (!_.has_value && other.has_value) { return other; }
        return Opt<T>.none();
    }

    pub fn take(*_): Opt<T> {
        const prev = _.*;
        _.has_value = false;
        return prev;
    }

    pub fn replace(*_, val: T): Opt<T> {
        const prev = _.*;
        _.has_value = true;
        _.value = val;
        return prev;
    }

    pub fn insert(*_, val: T): T {
        _.has_value = true;
        _.value = val;
        return val;
    }

    pub fn getOrInsert(*_, val: T): T {
        if (!_.has_value) {
            _.has_value = true;
            _.value = val;
        }
        return _.value;
    }

    pub fn iter(): OptIter<T> {
        return OptIter<T>{ item: _ };
    }
}

pub struct OptIter<T> {
    item: Opt<T> = Opt<T>.none();

    pub fn next(*_): T? {
        if (_.item.has_value) {
            _.item.has_value = false;
            return _.item.value;
        }
        return null;
    }

    pub fn nextBack(*_): T? {
        return _.next();
    }

    pub fn len(): usize {
        return if (_.item.has_value) 1 else 0;
    }

    pub fn isEmpty(): bool {
        return !_.item.has_value;
    }
}

pub fn optStrUnwrapOr(opt: ([]const u8)?, fallback: []const u8): []const u8 {
    if (v := opt) { return v; }
    return fallback;
}

pub fn optStrIsSomeAndNonEmpty(opt: ([]const u8)?): bool {
    if (v := opt) { return v.len > 0; }
    return false;
}

pub fn optStrEq(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (av := a) {
        if (bv := b) { return eqBytes(av, bv); }
        return false;
    }
    return b == null;
}

pub fn optStrCmp(a: ([]const u8)?, b: ([]const u8)?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpBytes(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}

// --- Option<u8> const combinators ---
pub fn optU8IsSome(o: u8?): bool { return o != null; }
pub fn optU8IsNone(o: u8?): bool { return o == null; }
pub fn optU8UnwrapOr(o: u8?, fallback: u8): u8 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optU8Or(a: u8?, b: u8?): u8? {
    if (a != null) { return a; }
    return b;
}
pub fn optU8And(a: u8?, b: u8?): u8? {
    if (a != null) { return b; }
    return null;
}
pub fn optU8Xor(a: u8?, b: u8?): u8? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optU8Map(o: u8?, f: fn(u8): u8): u8? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU8MapOr(o: u8?, default_val: u8, f: fn(u8): u8): u8 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optU8AndThen(o: u8?, f: fn(u8): u8?): u8? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU8Filter(o: u8?, pred: fn(u8): bool): u8? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optU8IsSomeAnd(o: u8?, pred: fn(u8): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optU8Zip(a: u8?, b: u8?): [u8, u8]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<u16> const combinators ---
pub fn optU16IsSome(o: u16?): bool { return o != null; }
pub fn optU16IsNone(o: u16?): bool { return o == null; }
pub fn optU16UnwrapOr(o: u16?, fallback: u16): u16 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optU16Or(a: u16?, b: u16?): u16? {
    if (a != null) { return a; }
    return b;
}
pub fn optU16And(a: u16?, b: u16?): u16? {
    if (a != null) { return b; }
    return null;
}
pub fn optU16Xor(a: u16?, b: u16?): u16? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optU16Map(o: u16?, f: fn(u16): u16): u16? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU16MapOr(o: u16?, default_val: u16, f: fn(u16): u16): u16 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optU16AndThen(o: u16?, f: fn(u16): u16?): u16? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU16Filter(o: u16?, pred: fn(u16): bool): u16? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optU16IsSomeAnd(o: u16?, pred: fn(u16): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optU16Zip(a: u16?, b: u16?): [u16, u16]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<u32> const combinators ---
pub fn optU32IsSome(o: u32?): bool { return o != null; }
pub fn optU32IsNone(o: u32?): bool { return o == null; }
pub fn optU32UnwrapOr(o: u32?, fallback: u32): u32 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optU32Or(a: u32?, b: u32?): u32? {
    if (a != null) { return a; }
    return b;
}
pub fn optU32And(a: u32?, b: u32?): u32? {
    if (a != null) { return b; }
    return null;
}
pub fn optU32Xor(a: u32?, b: u32?): u32? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optU32Map(o: u32?, f: fn(u32): u32): u32? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU32MapOr(o: u32?, default_val: u32, f: fn(u32): u32): u32 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optU32AndThen(o: u32?, f: fn(u32): u32?): u32? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU32Filter(o: u32?, pred: fn(u32): bool): u32? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optU32IsSomeAnd(o: u32?, pred: fn(u32): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optU32Zip(a: u32?, b: u32?): [u32, u32]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<u64> const combinators ---
pub fn optU64IsSome(o: u64?): bool { return o != null; }
pub fn optU64IsNone(o: u64?): bool { return o == null; }
pub fn optU64UnwrapOr(o: u64?, fallback: u64): u64 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optU64Or(a: u64?, b: u64?): u64? {
    if (a != null) { return a; }
    return b;
}
pub fn optU64And(a: u64?, b: u64?): u64? {
    if (a != null) { return b; }
    return null;
}
pub fn optU64Xor(a: u64?, b: u64?): u64? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optU64Map(o: u64?, f: fn(u64): u64): u64? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU64MapOr(o: u64?, default_val: u64, f: fn(u64): u64): u64 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optU64AndThen(o: u64?, f: fn(u64): u64?): u64? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optU64Filter(o: u64?, pred: fn(u64): bool): u64? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optU64IsSomeAnd(o: u64?, pred: fn(u64): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optU64Zip(a: u64?, b: u64?): [u64, u64]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<usize> const combinators ---
pub fn optUsizeIsSome(o: usize?): bool { return o != null; }
pub fn optUsizeIsNone(o: usize?): bool { return o == null; }
pub fn optUsizeUnwrapOr(o: usize?, fallback: usize): usize {
    if (v := o) { return v; }
    return fallback;
}
pub fn optUsizeOr(a: usize?, b: usize?): usize? {
    if (a != null) { return a; }
    return b;
}
pub fn optUsizeAnd(a: usize?, b: usize?): usize? {
    if (a != null) { return b; }
    return null;
}
pub fn optUsizeXor(a: usize?, b: usize?): usize? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optUsizeMap(o: usize?, f: fn(usize): usize): usize? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optUsizeMapOr(o: usize?, default_val: usize, f: fn(usize): usize): usize {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optUsizeAndThen(o: usize?, f: fn(usize): usize?): usize? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optUsizeFilter(o: usize?, pred: fn(usize): bool): usize? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optUsizeIsSomeAnd(o: usize?, pred: fn(usize): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optUsizeZip(a: usize?, b: usize?): [usize, usize]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<i8> const combinators ---
pub fn optI8IsSome(o: i8?): bool { return o != null; }
pub fn optI8IsNone(o: i8?): bool { return o == null; }
pub fn optI8UnwrapOr(o: i8?, fallback: i8): i8 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optI8Or(a: i8?, b: i8?): i8? {
    if (a != null) { return a; }
    return b;
}
pub fn optI8And(a: i8?, b: i8?): i8? {
    if (a != null) { return b; }
    return null;
}
pub fn optI8Xor(a: i8?, b: i8?): i8? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optI8Map(o: i8?, f: fn(i8): i8): i8? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI8MapOr(o: i8?, default_val: i8, f: fn(i8): i8): i8 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optI8AndThen(o: i8?, f: fn(i8): i8?): i8? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI8Filter(o: i8?, pred: fn(i8): bool): i8? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optI8IsSomeAnd(o: i8?, pred: fn(i8): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optI8Zip(a: i8?, b: i8?): [i8, i8]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<i16> const combinators ---
pub fn optI16IsSome(o: i16?): bool { return o != null; }
pub fn optI16IsNone(o: i16?): bool { return o == null; }
pub fn optI16UnwrapOr(o: i16?, fallback: i16): i16 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optI16Or(a: i16?, b: i16?): i16? {
    if (a != null) { return a; }
    return b;
}
pub fn optI16And(a: i16?, b: i16?): i16? {
    if (a != null) { return b; }
    return null;
}
pub fn optI16Xor(a: i16?, b: i16?): i16? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optI16Map(o: i16?, f: fn(i16): i16): i16? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI16MapOr(o: i16?, default_val: i16, f: fn(i16): i16): i16 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optI16AndThen(o: i16?, f: fn(i16): i16?): i16? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI16Filter(o: i16?, pred: fn(i16): bool): i16? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optI16IsSomeAnd(o: i16?, pred: fn(i16): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optI16Zip(a: i16?, b: i16?): [i16, i16]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<i32> const combinators ---
pub fn optI32IsSome(o: i32?): bool { return o != null; }
pub fn optI32IsNone(o: i32?): bool { return o == null; }
pub fn optI32UnwrapOr(o: i32?, fallback: i32): i32 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optI32Or(a: i32?, b: i32?): i32? {
    if (a != null) { return a; }
    return b;
}
pub fn optI32And(a: i32?, b: i32?): i32? {
    if (a != null) { return b; }
    return null;
}
pub fn optI32Xor(a: i32?, b: i32?): i32? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optI32Map(o: i32?, f: fn(i32): i32): i32? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI32MapOr(o: i32?, default_val: i32, f: fn(i32): i32): i32 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optI32AndThen(o: i32?, f: fn(i32): i32?): i32? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI32Filter(o: i32?, pred: fn(i32): bool): i32? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optI32IsSomeAnd(o: i32?, pred: fn(i32): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optI32Zip(a: i32?, b: i32?): [i32, i32]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<i64> const combinators ---
pub fn optI64IsSome(o: i64?): bool { return o != null; }
pub fn optI64IsNone(o: i64?): bool { return o == null; }
pub fn optI64UnwrapOr(o: i64?, fallback: i64): i64 {
    if (v := o) { return v; }
    return fallback;
}
pub fn optI64Or(a: i64?, b: i64?): i64? {
    if (a != null) { return a; }
    return b;
}
pub fn optI64And(a: i64?, b: i64?): i64? {
    if (a != null) { return b; }
    return null;
}
pub fn optI64Xor(a: i64?, b: i64?): i64? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optI64Map(o: i64?, f: fn(i64): i64): i64? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI64MapOr(o: i64?, default_val: i64, f: fn(i64): i64): i64 {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optI64AndThen(o: i64?, f: fn(i64): i64?): i64? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optI64Filter(o: i64?, pred: fn(i64): bool): i64? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optI64IsSomeAnd(o: i64?, pred: fn(i64): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optI64Zip(a: i64?, b: i64?): [i64, i64]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

// --- Option<isize> const combinators ---
pub fn optIsizeIsSome(o: isize?): bool { return o != null; }
pub fn optIsizeIsNone(o: isize?): bool { return o == null; }
pub fn optIsizeUnwrapOr(o: isize?, fallback: isize): isize {
    if (v := o) { return v; }
    return fallback;
}
pub fn optIsizeOr(a: isize?, b: isize?): isize? {
    if (a != null) { return a; }
    return b;
}
pub fn optIsizeAnd(a: isize?, b: isize?): isize? {
    if (a != null) { return b; }
    return null;
}
pub fn optIsizeXor(a: isize?, b: isize?): isize? {
    if (a != null && b == null) { return a; }
    if (a == null && b != null) { return b; }
    return null;
}
pub fn optIsizeMap(o: isize?, f: fn(isize): isize): isize? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optIsizeMapOr(o: isize?, default_val: isize, f: fn(isize): isize): isize {
    if (v := o) { return f(v); }
    return default_val;
}
pub fn optIsizeAndThen(o: isize?, f: fn(isize): isize?): isize? {
    if (v := o) { return f(v); }
    return null;
}
pub fn optIsizeFilter(o: isize?, pred: fn(isize): bool): isize? {
    if (v := o) {
        if (pred(v)) { return v; }
    }
    return null;
}
pub fn optIsizeIsSomeAnd(o: isize?, pred: fn(isize): bool): bool {
    if (v := o) { return pred(v); }
    return false;
}
pub fn optIsizeZip(a: isize?, b: isize?): [isize, isize]? {
    if (av := a) {
        if (bv := b) { return [av, bv]; }
    }
    return null;
}

