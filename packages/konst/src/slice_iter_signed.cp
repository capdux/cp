// konst/src/slice_iter_signed.cp — Const slice iterators, chunks, windows, step_by, take, skip, chain, zip (signed integers).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/slice/slice_iter_methods.rs`, `src/iter/*`).

import { CpVec } from "cap:col";

// ==================== I8 (i8) Slice Iterators ====================
pub struct SliceIterI8 {
    data: []const i8 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const i8): SliceIterI8 {
        return SliceIterI8{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const i8 { return _.data[_.front .. _.back]; }
    pub fn next(*_): i8? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i8? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): i8? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): i8? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<i8> {
        let out = CpVec<i8>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksI8 {
    data: []const i8 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i8, size: usize): ChunksI8 {
        return ChunksI8{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i8)? {
        if (_.pos >= _.data.len) { return null; }
        let end = _.pos + _.chunk_size;
        if (end > _.data.len) { end = _.data.len; }
        const out = _.data[_.pos .. end];
        _.pos = end;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) { return 0; }
        const rem = _.data.len - _.pos;
        return (rem + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct ChunksExactI8 {
    data: []const i8 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i8, size: usize): ChunksExactI8 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactI8{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const i8 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const i8)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsI8 {
    data: []const i8 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const i8, size: usize): WindowsI8 {
        return WindowsI8{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i8)? {
        if (_.pos + _.win_size > _.data.len) { return null; }
        const out = _.data[_.pos .. _.pos + _.win_size];
        _.pos += 1;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos + _.win_size > _.data.len) { return 0; }
        return _.data.len - _.win_size - _.pos + 1;
    }
}

pub struct StepByI8 {
    data: []const i8 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const i8, step: usize): StepByI8 {
        return StepByI8{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): i8? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeI8 {
    data: []const i8 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const i8, n: usize): TakeI8 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeI8{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): i8? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipI8 {
    data: []const i8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i8, n: usize): SkipI8 {
        const start = if (n < slice.len) n else slice.len;
        return SkipI8{ data: slice, pos: start };
    }
    pub fn next(*_): i8? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainI8 {
    first: []const i8 = [];
    second: []const i8 = [];
    idx: usize = 0;
    pub static fn new(a: []const i8, b: []const i8): ChainI8 {
        return ChainI8{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): i8? {
        if (_.idx < _.first.len) {
            const v = _.first[_.idx];
            _.idx += 1;
            return v;
        }
        const s_idx = _.idx - _.first.len;
        if (s_idx < _.second.len) {
            const v = _.second[s_idx];
            _.idx += 1;
            return v;
        }
        return null;
    }
    pub fn remaining(): usize {
        const tot = _.first.len + _.second.len;
        return if (_.idx < tot) tot - _.idx else 0;
    }
}

pub struct ZipI8 {
    a: []const i8 = [];
    b: []const i8 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const i8, b: []const i8): ZipI8 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipI8{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [i8, i8]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateI8 {
    data: []const i8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i8): EnumerateI8 {
        return EnumerateI8{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, i8]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNI8 {
    val: i8 = 0;
    rem: usize = 0;
    pub static fn new(val: i8, count: usize): RepeatNI8 {
        return RepeatNI8{ val: val, rem: count };
    }
    pub fn next(*_): i8? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceI8 {
    val: i8 = 0;
    done: bool = false;
    pub static fn new(val: i8): OnceI8 { return OnceI8{ val: val, done: false }; }
    pub fn next(*_): i8? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== I16 (i16) Slice Iterators ====================
pub struct SliceIterI16 {
    data: []const i16 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const i16): SliceIterI16 {
        return SliceIterI16{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const i16 { return _.data[_.front .. _.back]; }
    pub fn next(*_): i16? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i16? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): i16? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): i16? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<i16> {
        let out = CpVec<i16>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksI16 {
    data: []const i16 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i16, size: usize): ChunksI16 {
        return ChunksI16{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i16)? {
        if (_.pos >= _.data.len) { return null; }
        let end = _.pos + _.chunk_size;
        if (end > _.data.len) { end = _.data.len; }
        const out = _.data[_.pos .. end];
        _.pos = end;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) { return 0; }
        const rem = _.data.len - _.pos;
        return (rem + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct ChunksExactI16 {
    data: []const i16 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i16, size: usize): ChunksExactI16 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactI16{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const i16 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const i16)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsI16 {
    data: []const i16 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const i16, size: usize): WindowsI16 {
        return WindowsI16{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i16)? {
        if (_.pos + _.win_size > _.data.len) { return null; }
        const out = _.data[_.pos .. _.pos + _.win_size];
        _.pos += 1;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos + _.win_size > _.data.len) { return 0; }
        return _.data.len - _.win_size - _.pos + 1;
    }
}

pub struct StepByI16 {
    data: []const i16 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const i16, step: usize): StepByI16 {
        return StepByI16{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): i16? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeI16 {
    data: []const i16 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const i16, n: usize): TakeI16 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeI16{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): i16? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipI16 {
    data: []const i16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i16, n: usize): SkipI16 {
        const start = if (n < slice.len) n else slice.len;
        return SkipI16{ data: slice, pos: start };
    }
    pub fn next(*_): i16? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainI16 {
    first: []const i16 = [];
    second: []const i16 = [];
    idx: usize = 0;
    pub static fn new(a: []const i16, b: []const i16): ChainI16 {
        return ChainI16{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): i16? {
        if (_.idx < _.first.len) {
            const v = _.first[_.idx];
            _.idx += 1;
            return v;
        }
        const s_idx = _.idx - _.first.len;
        if (s_idx < _.second.len) {
            const v = _.second[s_idx];
            _.idx += 1;
            return v;
        }
        return null;
    }
    pub fn remaining(): usize {
        const tot = _.first.len + _.second.len;
        return if (_.idx < tot) tot - _.idx else 0;
    }
}

pub struct ZipI16 {
    a: []const i16 = [];
    b: []const i16 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const i16, b: []const i16): ZipI16 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipI16{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [i16, i16]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateI16 {
    data: []const i16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i16): EnumerateI16 {
        return EnumerateI16{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, i16]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNI16 {
    val: i16 = 0;
    rem: usize = 0;
    pub static fn new(val: i16, count: usize): RepeatNI16 {
        return RepeatNI16{ val: val, rem: count };
    }
    pub fn next(*_): i16? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceI16 {
    val: i16 = 0;
    done: bool = false;
    pub static fn new(val: i16): OnceI16 { return OnceI16{ val: val, done: false }; }
    pub fn next(*_): i16? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== I32 (i32) Slice Iterators ====================
pub struct SliceIterI32 {
    data: []const i32 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const i32): SliceIterI32 {
        return SliceIterI32{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const i32 { return _.data[_.front .. _.back]; }
    pub fn next(*_): i32? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i32? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): i32? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): i32? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<i32> {
        let out = CpVec<i32>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksI32 {
    data: []const i32 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i32, size: usize): ChunksI32 {
        return ChunksI32{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i32)? {
        if (_.pos >= _.data.len) { return null; }
        let end = _.pos + _.chunk_size;
        if (end > _.data.len) { end = _.data.len; }
        const out = _.data[_.pos .. end];
        _.pos = end;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) { return 0; }
        const rem = _.data.len - _.pos;
        return (rem + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct ChunksExactI32 {
    data: []const i32 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i32, size: usize): ChunksExactI32 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactI32{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const i32 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const i32)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsI32 {
    data: []const i32 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const i32, size: usize): WindowsI32 {
        return WindowsI32{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i32)? {
        if (_.pos + _.win_size > _.data.len) { return null; }
        const out = _.data[_.pos .. _.pos + _.win_size];
        _.pos += 1;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos + _.win_size > _.data.len) { return 0; }
        return _.data.len - _.win_size - _.pos + 1;
    }
}

pub struct StepByI32 {
    data: []const i32 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const i32, step: usize): StepByI32 {
        return StepByI32{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): i32? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeI32 {
    data: []const i32 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const i32, n: usize): TakeI32 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeI32{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): i32? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipI32 {
    data: []const i32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i32, n: usize): SkipI32 {
        const start = if (n < slice.len) n else slice.len;
        return SkipI32{ data: slice, pos: start };
    }
    pub fn next(*_): i32? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainI32 {
    first: []const i32 = [];
    second: []const i32 = [];
    idx: usize = 0;
    pub static fn new(a: []const i32, b: []const i32): ChainI32 {
        return ChainI32{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): i32? {
        if (_.idx < _.first.len) {
            const v = _.first[_.idx];
            _.idx += 1;
            return v;
        }
        const s_idx = _.idx - _.first.len;
        if (s_idx < _.second.len) {
            const v = _.second[s_idx];
            _.idx += 1;
            return v;
        }
        return null;
    }
    pub fn remaining(): usize {
        const tot = _.first.len + _.second.len;
        return if (_.idx < tot) tot - _.idx else 0;
    }
}

pub struct ZipI32 {
    a: []const i32 = [];
    b: []const i32 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const i32, b: []const i32): ZipI32 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipI32{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [i32, i32]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateI32 {
    data: []const i32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i32): EnumerateI32 {
        return EnumerateI32{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, i32]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNI32 {
    val: i32 = 0;
    rem: usize = 0;
    pub static fn new(val: i32, count: usize): RepeatNI32 {
        return RepeatNI32{ val: val, rem: count };
    }
    pub fn next(*_): i32? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceI32 {
    val: i32 = 0;
    done: bool = false;
    pub static fn new(val: i32): OnceI32 { return OnceI32{ val: val, done: false }; }
    pub fn next(*_): i32? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== I64 (i64) Slice Iterators ====================
pub struct SliceIterI64 {
    data: []const i64 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const i64): SliceIterI64 {
        return SliceIterI64{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const i64 { return _.data[_.front .. _.back]; }
    pub fn next(*_): i64? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): i64? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): i64? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): i64? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<i64> {
        let out = CpVec<i64>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksI64 {
    data: []const i64 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i64, size: usize): ChunksI64 {
        return ChunksI64{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i64)? {
        if (_.pos >= _.data.len) { return null; }
        let end = _.pos + _.chunk_size;
        if (end > _.data.len) { end = _.data.len; }
        const out = _.data[_.pos .. end];
        _.pos = end;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) { return 0; }
        const rem = _.data.len - _.pos;
        return (rem + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct ChunksExactI64 {
    data: []const i64 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const i64, size: usize): ChunksExactI64 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactI64{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const i64 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const i64)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsI64 {
    data: []const i64 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const i64, size: usize): WindowsI64 {
        return WindowsI64{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i64)? {
        if (_.pos + _.win_size > _.data.len) { return null; }
        const out = _.data[_.pos .. _.pos + _.win_size];
        _.pos += 1;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos + _.win_size > _.data.len) { return 0; }
        return _.data.len - _.win_size - _.pos + 1;
    }
}

pub struct StepByI64 {
    data: []const i64 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const i64, step: usize): StepByI64 {
        return StepByI64{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): i64? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeI64 {
    data: []const i64 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const i64, n: usize): TakeI64 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeI64{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): i64? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipI64 {
    data: []const i64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i64, n: usize): SkipI64 {
        const start = if (n < slice.len) n else slice.len;
        return SkipI64{ data: slice, pos: start };
    }
    pub fn next(*_): i64? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainI64 {
    first: []const i64 = [];
    second: []const i64 = [];
    idx: usize = 0;
    pub static fn new(a: []const i64, b: []const i64): ChainI64 {
        return ChainI64{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): i64? {
        if (_.idx < _.first.len) {
            const v = _.first[_.idx];
            _.idx += 1;
            return v;
        }
        const s_idx = _.idx - _.first.len;
        if (s_idx < _.second.len) {
            const v = _.second[s_idx];
            _.idx += 1;
            return v;
        }
        return null;
    }
    pub fn remaining(): usize {
        const tot = _.first.len + _.second.len;
        return if (_.idx < tot) tot - _.idx else 0;
    }
}

pub struct ZipI64 {
    a: []const i64 = [];
    b: []const i64 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const i64, b: []const i64): ZipI64 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipI64{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [i64, i64]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateI64 {
    data: []const i64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const i64): EnumerateI64 {
        return EnumerateI64{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, i64]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNI64 {
    val: i64 = 0;
    rem: usize = 0;
    pub static fn new(val: i64, count: usize): RepeatNI64 {
        return RepeatNI64{ val: val, rem: count };
    }
    pub fn next(*_): i64? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceI64 {
    val: i64 = 0;
    done: bool = false;
    pub static fn new(val: i64): OnceI64 { return OnceI64{ val: val, done: false }; }
    pub fn next(*_): i64? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== Isize (isize) Slice Iterators ====================
pub struct SliceIterIsize {
    data: []const isize = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const isize): SliceIterIsize {
        return SliceIterIsize{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const isize { return _.data[_.front .. _.back]; }
    pub fn next(*_): isize? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): isize? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): isize? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): isize? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<isize> {
        let out = CpVec<isize>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksIsize {
    data: []const isize = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const isize, size: usize): ChunksIsize {
        return ChunksIsize{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const isize)? {
        if (_.pos >= _.data.len) { return null; }
        let end = _.pos + _.chunk_size;
        if (end > _.data.len) { end = _.data.len; }
        const out = _.data[_.pos .. end];
        _.pos = end;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) { return 0; }
        const rem = _.data.len - _.pos;
        return (rem + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct ChunksExactIsize {
    data: []const isize = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const isize, size: usize): ChunksExactIsize {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactIsize{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const isize { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const isize)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsIsize {
    data: []const isize = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const isize, size: usize): WindowsIsize {
        return WindowsIsize{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const isize)? {
        if (_.pos + _.win_size > _.data.len) { return null; }
        const out = _.data[_.pos .. _.pos + _.win_size];
        _.pos += 1;
        return out;
    }
    pub fn remaining(): usize {
        if (_.pos + _.win_size > _.data.len) { return 0; }
        return _.data.len - _.win_size - _.pos + 1;
    }
}

pub struct StepByIsize {
    data: []const isize = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const isize, step: usize): StepByIsize {
        return StepByIsize{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): isize? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeIsize {
    data: []const isize = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const isize, n: usize): TakeIsize {
        const lim = if (n < slice.len) n else slice.len;
        return TakeIsize{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): isize? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipIsize {
    data: []const isize = [];
    pos: usize = 0;
    pub static fn new(slice: []const isize, n: usize): SkipIsize {
        const start = if (n < slice.len) n else slice.len;
        return SkipIsize{ data: slice, pos: start };
    }
    pub fn next(*_): isize? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainIsize {
    first: []const isize = [];
    second: []const isize = [];
    idx: usize = 0;
    pub static fn new(a: []const isize, b: []const isize): ChainIsize {
        return ChainIsize{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): isize? {
        if (_.idx < _.first.len) {
            const v = _.first[_.idx];
            _.idx += 1;
            return v;
        }
        const s_idx = _.idx - _.first.len;
        if (s_idx < _.second.len) {
            const v = _.second[s_idx];
            _.idx += 1;
            return v;
        }
        return null;
    }
    pub fn remaining(): usize {
        const tot = _.first.len + _.second.len;
        return if (_.idx < tot) tot - _.idx else 0;
    }
}

pub struct ZipIsize {
    a: []const isize = [];
    b: []const isize = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const isize, b: []const isize): ZipIsize {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipIsize{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [isize, isize]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateIsize {
    data: []const isize = [];
    pos: usize = 0;
    pub static fn new(slice: []const isize): EnumerateIsize {
        return EnumerateIsize{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, isize]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNIsize {
    val: isize = 0;
    rem: usize = 0;
    pub static fn new(val: isize, count: usize): RepeatNIsize {
        return RepeatNIsize{ val: val, rem: count };
    }
    pub fn next(*_): isize? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceIsize {
    val: isize = 0;
    done: bool = false;
    pub static fn new(val: isize): OnceIsize { return OnceIsize{ val: val, done: false }; }
    pub fn next(*_): isize? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

