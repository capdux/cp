// konst/src/range.cp — Const Range, RangeInclusive, RangeFrom, RangeTo, RangeFull & bidirectional iterators.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/range.rs`, `src/range/*`).

import { Ordering } from "./ordering.cp";

pub struct RangeU8 {
    start: u8 = 0;
    end: u8 = 0;
    pub static fn new(start: u8, end: u8): RangeU8 { return RangeU8{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: u8): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeU8): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeU8): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): u8? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): u8? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): u8? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += u8(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveU8 {
    start: u8 = 0;
    end: u8 = 0;
    exhausted: bool = false;
    pub static fn new(start: u8, end: u8): RangeInclusiveU8 {
        return RangeInclusiveU8{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: u8): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveU8): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): u8? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): u8? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromU8 {
    start: u8 = 0;
    pub static fn new(start: u8): RangeFromU8 { return RangeFromU8{ start: start }; }
    pub fn contains(v: u8): bool { return v >= _.start; }
    pub fn next(*_): u8 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToU8 {
    end: u8 = 0;
    pub static fn new(end: u8): RangeToU8 { return RangeToU8{ end: end }; }
    pub fn contains(v: u8): bool { return v < _.end; }
}

pub struct RangeU16 {
    start: u16 = 0;
    end: u16 = 0;
    pub static fn new(start: u16, end: u16): RangeU16 { return RangeU16{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: u16): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeU16): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeU16): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): u16? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): u16? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): u16? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += u16(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveU16 {
    start: u16 = 0;
    end: u16 = 0;
    exhausted: bool = false;
    pub static fn new(start: u16, end: u16): RangeInclusiveU16 {
        return RangeInclusiveU16{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: u16): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveU16): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): u16? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): u16? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromU16 {
    start: u16 = 0;
    pub static fn new(start: u16): RangeFromU16 { return RangeFromU16{ start: start }; }
    pub fn contains(v: u16): bool { return v >= _.start; }
    pub fn next(*_): u16 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToU16 {
    end: u16 = 0;
    pub static fn new(end: u16): RangeToU16 { return RangeToU16{ end: end }; }
    pub fn contains(v: u16): bool { return v < _.end; }
}

pub struct RangeU32 {
    start: u32 = 0;
    end: u32 = 0;
    pub static fn new(start: u32, end: u32): RangeU32 { return RangeU32{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: u32): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeU32): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeU32): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): u32? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): u32? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): u32? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += u32(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveU32 {
    start: u32 = 0;
    end: u32 = 0;
    exhausted: bool = false;
    pub static fn new(start: u32, end: u32): RangeInclusiveU32 {
        return RangeInclusiveU32{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: u32): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveU32): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): u32? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): u32? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromU32 {
    start: u32 = 0;
    pub static fn new(start: u32): RangeFromU32 { return RangeFromU32{ start: start }; }
    pub fn contains(v: u32): bool { return v >= _.start; }
    pub fn next(*_): u32 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToU32 {
    end: u32 = 0;
    pub static fn new(end: u32): RangeToU32 { return RangeToU32{ end: end }; }
    pub fn contains(v: u32): bool { return v < _.end; }
}

pub struct RangeU64 {
    start: u64 = 0;
    end: u64 = 0;
    pub static fn new(start: u64, end: u64): RangeU64 { return RangeU64{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: u64): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeU64): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeU64): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): u64? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): u64? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): u64? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += u64(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveU64 {
    start: u64 = 0;
    end: u64 = 0;
    exhausted: bool = false;
    pub static fn new(start: u64, end: u64): RangeInclusiveU64 {
        return RangeInclusiveU64{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: u64): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveU64): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): u64? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): u64? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromU64 {
    start: u64 = 0;
    pub static fn new(start: u64): RangeFromU64 { return RangeFromU64{ start: start }; }
    pub fn contains(v: u64): bool { return v >= _.start; }
    pub fn next(*_): u64 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToU64 {
    end: u64 = 0;
    pub static fn new(end: u64): RangeToU64 { return RangeToU64{ end: end }; }
    pub fn contains(v: u64): bool { return v < _.end; }
}

pub struct RangeUsize {
    start: usize = 0;
    end: usize = 0;
    pub static fn new(start: usize, end: usize): RangeUsize { return RangeUsize{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: usize): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeUsize): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeUsize): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): usize? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): usize? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): usize? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += usize(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveUsize {
    start: usize = 0;
    end: usize = 0;
    exhausted: bool = false;
    pub static fn new(start: usize, end: usize): RangeInclusiveUsize {
        return RangeInclusiveUsize{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: usize): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveUsize): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): usize? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): usize? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromUsize {
    start: usize = 0;
    pub static fn new(start: usize): RangeFromUsize { return RangeFromUsize{ start: start }; }
    pub fn contains(v: usize): bool { return v >= _.start; }
    pub fn next(*_): usize { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToUsize {
    end: usize = 0;
    pub static fn new(end: usize): RangeToUsize { return RangeToUsize{ end: end }; }
    pub fn contains(v: usize): bool { return v < _.end; }
}

pub struct RangeI8 {
    start: i8 = 0;
    end: i8 = 0;
    pub static fn new(start: i8, end: i8): RangeI8 { return RangeI8{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: i8): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeI8): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeI8): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): i8? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): i8? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): i8? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += i8(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveI8 {
    start: i8 = 0;
    end: i8 = 0;
    exhausted: bool = false;
    pub static fn new(start: i8, end: i8): RangeInclusiveI8 {
        return RangeInclusiveI8{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: i8): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveI8): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): i8? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): i8? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromI8 {
    start: i8 = 0;
    pub static fn new(start: i8): RangeFromI8 { return RangeFromI8{ start: start }; }
    pub fn contains(v: i8): bool { return v >= _.start; }
    pub fn next(*_): i8 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToI8 {
    end: i8 = 0;
    pub static fn new(end: i8): RangeToI8 { return RangeToI8{ end: end }; }
    pub fn contains(v: i8): bool { return v < _.end; }
}

pub struct RangeI16 {
    start: i16 = 0;
    end: i16 = 0;
    pub static fn new(start: i16, end: i16): RangeI16 { return RangeI16{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: i16): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeI16): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeI16): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): i16? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): i16? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): i16? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += i16(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveI16 {
    start: i16 = 0;
    end: i16 = 0;
    exhausted: bool = false;
    pub static fn new(start: i16, end: i16): RangeInclusiveI16 {
        return RangeInclusiveI16{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: i16): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveI16): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): i16? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): i16? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromI16 {
    start: i16 = 0;
    pub static fn new(start: i16): RangeFromI16 { return RangeFromI16{ start: start }; }
    pub fn contains(v: i16): bool { return v >= _.start; }
    pub fn next(*_): i16 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToI16 {
    end: i16 = 0;
    pub static fn new(end: i16): RangeToI16 { return RangeToI16{ end: end }; }
    pub fn contains(v: i16): bool { return v < _.end; }
}

pub struct RangeI32 {
    start: i32 = 0;
    end: i32 = 0;
    pub static fn new(start: i32, end: i32): RangeI32 { return RangeI32{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: i32): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeI32): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeI32): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): i32? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): i32? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): i32? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += i32(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveI32 {
    start: i32 = 0;
    end: i32 = 0;
    exhausted: bool = false;
    pub static fn new(start: i32, end: i32): RangeInclusiveI32 {
        return RangeInclusiveI32{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: i32): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveI32): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): i32? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): i32? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromI32 {
    start: i32 = 0;
    pub static fn new(start: i32): RangeFromI32 { return RangeFromI32{ start: start }; }
    pub fn contains(v: i32): bool { return v >= _.start; }
    pub fn next(*_): i32 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToI32 {
    end: i32 = 0;
    pub static fn new(end: i32): RangeToI32 { return RangeToI32{ end: end }; }
    pub fn contains(v: i32): bool { return v < _.end; }
}

pub struct RangeI64 {
    start: i64 = 0;
    end: i64 = 0;
    pub static fn new(start: i64, end: i64): RangeI64 { return RangeI64{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: i64): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeI64): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeI64): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): i64? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): i64? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): i64? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += i64(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveI64 {
    start: i64 = 0;
    end: i64 = 0;
    exhausted: bool = false;
    pub static fn new(start: i64, end: i64): RangeInclusiveI64 {
        return RangeInclusiveI64{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: i64): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveI64): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): i64? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): i64? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromI64 {
    start: i64 = 0;
    pub static fn new(start: i64): RangeFromI64 { return RangeFromI64{ start: start }; }
    pub fn contains(v: i64): bool { return v >= _.start; }
    pub fn next(*_): i64 { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToI64 {
    end: i64 = 0;
    pub static fn new(end: i64): RangeToI64 { return RangeToI64{ end: end }; }
    pub fn contains(v: i64): bool { return v < _.end; }
}

pub struct RangeIsize {
    start: isize = 0;
    end: isize = 0;
    pub static fn new(start: isize, end: isize): RangeIsize { return RangeIsize{ start: start, end: end }; }
    pub fn isEmpty(): bool { return _.start >= _.end; }
    pub fn contains(v: isize): bool { return v >= _.start && v < _.end; }
    pub fn len(): usize {
        if (_.start >= _.end) { return 0; }
        return usize(_.end - _.start);
    }
    pub fn eq(other: RangeIsize): bool { return _.start == other.start && _.end == other.end; }
    pub fn cmp(other: RangeIsize): Ordering {
        if (_.start < other.start) { return Ordering.Less; }
        if (_.start > other.start) { return Ordering.Greater; }
        if (_.end < other.end) { return Ordering.Less; }
        if (_.end > other.end) { return Ordering.Greater; }
        return Ordering.Equal;
    }
    pub fn next(*_): isize? {
        if (_.start >= _.end) { return null; }
        const v = _.start;
        _.start += 1;
        return v;
    }
    pub fn nextBack(*_): isize? {
        if (_.start >= _.end) { return null; }
        _.end -= 1;
        return _.end;
    }
    pub fn nth(*_, n: usize): isize? {
        const rem = _.len();
        if (n >= rem) { _.start = _.end; return null; }
        _.start += isize(n);
        return _.next();
    }
    pub fn sum(): i64 {
        let acc: i64 = 0;
        let cur = _.start;
        while (cur < _.end) { acc += i64(cur); cur += 1; }
        return acc;
    }
}

pub struct RangeInclusiveIsize {
    start: isize = 0;
    end: isize = 0;
    exhausted: bool = false;
    pub static fn new(start: isize, end: isize): RangeInclusiveIsize {
        return RangeInclusiveIsize{ start: start, end: end, exhausted: start > end };
    }
    pub fn isEmpty(): bool { return _.exhausted || _.start > _.end; }
    pub fn contains(v: isize): bool { return !_.exhausted && v >= _.start && v <= _.end; }
    pub fn len(): usize {
        if (_.isEmpty()) { return 0; }
        return usize(_.end - _.start) + 1;
    }
    pub fn eq(other: RangeInclusiveIsize): bool {
        return _.start == other.start && _.end == other.end && _.exhausted == other.exhausted;
    }
    pub fn next(*_): isize? {
        if (_.isEmpty()) { return null; }
        const v = _.start;
        if (_.start == _.end) { _.exhausted = true; } else { _.start += 1; }
        return v;
    }
    pub fn nextBack(*_): isize? {
        if (_.isEmpty()) { return null; }
        const v = _.end;
        if (_.start == _.end) { _.exhausted = true; } else { _.end -= 1; }
        return v;
    }
}

pub struct RangeFromIsize {
    start: isize = 0;
    pub static fn new(start: isize): RangeFromIsize { return RangeFromIsize{ start: start }; }
    pub fn contains(v: isize): bool { return v >= _.start; }
    pub fn next(*_): isize { const v = _.start; _.start += 1; return v; }
}

pub struct RangeToIsize {
    end: isize = 0;
    pub static fn new(end: isize): RangeToIsize { return RangeToIsize{ end: end }; }
    pub fn contains(v: isize): bool { return v < _.end; }
}

