// konst/src/iter_adaptors_ext.cp — Extended const iterator adaptors: RevSliceIter, PeekableIter, CycleIter, IntersperseIter, SuccessorsIter, FromFnIter.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/iter/iterator_adaptors.rs`, `src/iter/iterator_dsl.rs`).

import { Vec } from "cap:collections";

// ==================== U8 (u8) Extended Iterator Adaptors ====================
pub struct RevSliceIterU8 {
    data: []const u8 = [];
    rem: usize = 0;
    pub static fn new(slice: []const u8): RevSliceIterU8 {
        return RevSliceIterU8{ data: slice, rem: slice.len };
    }
    pub fn next(*_): u8? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterU8 {
    data: []const u8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u8): PeekableIterU8 {
        return PeekableIterU8{ data: slice, pos: 0 };
    }
    pub fn peek(): u8? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): u8? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: u8): u8? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterU8 {
    data: []const u8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u8): CycleIterU8 {
        return CycleIterU8{ data: slice, pos: 0 };
    }
    pub fn next(*_): u8? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterU8 {
    data: []const u8 = [];
    sep: u8 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const u8, sep: u8): IntersperseIterU8 {
        return IntersperseIterU8{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): u8? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterU8 {
    cur: u8? = null;
    step_fn: fn(u8): u8?;
    pub static fn new(first: u8?, f: fn(u8): u8?): SuccessorsIterU8 {
        return SuccessorsIterU8{ cur: first, step_fn: f };
    }
    pub fn next(*_): u8? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterU8 {
    pub static fn new(): EmptyIterU8 { return EmptyIterU8{}; }
    pub fn next(*_): u8? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== U16 (u16) Extended Iterator Adaptors ====================
pub struct RevSliceIterU16 {
    data: []const u16 = [];
    rem: usize = 0;
    pub static fn new(slice: []const u16): RevSliceIterU16 {
        return RevSliceIterU16{ data: slice, rem: slice.len };
    }
    pub fn next(*_): u16? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterU16 {
    data: []const u16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u16): PeekableIterU16 {
        return PeekableIterU16{ data: slice, pos: 0 };
    }
    pub fn peek(): u16? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): u16? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: u16): u16? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterU16 {
    data: []const u16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u16): CycleIterU16 {
        return CycleIterU16{ data: slice, pos: 0 };
    }
    pub fn next(*_): u16? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterU16 {
    data: []const u16 = [];
    sep: u16 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const u16, sep: u16): IntersperseIterU16 {
        return IntersperseIterU16{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): u16? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterU16 {
    cur: u16? = null;
    step_fn: fn(u16): u16?;
    pub static fn new(first: u16?, f: fn(u16): u16?): SuccessorsIterU16 {
        return SuccessorsIterU16{ cur: first, step_fn: f };
    }
    pub fn next(*_): u16? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterU16 {
    pub static fn new(): EmptyIterU16 { return EmptyIterU16{}; }
    pub fn next(*_): u16? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== U32 (u32) Extended Iterator Adaptors ====================
pub struct RevSliceIterU32 {
    data: []const u32 = [];
    rem: usize = 0;
    pub static fn new(slice: []const u32): RevSliceIterU32 {
        return RevSliceIterU32{ data: slice, rem: slice.len };
    }
    pub fn next(*_): u32? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterU32 {
    data: []const u32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u32): PeekableIterU32 {
        return PeekableIterU32{ data: slice, pos: 0 };
    }
    pub fn peek(): u32? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): u32? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: u32): u32? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterU32 {
    data: []const u32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u32): CycleIterU32 {
        return CycleIterU32{ data: slice, pos: 0 };
    }
    pub fn next(*_): u32? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterU32 {
    data: []const u32 = [];
    sep: u32 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const u32, sep: u32): IntersperseIterU32 {
        return IntersperseIterU32{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): u32? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterU32 {
    cur: u32? = null;
    step_fn: fn(u32): u32?;
    pub static fn new(first: u32?, f: fn(u32): u32?): SuccessorsIterU32 {
        return SuccessorsIterU32{ cur: first, step_fn: f };
    }
    pub fn next(*_): u32? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterU32 {
    pub static fn new(): EmptyIterU32 { return EmptyIterU32{}; }
    pub fn next(*_): u32? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== U64 (u64) Extended Iterator Adaptors ====================
pub struct RevSliceIterU64 {
    data: []const u64 = [];
    rem: usize = 0;
    pub static fn new(slice: []const u64): RevSliceIterU64 {
        return RevSliceIterU64{ data: slice, rem: slice.len };
    }
    pub fn next(*_): u64? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterU64 {
    data: []const u64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u64): PeekableIterU64 {
        return PeekableIterU64{ data: slice, pos: 0 };
    }
    pub fn peek(): u64? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): u64? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: u64): u64? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterU64 {
    data: []const u64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u64): CycleIterU64 {
        return CycleIterU64{ data: slice, pos: 0 };
    }
    pub fn next(*_): u64? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterU64 {
    data: []const u64 = [];
    sep: u64 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const u64, sep: u64): IntersperseIterU64 {
        return IntersperseIterU64{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): u64? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterU64 {
    cur: u64? = null;
    step_fn: fn(u64): u64?;
    pub static fn new(first: u64?, f: fn(u64): u64?): SuccessorsIterU64 {
        return SuccessorsIterU64{ cur: first, step_fn: f };
    }
    pub fn next(*_): u64? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterU64 {
    pub static fn new(): EmptyIterU64 { return EmptyIterU64{}; }
    pub fn next(*_): u64? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== Usize (usize) Extended Iterator Adaptors ====================
pub struct RevSliceIterUsize {
    data: []const usize = [];
    rem: usize = 0;
    pub static fn new(slice: []const usize): RevSliceIterUsize {
        return RevSliceIterUsize{ data: slice, rem: slice.len };
    }
    pub fn next(*_): usize? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterUsize {
    data: []const usize = [];
    pos: usize = 0;
    pub static fn new(slice: []const usize): PeekableIterUsize {
        return PeekableIterUsize{ data: slice, pos: 0 };
    }
    pub fn peek(): usize? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): usize? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: usize): usize? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterUsize {
    data: []const usize = [];
    pos: usize = 0;
    pub static fn new(slice: []const usize): CycleIterUsize {
        return CycleIterUsize{ data: slice, pos: 0 };
    }
    pub fn next(*_): usize? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterUsize {
    data: []const usize = [];
    sep: usize = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const usize, sep: usize): IntersperseIterUsize {
        return IntersperseIterUsize{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): usize? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterUsize {
    cur: usize? = null;
    step_fn: fn(usize): usize?;
    pub static fn new(first: usize?, f: fn(usize): usize?): SuccessorsIterUsize {
        return SuccessorsIterUsize{ cur: first, step_fn: f };
    }
    pub fn next(*_): usize? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterUsize {
    pub static fn new(): EmptyIterUsize { return EmptyIterUsize{}; }
    pub fn next(*_): usize? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== I8 (i8) Extended Iterator Adaptors ====================
pub struct RevSliceIterI8 {
    data: []const i8 = [];
    rem: usize = 0;
    pub static fn new(slice: []const i8): RevSliceIterI8 {
        return RevSliceIterI8{ data: slice, rem: slice.len };
    }
    pub fn next(*_): i8? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterI8 {
    data: []const i8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i8): PeekableIterI8 {
        return PeekableIterI8{ data: slice, pos: 0 };
    }
    pub fn peek(): i8? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): i8? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: i8): i8? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterI8 {
    data: []const i8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i8): CycleIterI8 {
        return CycleIterI8{ data: slice, pos: 0 };
    }
    pub fn next(*_): i8? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterI8 {
    data: []const i8 = [];
    sep: i8 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const i8, sep: i8): IntersperseIterI8 {
        return IntersperseIterI8{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): i8? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterI8 {
    cur: i8? = null;
    step_fn: fn(i8): i8?;
    pub static fn new(first: i8?, f: fn(i8): i8?): SuccessorsIterI8 {
        return SuccessorsIterI8{ cur: first, step_fn: f };
    }
    pub fn next(*_): i8? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterI8 {
    pub static fn new(): EmptyIterI8 { return EmptyIterI8{}; }
    pub fn next(*_): i8? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== I16 (i16) Extended Iterator Adaptors ====================
pub struct RevSliceIterI16 {
    data: []const i16 = [];
    rem: usize = 0;
    pub static fn new(slice: []const i16): RevSliceIterI16 {
        return RevSliceIterI16{ data: slice, rem: slice.len };
    }
    pub fn next(*_): i16? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterI16 {
    data: []const i16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i16): PeekableIterI16 {
        return PeekableIterI16{ data: slice, pos: 0 };
    }
    pub fn peek(): i16? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): i16? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: i16): i16? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterI16 {
    data: []const i16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i16): CycleIterI16 {
        return CycleIterI16{ data: slice, pos: 0 };
    }
    pub fn next(*_): i16? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterI16 {
    data: []const i16 = [];
    sep: i16 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const i16, sep: i16): IntersperseIterI16 {
        return IntersperseIterI16{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): i16? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterI16 {
    cur: i16? = null;
    step_fn: fn(i16): i16?;
    pub static fn new(first: i16?, f: fn(i16): i16?): SuccessorsIterI16 {
        return SuccessorsIterI16{ cur: first, step_fn: f };
    }
    pub fn next(*_): i16? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterI16 {
    pub static fn new(): EmptyIterI16 { return EmptyIterI16{}; }
    pub fn next(*_): i16? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== I32 (i32) Extended Iterator Adaptors ====================
pub struct RevSliceIterI32 {
    data: []const i32 = [];
    rem: usize = 0;
    pub static fn new(slice: []const i32): RevSliceIterI32 {
        return RevSliceIterI32{ data: slice, rem: slice.len };
    }
    pub fn next(*_): i32? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterI32 {
    data: []const i32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i32): PeekableIterI32 {
        return PeekableIterI32{ data: slice, pos: 0 };
    }
    pub fn peek(): i32? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): i32? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: i32): i32? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterI32 {
    data: []const i32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i32): CycleIterI32 {
        return CycleIterI32{ data: slice, pos: 0 };
    }
    pub fn next(*_): i32? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterI32 {
    data: []const i32 = [];
    sep: i32 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const i32, sep: i32): IntersperseIterI32 {
        return IntersperseIterI32{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): i32? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterI32 {
    cur: i32? = null;
    step_fn: fn(i32): i32?;
    pub static fn new(first: i32?, f: fn(i32): i32?): SuccessorsIterI32 {
        return SuccessorsIterI32{ cur: first, step_fn: f };
    }
    pub fn next(*_): i32? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterI32 {
    pub static fn new(): EmptyIterI32 { return EmptyIterI32{}; }
    pub fn next(*_): i32? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== I64 (i64) Extended Iterator Adaptors ====================
pub struct RevSliceIterI64 {
    data: []const i64 = [];
    rem: usize = 0;
    pub static fn new(slice: []const i64): RevSliceIterI64 {
        return RevSliceIterI64{ data: slice, rem: slice.len };
    }
    pub fn next(*_): i64? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterI64 {
    data: []const i64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i64): PeekableIterI64 {
        return PeekableIterI64{ data: slice, pos: 0 };
    }
    pub fn peek(): i64? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): i64? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: i64): i64? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterI64 {
    data: []const i64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i64): CycleIterI64 {
        return CycleIterI64{ data: slice, pos: 0 };
    }
    pub fn next(*_): i64? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterI64 {
    data: []const i64 = [];
    sep: i64 = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const i64, sep: i64): IntersperseIterI64 {
        return IntersperseIterI64{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): i64? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterI64 {
    cur: i64? = null;
    step_fn: fn(i64): i64?;
    pub static fn new(first: i64?, f: fn(i64): i64?): SuccessorsIterI64 {
        return SuccessorsIterI64{ cur: first, step_fn: f };
    }
    pub fn next(*_): i64? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterI64 {
    pub static fn new(): EmptyIterI64 { return EmptyIterI64{}; }
    pub fn next(*_): i64? { return null; }
    pub fn len(): usize { return 0; }
}

// ==================== Isize (isize) Extended Iterator Adaptors ====================
pub struct RevSliceIterIsize {
    data: []const isize = [];
    rem: usize = 0;
    pub static fn new(slice: []const isize): RevSliceIterIsize {
        return RevSliceIterIsize{ data: slice, rem: slice.len };
    }
    pub fn next(*_): isize? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.data[_.rem];
    }
    pub fn len(): usize { return _.rem; }
    pub fn isEmpty(): bool { return _.rem == 0; }
}

pub struct PeekableIterIsize {
    data: []const isize = [];
    pos: usize = 0;
    pub static fn new(slice: []const isize): PeekableIterIsize {
        return PeekableIterIsize{ data: slice, pos: 0 };
    }
    pub fn peek(): isize? {
        if (_.pos >= _.data.len) { return null; }
        return _.data[_.pos];
    }
    pub fn next(*_): isize? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn nextIfEq(*_, expected: isize): isize? {
        if (_.pos < _.data.len && _.data[_.pos] == expected) {
            _.pos += 1;
            return expected;
        }
        return null;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct CycleIterIsize {
    data: []const isize = [];
    pos: usize = 0;
    pub static fn new(slice: []const isize): CycleIterIsize {
        return CycleIterIsize{ data: slice, pos: 0 };
    }
    pub fn next(*_): isize? {
        if (_.data.len == 0) { return null; }
        const v = _.data[_.pos];
        _.pos = (_.pos + 1) % _.data.len;
        return v;
    }
}

pub struct IntersperseIterIsize {
    data: []const isize = [];
    sep: isize = 0;
    pos: usize = 0;
    emit_sep: bool = false;
    pub static fn new(slice: []const isize, sep: isize): IntersperseIterIsize {
        return IntersperseIterIsize{ data: slice, sep: sep, pos: 0, emit_sep: false };
    }
    pub fn next(*_): isize? {
        if (_.pos >= _.data.len) { return null; }
        if (_.emit_sep) {
            _.emit_sep = false;
            return _.sep;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        if (_.pos < _.data.len) { _.emit_sep = true; }
        return v;
    }
}

pub struct SuccessorsIterIsize {
    cur: isize? = null;
    step_fn: fn(isize): isize?;
    pub static fn new(first: isize?, f: fn(isize): isize?): SuccessorsIterIsize {
        return SuccessorsIterIsize{ cur: first, step_fn: f };
    }
    pub fn next(*_): isize? {
        if (v := _.cur) {
            _.cur = _.step_fn(v);
            return v;
        }
        return null;
    }
}

pub struct EmptyIterIsize {
    pub static fn new(): EmptyIterIsize { return EmptyIterIsize{}; }
    pub fn next(*_): isize? { return null; }
    pub fn len(): usize { return 0; }
}

