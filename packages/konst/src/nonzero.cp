// konst/src/nonzero.cp — NonZero integer types with const comparison and checked arithmetic.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/nonzero.rs`, `src/nonzero/cmp.rs`).

import { Ordering } from "./ordering.cp";

pub struct NonZeroU8 {
    value: u8 = 1;

    pub static fn new(n: u8): NonZeroU8? {
        if (n == 0) { return null; }
        return NonZeroU8{ value: n };
    }

    pub static fn newUnchecked(n: u8): NonZeroU8 {
        return NonZeroU8{ value: n };
    }

    pub static fn one(): NonZeroU8 {
        return NonZeroU8{ value: 1 };
    }

    pub fn get(): u8 { return _.value; }
    pub fn eq(other: NonZeroU8): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroU8): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroU8): bool { return _.value < other.value; }
    pub fn le(other: NonZeroU8): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroU8): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroU8): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroU8): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroU8): NonZeroU8 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroU8): NonZeroU8 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroU8, hi: NonZeroU8): NonZeroU8 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPowerOfTwo(): bool {
        return (_.value & (_.value - 1)) == 0;
    }

    pub fn checkedAdd(rhs: u8): NonZeroU8? {
        const max_v: u8 = 255;
        if (rhs > max_v - _.value) { return null; }
        return NonZeroU8{ value: _.value + rhs };
    }

    pub fn saturatingAdd(rhs: u8): NonZeroU8 {
        const max_v: u8 = 255;
        if (rhs > max_v - _.value) { return NonZeroU8{ value: max_v }; }
        return NonZeroU8{ value: _.value + rhs };
    }

}

pub fn eqNonZeroU8(a: NonZeroU8, b: NonZeroU8): bool { return a.eq(b); }
pub fn cmpNonZeroU8(a: NonZeroU8, b: NonZeroU8): Ordering { return a.cmp(b); }

pub struct NonZeroU16 {
    value: u16 = 1;

    pub static fn new(n: u16): NonZeroU16? {
        if (n == 0) { return null; }
        return NonZeroU16{ value: n };
    }

    pub static fn newUnchecked(n: u16): NonZeroU16 {
        return NonZeroU16{ value: n };
    }

    pub static fn one(): NonZeroU16 {
        return NonZeroU16{ value: 1 };
    }

    pub fn get(): u16 { return _.value; }
    pub fn eq(other: NonZeroU16): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroU16): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroU16): bool { return _.value < other.value; }
    pub fn le(other: NonZeroU16): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroU16): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroU16): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroU16): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroU16): NonZeroU16 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroU16): NonZeroU16 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroU16, hi: NonZeroU16): NonZeroU16 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPowerOfTwo(): bool {
        return (_.value & (_.value - 1)) == 0;
    }

    pub fn checkedAdd(rhs: u16): NonZeroU16? {
        const max_v: u16 = 65535;
        if (rhs > max_v - _.value) { return null; }
        return NonZeroU16{ value: _.value + rhs };
    }

    pub fn saturatingAdd(rhs: u16): NonZeroU16 {
        const max_v: u16 = 65535;
        if (rhs > max_v - _.value) { return NonZeroU16{ value: max_v }; }
        return NonZeroU16{ value: _.value + rhs };
    }

}

pub fn eqNonZeroU16(a: NonZeroU16, b: NonZeroU16): bool { return a.eq(b); }
pub fn cmpNonZeroU16(a: NonZeroU16, b: NonZeroU16): Ordering { return a.cmp(b); }

pub struct NonZeroU32 {
    value: u32 = 1;

    pub static fn new(n: u32): NonZeroU32? {
        if (n == 0) { return null; }
        return NonZeroU32{ value: n };
    }

    pub static fn newUnchecked(n: u32): NonZeroU32 {
        return NonZeroU32{ value: n };
    }

    pub static fn one(): NonZeroU32 {
        return NonZeroU32{ value: 1 };
    }

