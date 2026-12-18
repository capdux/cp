// konst/src/slice_iter_unsigned.cp — Const slice iterators, chunks, windows, step_by, take, skip, chain, zip (unsigned integers).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/slice/slice_iter_methods.rs`, `src/iter/*`).

import { CpVec } from "cap:col";

// ==================== U8 (u8) Slice Iterators ====================
pub struct SliceIterU8 {
    data: []const u8 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const u8): SliceIterU8 {
        return SliceIterU8{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const u8 { return _.data[_.front .. _.back]; }
    pub fn next(*_): u8? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u8? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): u8? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): u8? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<u8> {
        let out = CpVec<u8>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksU8 {
    data: []const u8 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u8, size: usize): ChunksU8 {
        return ChunksU8{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u8)? {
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

pub struct ChunksExactU8 {
    data: []const u8 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u8, size: usize): ChunksExactU8 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactU8{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const u8 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const u8)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsU8 {
    data: []const u8 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const u8, size: usize): WindowsU8 {
        return WindowsU8{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u8)? {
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

pub struct StepByU8 {
    data: []const u8 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const u8, step: usize): StepByU8 {
        return StepByU8{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): u8? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeU8 {
    data: []const u8 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const u8, n: usize): TakeU8 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeU8{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): u8? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipU8 {
    data: []const u8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u8, n: usize): SkipU8 {
        const start = if (n < slice.len) n else slice.len;
        return SkipU8{ data: slice, pos: start };
    }
    pub fn next(*_): u8? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainU8 {
    first: []const u8 = [];
    second: []const u8 = [];
    idx: usize = 0;
    pub static fn new(a: []const u8, b: []const u8): ChainU8 {
        return ChainU8{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): u8? {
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

pub struct ZipU8 {
    a: []const u8 = [];
    b: []const u8 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const u8, b: []const u8): ZipU8 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipU8{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [u8, u8]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateU8 {
    data: []const u8 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u8): EnumerateU8 {
        return EnumerateU8{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, u8]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNU8 {
    val: u8 = 0;
    rem: usize = 0;
    pub static fn new(val: u8, count: usize): RepeatNU8 {
        return RepeatNU8{ val: val, rem: count };
    }
    pub fn next(*_): u8? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceU8 {
    val: u8 = 0;
    done: bool = false;
    pub static fn new(val: u8): OnceU8 { return OnceU8{ val: val, done: false }; }
    pub fn next(*_): u8? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== U16 (u16) Slice Iterators ====================
pub struct SliceIterU16 {
    data: []const u16 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const u16): SliceIterU16 {
        return SliceIterU16{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const u16 { return _.data[_.front .. _.back]; }
    pub fn next(*_): u16? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u16? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): u16? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): u16? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<u16> {
        let out = CpVec<u16>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksU16 {
    data: []const u16 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u16, size: usize): ChunksU16 {
        return ChunksU16{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u16)? {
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

pub struct ChunksExactU16 {
    data: []const u16 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u16, size: usize): ChunksExactU16 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactU16{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const u16 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const u16)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsU16 {
    data: []const u16 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const u16, size: usize): WindowsU16 {
        return WindowsU16{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u16)? {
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

pub struct StepByU16 {
    data: []const u16 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const u16, step: usize): StepByU16 {
        return StepByU16{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): u16? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeU16 {
    data: []const u16 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const u16, n: usize): TakeU16 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeU16{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): u16? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipU16 {
    data: []const u16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u16, n: usize): SkipU16 {
        const start = if (n < slice.len) n else slice.len;
        return SkipU16{ data: slice, pos: start };
    }
    pub fn next(*_): u16? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainU16 {
    first: []const u16 = [];
    second: []const u16 = [];
    idx: usize = 0;
    pub static fn new(a: []const u16, b: []const u16): ChainU16 {
        return ChainU16{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): u16? {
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

pub struct ZipU16 {
    a: []const u16 = [];
    b: []const u16 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const u16, b: []const u16): ZipU16 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipU16{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [u16, u16]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateU16 {
    data: []const u16 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u16): EnumerateU16 {
        return EnumerateU16{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, u16]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNU16 {
    val: u16 = 0;
    rem: usize = 0;
    pub static fn new(val: u16, count: usize): RepeatNU16 {
        return RepeatNU16{ val: val, rem: count };
    }
    pub fn next(*_): u16? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceU16 {
    val: u16 = 0;
    done: bool = false;
    pub static fn new(val: u16): OnceU16 { return OnceU16{ val: val, done: false }; }
    pub fn next(*_): u16? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== U32 (u32) Slice Iterators ====================
pub struct SliceIterU32 {
    data: []const u32 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const u32): SliceIterU32 {
        return SliceIterU32{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const u32 { return _.data[_.front .. _.back]; }
    pub fn next(*_): u32? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u32? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): u32? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): u32? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<u32> {
        let out = CpVec<u32>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksU32 {
    data: []const u32 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u32, size: usize): ChunksU32 {
        return ChunksU32{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u32)? {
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

pub struct ChunksExactU32 {
    data: []const u32 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u32, size: usize): ChunksExactU32 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactU32{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const u32 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const u32)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsU32 {
    data: []const u32 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const u32, size: usize): WindowsU32 {
        return WindowsU32{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u32)? {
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

pub struct StepByU32 {
    data: []const u32 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const u32, step: usize): StepByU32 {
        return StepByU32{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): u32? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeU32 {
    data: []const u32 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const u32, n: usize): TakeU32 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeU32{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): u32? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipU32 {
    data: []const u32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u32, n: usize): SkipU32 {
        const start = if (n < slice.len) n else slice.len;
        return SkipU32{ data: slice, pos: start };
    }
    pub fn next(*_): u32? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainU32 {
    first: []const u32 = [];
    second: []const u32 = [];
    idx: usize = 0;
    pub static fn new(a: []const u32, b: []const u32): ChainU32 {
        return ChainU32{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): u32? {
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

pub struct ZipU32 {
    a: []const u32 = [];
    b: []const u32 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const u32, b: []const u32): ZipU32 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipU32{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [u32, u32]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateU32 {
    data: []const u32 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u32): EnumerateU32 {
        return EnumerateU32{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, u32]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNU32 {
    val: u32 = 0;
    rem: usize = 0;
    pub static fn new(val: u32, count: usize): RepeatNU32 {
        return RepeatNU32{ val: val, rem: count };
    }
    pub fn next(*_): u32? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceU32 {
    val: u32 = 0;
    done: bool = false;
    pub static fn new(val: u32): OnceU32 { return OnceU32{ val: val, done: false }; }
    pub fn next(*_): u32? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== U64 (u64) Slice Iterators ====================
pub struct SliceIterU64 {
    data: []const u64 = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const u64): SliceIterU64 {
        return SliceIterU64{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const u64 { return _.data[_.front .. _.back]; }
    pub fn next(*_): u64? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): u64? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): u64? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): u64? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<u64> {
        let out = CpVec<u64>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksU64 {
    data: []const u64 = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u64, size: usize): ChunksU64 {
        return ChunksU64{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u64)? {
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

pub struct ChunksExactU64 {
    data: []const u64 = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const u64, size: usize): ChunksExactU64 {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactU64{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const u64 { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const u64)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsU64 {
    data: []const u64 = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const u64, size: usize): WindowsU64 {
        return WindowsU64{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u64)? {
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

pub struct StepByU64 {
    data: []const u64 = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const u64, step: usize): StepByU64 {
        return StepByU64{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): u64? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeU64 {
    data: []const u64 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const u64, n: usize): TakeU64 {
        const lim = if (n < slice.len) n else slice.len;
        return TakeU64{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): u64? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipU64 {
    data: []const u64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u64, n: usize): SkipU64 {
        const start = if (n < slice.len) n else slice.len;
        return SkipU64{ data: slice, pos: start };
    }
    pub fn next(*_): u64? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainU64 {
    first: []const u64 = [];
    second: []const u64 = [];
    idx: usize = 0;
    pub static fn new(a: []const u64, b: []const u64): ChainU64 {
        return ChainU64{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): u64? {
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

pub struct ZipU64 {
    a: []const u64 = [];
    b: []const u64 = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const u64, b: []const u64): ZipU64 {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipU64{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [u64, u64]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateU64 {
    data: []const u64 = [];
    pos: usize = 0;
    pub static fn new(slice: []const u64): EnumerateU64 {
        return EnumerateU64{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, u64]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNU64 {
    val: u64 = 0;
    rem: usize = 0;
    pub static fn new(val: u64, count: usize): RepeatNU64 {
        return RepeatNU64{ val: val, rem: count };
    }
    pub fn next(*_): u64? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceU64 {
    val: u64 = 0;
    done: bool = false;
    pub static fn new(val: u64): OnceU64 { return OnceU64{ val: val, done: false }; }
    pub fn next(*_): u64? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

// ==================== Usize (usize) Slice Iterators ====================
pub struct SliceIterUsize {
    data: []const usize = [];
    front: usize = 0;
    back: usize = 0;
    pub static fn new(slice: []const usize): SliceIterUsize {
        return SliceIterUsize{ data: slice, front: 0, back: slice.len };
    }
    pub fn len(): usize { return if (_.front < _.back) _.back - _.front else 0; }
    pub fn isEmpty(): bool { return _.front >= _.back; }
    pub fn asSlice(): []const usize { return _.data[_.front .. _.back]; }
    pub fn next(*_): usize? {
        if (_.front >= _.back) { return null; }
        const v = _.data[_.front];
        _.front += 1;
        return v;
    }
    pub fn nextBack(*_): usize? {
        if (_.front >= _.back) { return null; }
        _.back -= 1;
        return _.data[_.back];
    }
    pub fn peek(): usize? {
        if (_.front >= _.back) { return null; }
        return _.data[_.front];
    }
    pub fn nth(*_, n: usize): usize? {
        if (n >= _.len()) { _.front = _.back; return null; }
        _.front += n;
        return _.next();
    }
    pub fn collectVec(*_): CpVec<usize> {
        let out = CpVec<usize>.withCapacity(_.len());
        while (v := _.next()) { out.push(v); }
        return out;
    }
}

pub struct ChunksUsize {
    data: []const usize = [];
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const usize, size: usize): ChunksUsize {
        return ChunksUsize{ data: slice, pos: 0, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const usize)? {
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

pub struct ChunksExactUsize {
    data: []const usize = [];
    exact_end: usize = 0;
    pos: usize = 0;
    chunk_size: usize = 1;
    pub static fn new(slice: []const usize, size: usize): ChunksExactUsize {
        const cs = if (size == 0) 1 else size;
        const exact = (slice.len / cs) * cs;
        return ChunksExactUsize{ data: slice, exact_end: exact, pos: 0, chunk_size: cs };
    }
    pub fn remainder(): []const usize { return _.data[_.exact_end .. _.data.len]; }
    pub fn next(*_): ([]const usize)? {
        if (_.pos + _.chunk_size > _.exact_end) { return null; }
        const out = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return out;
    }
}

pub struct WindowsUsize {
    data: []const usize = [];
    pos: usize = 0;
    win_size: usize = 1;
    pub static fn new(slice: []const usize, size: usize): WindowsUsize {
        return WindowsUsize{ data: slice, pos: 0, win_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const usize)? {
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

pub struct StepByUsize {
    data: []const usize = [];
    pos: usize = 0;
    step: usize = 1;
    pub static fn new(slice: []const usize, step: usize): StepByUsize {
        return StepByUsize{ data: slice, pos: 0, step: if (step == 0) 1 else step };
    }
    pub fn next(*_): usize? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }
}

pub struct TakeUsize {
    data: []const usize = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(slice: []const usize, n: usize): TakeUsize {
        const lim = if (n < slice.len) n else slice.len;
        return TakeUsize{ data: slice, pos: 0, limit: lim };
    }
    pub fn next(*_): usize? {
        if (_.pos >= _.limit) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct SkipUsize {
    data: []const usize = [];
    pos: usize = 0;
    pub static fn new(slice: []const usize, n: usize): SkipUsize {
        const start = if (n < slice.len) n else slice.len;
        return SkipUsize{ data: slice, pos: start };
    }
    pub fn next(*_): usize? {
        if (_.pos >= _.data.len) { return null; }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
    pub fn remaining(): usize { return if (_.pos < _.data.len) _.data.len - _.pos else 0; }
}

pub struct ChainUsize {
    first: []const usize = [];
    second: []const usize = [];
    idx: usize = 0;
    pub static fn new(a: []const usize, b: []const usize): ChainUsize {
        return ChainUsize{ first: a, second: b, idx: 0 };
    }
    pub fn next(*_): usize? {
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

pub struct ZipUsize {
    a: []const usize = [];
    b: []const usize = [];
    pos: usize = 0;
    limit: usize = 0;
    pub static fn new(a: []const usize, b: []const usize): ZipUsize {
        const lim = if (a.len < b.len) a.len else b.len;
        return ZipUsize{ a: a, b: b, pos: 0, limit: lim };
    }
    pub fn next(*_): [usize, usize]? {
        if (_.pos >= _.limit) { return null; }
        const pair = [_.a[_.pos], _.b[_.pos]];
        _.pos += 1;
        return pair;
    }
    pub fn remaining(): usize { return if (_.pos < _.limit) _.limit - _.pos else 0; }
}

pub struct EnumerateUsize {
    data: []const usize = [];
    pos: usize = 0;
    pub static fn new(slice: []const usize): EnumerateUsize {
        return EnumerateUsize{ data: slice, pos: 0 };
    }
    pub fn next(*_): [usize, usize]? {
        if (_.pos >= _.data.len) { return null; }
        const out = [_.pos, _.data[_.pos]];
        _.pos += 1;
        return out;
    }
}

pub struct RepeatNUsize {
    val: usize = 0;
    rem: usize = 0;
    pub static fn new(val: usize, count: usize): RepeatNUsize {
        return RepeatNUsize{ val: val, rem: count };
    }
    pub fn next(*_): usize? {
        if (_.rem == 0) { return null; }
        _.rem -= 1;
        return _.val;
    }
    pub fn remaining(): usize { return _.rem; }
}

pub struct OnceUsize {
    val: usize = 0;
    done: bool = false;
    pub static fn new(val: usize): OnceUsize { return OnceUsize{ val: val, done: false }; }
    pub fn next(*_): usize? {
        if (_.done) { return null; }
        _.done = true;
        return _.val;
    }
}

