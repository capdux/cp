// konst/src/mem_and_cmp_ext.cp — ManuallyDrop, MaybeUninit, DropFlavor, Step, and extended const comparison helpers.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/manually_drop.rs`, `src/maybe_uninit.rs`, `src/drop_flavor.rs`, `src/iter/step.rs`, `src/macros/*`).

import { Ordering } from "./ordering.cp";

pub enum DropFlavorKind {
    MayDrop,
    NonDrop,
}

pub struct DropFlavor {
    kind: DropFlavorKind = DropFlavorKind.NonDrop;
    pub static fn mayDrop(): DropFlavor { return DropFlavor{ kind: DropFlavorKind.MayDrop }; }
    pub static fn nonDrop(): DropFlavor { return DropFlavor{ kind: DropFlavorKind.NonDrop }; }
    pub fn isMayDrop(): bool { return _.kind == DropFlavorKind.MayDrop; }
    pub fn isNonDrop(): bool { return _.kind == DropFlavorKind.NonDrop; }
}

pub struct ManuallyDrop<T> {
    value: T = undefined;
    dropped: bool = false;
    pub static fn new(val: T): ManuallyDrop<T> {
        return ManuallyDrop<T>{ value: val, dropped: false };
    }
    pub fn get(): T { return _.value; }
    pub fn intoInner(): T { return _.value; }
    pub fn isDropped(): bool { return _.dropped; }
    pub fn markDropped(*_) { _.dropped = true; }
}

pub struct MaybeUninit<T> {
    value: T = undefined;
    initialized: bool = false;
    pub static fn uninit(): MaybeUninit<T> {
        return MaybeUninit<T>{ value: undefined, initialized: false };
    }
    pub static fn new(val: T): MaybeUninit<T> {
        return MaybeUninit<T>{ value: val, initialized: true };
    }
    pub fn isInit(): bool { return _.initialized; }
    pub fn write(*_, val: T): T {
        _.value = val;
        _.initialized = true;
        return val;
    }
    pub fn assumeInit(): T { return _.value; }
    pub fn tryAssumeInit(): T? {
        if (_.initialized) { return _.value; }
        return null;
    }
}