    pub fn get(): u32 { return _.value; }
    pub fn eq(other: NonZeroU32): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroU32): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroU32): bool { return _.value < other.value; }
    pub fn le(other: NonZeroU32): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroU32): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroU32): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroU32): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroU32): NonZeroU32 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroU32): NonZeroU32 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroU32, hi: NonZeroU32): NonZeroU32 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPowerOfTwo(): bool {
        return (_.value & (_.value - 1)) == 0;
    }

    pub fn checkedAdd(rhs: u32): NonZeroU32? {
        const max_v: u32 = 4294967295;
        if (rhs > max_v - _.value) { return null; }
        return NonZeroU32{ value: _.value + rhs };
    }

    pub fn saturatingAdd(rhs: u32): NonZeroU32 {
        const max_v: u32 = 4294967295;
        if (rhs > max_v - _.value) { return NonZeroU32{ value: max_v }; }
        return NonZeroU32{ value: _.value + rhs };
    }

}

pub fn eqNonZeroU32(a: NonZeroU32, b: NonZeroU32): bool { return a.eq(b); }
pub fn cmpNonZeroU32(a: NonZeroU32, b: NonZeroU32): Ordering { return a.cmp(b); }

pub struct NonZeroU64 {
    value: u64 = 1;

    pub static fn new(n: u64): NonZeroU64? {
        if (n == 0) { return null; }
        return NonZeroU64{ value: n };
    }

    pub static fn newUnchecked(n: u64): NonZeroU64 {
        return NonZeroU64{ value: n };
    }

    pub static fn one(): NonZeroU64 {
        return NonZeroU64{ value: 1 };
    }

    pub fn get(): u64 { return _.value; }
    pub fn eq(other: NonZeroU64): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroU64): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroU64): bool { return _.value < other.value; }
    pub fn le(other: NonZeroU64): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroU64): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroU64): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroU64): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroU64): NonZeroU64 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroU64): NonZeroU64 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroU64, hi: NonZeroU64): NonZeroU64 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPowerOfTwo(): bool {
        return (_.value & (_.value - 1)) == 0;
    }

    pub fn checkedAdd(rhs: u64): NonZeroU64? {
        const max_v: u64 = 18446744073709551615;
        if (rhs > max_v - _.value) { return null; }
        return NonZeroU64{ value: _.value + rhs };
    }

    pub fn saturatingAdd(rhs: u64): NonZeroU64 {
        const max_v: u64 = 18446744073709551615;
        if (rhs > max_v - _.value) { return NonZeroU64{ value: max_v }; }
        return NonZeroU64{ value: _.value + rhs };
    }

}

pub fn eqNonZeroU64(a: NonZeroU64, b: NonZeroU64): bool { return a.eq(b); }
pub fn cmpNonZeroU64(a: NonZeroU64, b: NonZeroU64): Ordering { return a.cmp(b); }

pub struct NonZeroUsize {
    value: usize = 1;

    pub static fn new(n: usize): NonZeroUsize? {
        if (n == 0) { return null; }
        return NonZeroUsize{ value: n };
    }

    pub static fn newUnchecked(n: usize): NonZeroUsize {
        return NonZeroUsize{ value: n };
    }

    pub static fn one(): NonZeroUsize {
        return NonZeroUsize{ value: 1 };
    }

    pub fn get(): usize { return _.value; }
    pub fn eq(other: NonZeroUsize): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroUsize): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroUsize): bool { return _.value < other.value; }
    pub fn le(other: NonZeroUsize): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroUsize): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroUsize): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroUsize): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroUsize): NonZeroUsize {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroUsize): NonZeroUsize {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroUsize, hi: NonZeroUsize): NonZeroUsize {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPowerOfTwo(): bool {
        return (_.value & (_.value - 1)) == 0;
    }

    pub fn checkedAdd(rhs: usize): NonZeroUsize? {
        const max_v: usize = 18446744073709551615;
        if (rhs > max_v - _.value) { return null; }
        return NonZeroUsize{ value: _.value + rhs };
    }

    pub fn saturatingAdd(rhs: usize): NonZeroUsize {
        const max_v: usize = 18446744073709551615;
        if (rhs > max_v - _.value) { return NonZeroUsize{ value: max_v }; }
        return NonZeroUsize{ value: _.value + rhs };
    }

}

pub fn eqNonZeroUsize(a: NonZeroUsize, b: NonZeroUsize): bool { return a.eq(b); }
pub fn cmpNonZeroUsize(a: NonZeroUsize, b: NonZeroUsize): Ordering { return a.cmp(b); }

pub struct NonZeroI8 {
    value: i8 = 1;

    pub static fn new(n: i8): NonZeroI8? {
        if (n == 0) { return null; }
        return NonZeroI8{ value: n };
    }

    pub static fn newUnchecked(n: i8): NonZeroI8 {
        return NonZeroI8{ value: n };
    }

    pub static fn one(): NonZeroI8 {
        return NonZeroI8{ value: 1 };
    }

    pub fn get(): i8 { return _.value; }
    pub fn eq(other: NonZeroI8): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroI8): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroI8): bool { return _.value < other.value; }
    pub fn le(other: NonZeroI8): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroI8): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroI8): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroI8): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroI8): NonZeroI8 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroI8): NonZeroI8 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroI8, hi: NonZeroI8): NonZeroI8 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPositive(): bool { return _.value > 0; }
    pub fn isNegative(): bool { return _.value < 0; }

    pub fn checkedNeg(): NonZeroI8? {
        const min_v: i8 = -128;
        if (_.value == min_v) { return null; }
        return NonZeroI8{ value: -_.value };
    }

}

pub fn eqNonZeroI8(a: NonZeroI8, b: NonZeroI8): bool { return a.eq(b); }
pub fn cmpNonZeroI8(a: NonZeroI8, b: NonZeroI8): Ordering { return a.cmp(b); }

pub struct NonZeroI16 {
    value: i16 = 1;

    pub static fn new(n: i16): NonZeroI16? {
        if (n == 0) { return null; }
        return NonZeroI16{ value: n };
    }

    pub static fn newUnchecked(n: i16): NonZeroI16 {
        return NonZeroI16{ value: n };
    }

    pub static fn one(): NonZeroI16 {
        return NonZeroI16{ value: 1 };
    }

    pub fn get(): i16 { return _.value; }
    pub fn eq(other: NonZeroI16): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroI16): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroI16): bool { return _.value < other.value; }
    pub fn le(other: NonZeroI16): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroI16): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroI16): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroI16): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroI16): NonZeroI16 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroI16): NonZeroI16 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroI16, hi: NonZeroI16): NonZeroI16 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPositive(): bool { return _.value > 0; }
    pub fn isNegative(): bool { return _.value < 0; }

    pub fn checkedNeg(): NonZeroI16? {
        const min_v: i16 = -32768;
        if (_.value == min_v) { return null; }
        return NonZeroI16{ value: -_.value };
    }

}

pub fn eqNonZeroI16(a: NonZeroI16, b: NonZeroI16): bool { return a.eq(b); }
pub fn cmpNonZeroI16(a: NonZeroI16, b: NonZeroI16): Ordering { return a.cmp(b); }

pub struct NonZeroI32 {
    value: i32 = 1;

    pub static fn new(n: i32): NonZeroI32? {
        if (n == 0) { return null; }
        return NonZeroI32{ value: n };
    }

    pub static fn newUnchecked(n: i32): NonZeroI32 {
        return NonZeroI32{ value: n };
    }

    pub static fn one(): NonZeroI32 {
        return NonZeroI32{ value: 1 };
    }

    pub fn get(): i32 { return _.value; }
    pub fn eq(other: NonZeroI32): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroI32): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroI32): bool { return _.value < other.value; }
    pub fn le(other: NonZeroI32): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroI32): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroI32): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroI32): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroI32): NonZeroI32 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroI32): NonZeroI32 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroI32, hi: NonZeroI32): NonZeroI32 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPositive(): bool { return _.value > 0; }
    pub fn isNegative(): bool { return _.value < 0; }

    pub fn checkedNeg(): NonZeroI32? {
        const min_v: i32 = -2147483648;
        if (_.value == min_v) { return null; }
        return NonZeroI32{ value: -_.value };
    }

}