// --- Step & Tuple/Array Cmp for u8 ---
pub fn stepForwardU8(start: u8, count: usize): u8 { return start + u8(count); }
pub fn stepBackwardU8(start: u8, count: usize): u8 { return start - u8(count); }
pub fn stepsBetweenU8(start: u8, end: u8): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairU8(a: [u8, u8], b: [u8, u8]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairU8(a: [u8, u8], b: [u8, u8]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3U8(a: u8, b: u8, c: u8): u8 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3U8(a: u8, b: u8, c: u8): u8 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeU8(v: u8, lo: u8, hi: u8): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveU8(v: u8, lo: u8, hi: u8): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqU8(a: u8, b: u8): bool { return a == b; }
pub fn checkNeU8(a: u8, b: u8): bool { return a != b; }
pub fn checkLtU8(a: u8, b: u8): bool { return a < b; }
pub fn checkLeU8(a: u8, b: u8): bool { return a <= b; }
pub fn checkGtU8(a: u8, b: u8): bool { return a > b; }
pub fn checkGeU8(a: u8, b: u8): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for u16 ---
pub fn stepForwardU16(start: u16, count: usize): u16 { return start + u16(count); }
pub fn stepBackwardU16(start: u16, count: usize): u16 { return start - u16(count); }
pub fn stepsBetweenU16(start: u16, end: u16): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairU16(a: [u16, u16], b: [u16, u16]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairU16(a: [u16, u16], b: [u16, u16]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3U16(a: u16, b: u16, c: u16): u16 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3U16(a: u16, b: u16, c: u16): u16 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeU16(v: u16, lo: u16, hi: u16): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveU16(v: u16, lo: u16, hi: u16): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqU16(a: u16, b: u16): bool { return a == b; }
pub fn checkNeU16(a: u16, b: u16): bool { return a != b; }
pub fn checkLtU16(a: u16, b: u16): bool { return a < b; }
pub fn checkLeU16(a: u16, b: u16): bool { return a <= b; }
pub fn checkGtU16(a: u16, b: u16): bool { return a > b; }
pub fn checkGeU16(a: u16, b: u16): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for u32 ---
pub fn stepForwardU32(start: u32, count: usize): u32 { return start + u32(count); }
pub fn stepBackwardU32(start: u32, count: usize): u32 { return start - u32(count); }
pub fn stepsBetweenU32(start: u32, end: u32): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairU32(a: [u32, u32], b: [u32, u32]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairU32(a: [u32, u32], b: [u32, u32]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3U32(a: u32, b: u32, c: u32): u32 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3U32(a: u32, b: u32, c: u32): u32 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeU32(v: u32, lo: u32, hi: u32): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveU32(v: u32, lo: u32, hi: u32): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqU32(a: u32, b: u32): bool { return a == b; }
pub fn checkNeU32(a: u32, b: u32): bool { return a != b; }
pub fn checkLtU32(a: u32, b: u32): bool { return a < b; }
pub fn checkLeU32(a: u32, b: u32): bool { return a <= b; }
pub fn checkGtU32(a: u32, b: u32): bool { return a > b; }
pub fn checkGeU32(a: u32, b: u32): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for u64 ---
pub fn stepForwardU64(start: u64, count: usize): u64 { return start + u64(count); }
pub fn stepBackwardU64(start: u64, count: usize): u64 { return start - u64(count); }
pub fn stepsBetweenU64(start: u64, end: u64): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairU64(a: [u64, u64], b: [u64, u64]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairU64(a: [u64, u64], b: [u64, u64]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3U64(a: u64, b: u64, c: u64): u64 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3U64(a: u64, b: u64, c: u64): u64 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeU64(v: u64, lo: u64, hi: u64): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveU64(v: u64, lo: u64, hi: u64): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqU64(a: u64, b: u64): bool { return a == b; }
pub fn checkNeU64(a: u64, b: u64): bool { return a != b; }
pub fn checkLtU64(a: u64, b: u64): bool { return a < b; }
pub fn checkLeU64(a: u64, b: u64): bool { return a <= b; }
pub fn checkGtU64(a: u64, b: u64): bool { return a > b; }
pub fn checkGeU64(a: u64, b: u64): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for usize ---
pub fn stepForwardUsize(start: usize, count: usize): usize { return start + usize(count); }
pub fn stepBackwardUsize(start: usize, count: usize): usize { return start - usize(count); }
pub fn stepsBetweenUsize(start: usize, end: usize): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairUsize(a: [usize, usize], b: [usize, usize]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairUsize(a: [usize, usize], b: [usize, usize]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3Usize(a: usize, b: usize, c: usize): usize {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3Usize(a: usize, b: usize, c: usize): usize {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeUsize(v: usize, lo: usize, hi: usize): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveUsize(v: usize, lo: usize, hi: usize): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqUsize(a: usize, b: usize): bool { return a == b; }
pub fn checkNeUsize(a: usize, b: usize): bool { return a != b; }
pub fn checkLtUsize(a: usize, b: usize): bool { return a < b; }
pub fn checkLeUsize(a: usize, b: usize): bool { return a <= b; }
pub fn checkGtUsize(a: usize, b: usize): bool { return a > b; }
pub fn checkGeUsize(a: usize, b: usize): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for i8 ---
pub fn stepForwardI8(start: i8, count: usize): i8 { return start + i8(count); }
pub fn stepBackwardI8(start: i8, count: usize): i8 { return start - i8(count); }
pub fn stepsBetweenI8(start: i8, end: i8): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairI8(a: [i8, i8], b: [i8, i8]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairI8(a: [i8, i8], b: [i8, i8]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3I8(a: i8, b: i8, c: i8): i8 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3I8(a: i8, b: i8, c: i8): i8 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeI8(v: i8, lo: i8, hi: i8): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveI8(v: i8, lo: i8, hi: i8): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqI8(a: i8, b: i8): bool { return a == b; }
pub fn checkNeI8(a: i8, b: i8): bool { return a != b; }
pub fn checkLtI8(a: i8, b: i8): bool { return a < b; }
pub fn checkLeI8(a: i8, b: i8): bool { return a <= b; }
pub fn checkGtI8(a: i8, b: i8): bool { return a > b; }
pub fn checkGeI8(a: i8, b: i8): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for i16 ---
pub fn stepForwardI16(start: i16, count: usize): i16 { return start + i16(count); }
pub fn stepBackwardI16(start: i16, count: usize): i16 { return start - i16(count); }
pub fn stepsBetweenI16(start: i16, end: i16): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairI16(a: [i16, i16], b: [i16, i16]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairI16(a: [i16, i16], b: [i16, i16]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3I16(a: i16, b: i16, c: i16): i16 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3I16(a: i16, b: i16, c: i16): i16 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeI16(v: i16, lo: i16, hi: i16): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveI16(v: i16, lo: i16, hi: i16): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqI16(a: i16, b: i16): bool { return a == b; }
pub fn checkNeI16(a: i16, b: i16): bool { return a != b; }
pub fn checkLtI16(a: i16, b: i16): bool { return a < b; }
pub fn checkLeI16(a: i16, b: i16): bool { return a <= b; }
pub fn checkGtI16(a: i16, b: i16): bool { return a > b; }
pub fn checkGeI16(a: i16, b: i16): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for i32 ---
pub fn stepForwardI32(start: i32, count: usize): i32 { return start + i32(count); }
pub fn stepBackwardI32(start: i32, count: usize): i32 { return start - i32(count); }
pub fn stepsBetweenI32(start: i32, end: i32): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairI32(a: [i32, i32], b: [i32, i32]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairI32(a: [i32, i32], b: [i32, i32]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3I32(a: i32, b: i32, c: i32): i32 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3I32(a: i32, b: i32, c: i32): i32 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeI32(v: i32, lo: i32, hi: i32): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveI32(v: i32, lo: i32, hi: i32): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqI32(a: i32, b: i32): bool { return a == b; }
pub fn checkNeI32(a: i32, b: i32): bool { return a != b; }
pub fn checkLtI32(a: i32, b: i32): bool { return a < b; }
pub fn checkLeI32(a: i32, b: i32): bool { return a <= b; }
pub fn checkGtI32(a: i32, b: i32): bool { return a > b; }
pub fn checkGeI32(a: i32, b: i32): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for i64 ---
pub fn stepForwardI64(start: i64, count: usize): i64 { return start + i64(count); }
pub fn stepBackwardI64(start: i64, count: usize): i64 { return start - i64(count); }
pub fn stepsBetweenI64(start: i64, end: i64): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairI64(a: [i64, i64], b: [i64, i64]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairI64(a: [i64, i64], b: [i64, i64]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3I64(a: i64, b: i64, c: i64): i64 {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3I64(a: i64, b: i64, c: i64): i64 {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeI64(v: i64, lo: i64, hi: i64): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveI64(v: i64, lo: i64, hi: i64): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqI64(a: i64, b: i64): bool { return a == b; }
pub fn checkNeI64(a: i64, b: i64): bool { return a != b; }
pub fn checkLtI64(a: i64, b: i64): bool { return a < b; }
pub fn checkLeI64(a: i64, b: i64): bool { return a <= b; }
pub fn checkGtI64(a: i64, b: i64): bool { return a > b; }
pub fn checkGeI64(a: i64, b: i64): bool { return a >= b; }

// --- Step & Tuple/Array Cmp for isize ---
pub fn stepForwardIsize(start: isize, count: usize): isize { return start + isize(count); }
pub fn stepBackwardIsize(start: isize, count: usize): isize { return start - isize(count); }
pub fn stepsBetweenIsize(start: isize, end: isize): usize? {
    if (start > end) { return null; }
    return usize(end - start);
}
pub fn eqPairIsize(a: [isize, isize], b: [isize, isize]): bool {
    return a[0] == b[0] && a[1] == b[1];
}
pub fn cmpPairIsize(a: [isize, isize], b: [isize, isize]): Ordering {
    if (a[0] < b[0]) { return Ordering.Less; }
    if (a[0] > b[0]) { return Ordering.Greater; }
    if (a[1] < b[1]) { return Ordering.Less; }
    if (a[1] > b[1]) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn min3Isize(a: isize, b: isize, c: isize): isize {
    let m = if (a <= b) a else b;
    return if (m <= c) m else c;
}
pub fn max3Isize(a: isize, b: isize, c: isize): isize {
    let m = if (a >= b) a else b;
    return if (m >= c) m else c;
}
pub fn inRangeIsize(v: isize, lo: isize, hi: isize): bool {
    return v >= lo && v < hi;
}
pub fn inRangeInclusiveIsize(v: isize, lo: isize, hi: isize): bool {
    return v >= lo && v <= hi;
}
pub fn checkEqIsize(a: isize, b: isize): bool { return a == b; }
pub fn checkNeIsize(a: isize, b: isize): bool { return a != b; }
pub fn checkLtIsize(a: isize, b: isize): bool { return a < b; }
pub fn checkLeIsize(a: isize, b: isize): bool { return a <= b; }
pub fn checkGtIsize(a: isize, b: isize): bool { return a > b; }
pub fn checkGeIsize(a: isize, b: isize): bool { return a >= b; }