pub fn eqNonZeroI32(a: NonZeroI32, b: NonZeroI32): bool { return a.eq(b); }
pub fn cmpNonZeroI32(a: NonZeroI32, b: NonZeroI32): Ordering { return a.cmp(b); }

pub struct NonZeroI64 {
    value: i64 = 1;

    pub static fn new(n: i64): NonZeroI64? {
        if (n == 0) { return null; }
        return NonZeroI64{ value: n };
    }

    pub static fn newUnchecked(n: i64): NonZeroI64 {
        return NonZeroI64{ value: n };
    }

    pub static fn one(): NonZeroI64 {
        return NonZeroI64{ value: 1 };
    }

    pub fn get(): i64 { return _.value; }
    pub fn eq(other: NonZeroI64): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroI64): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroI64): bool { return _.value < other.value; }
    pub fn le(other: NonZeroI64): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroI64): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroI64): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroI64): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroI64): NonZeroI64 {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroI64): NonZeroI64 {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroI64, hi: NonZeroI64): NonZeroI64 {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPositive(): bool { return _.value > 0; }
    pub fn isNegative(): bool { return _.value < 0; }

    pub fn checkedNeg(): NonZeroI64? {
        const min_v: i64 = -9223372036854775808;
        if (_.value == min_v) { return null; }
        return NonZeroI64{ value: -_.value };
    }

}

pub fn eqNonZeroI64(a: NonZeroI64, b: NonZeroI64): bool { return a.eq(b); }
pub fn cmpNonZeroI64(a: NonZeroI64, b: NonZeroI64): Ordering { return a.cmp(b); }

pub struct NonZeroIsize {
    value: isize = 1;

    pub static fn new(n: isize): NonZeroIsize? {
        if (n == 0) { return null; }
        return NonZeroIsize{ value: n };
    }

    pub static fn newUnchecked(n: isize): NonZeroIsize {
        return NonZeroIsize{ value: n };
    }

    pub static fn one(): NonZeroIsize {
        return NonZeroIsize{ value: 1 };
    }

    pub fn get(): isize { return _.value; }
    pub fn eq(other: NonZeroIsize): bool { return _.value == other.value; }
    pub fn ne(other: NonZeroIsize): bool { return _.value != other.value; }
    pub fn lt(other: NonZeroIsize): bool { return _.value < other.value; }
    pub fn le(other: NonZeroIsize): bool { return _.value <= other.value; }
    pub fn gt(other: NonZeroIsize): bool { return _.value > other.value; }
    pub fn ge(other: NonZeroIsize): bool { return _.value >= other.value; }

    pub fn cmp(other: NonZeroIsize): Ordering {
        if (_.value < other.value) { return Ordering.Less; }
        if (_.value > other.value) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn min(other: NonZeroIsize): NonZeroIsize {
        return if (_.value <= other.value) _ else other;
    }

    pub fn max(other: NonZeroIsize): NonZeroIsize {
        return if (_.value >= other.value) _ else other;
    }

    pub fn clamp(lo: NonZeroIsize, hi: NonZeroIsize): NonZeroIsize {
        if (_.value < lo.value) { return lo; }
        if (_.value > hi.value) { return hi; }
        return _;
    }

    pub fn isPositive(): bool { return _.value > 0; }
    pub fn isNegative(): bool { return _.value < 0; }

    pub fn checkedNeg(): NonZeroIsize? {
        const min_v: isize = -9223372036854775808;
        if (_.value == min_v) { return null; }
        return NonZeroIsize{ value: -_.value };
    }

}

pub fn eqNonZeroIsize(a: NonZeroIsize, b: NonZeroIsize): bool { return a.eq(b); }
pub fn cmpNonZeroIsize(a: NonZeroIsize, b: NonZeroIsize): Ordering { return a.cmp(b); }

