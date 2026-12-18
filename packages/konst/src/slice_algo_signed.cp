// konst/src/slice_algo_signed.cp — Advanced const slice algorithms: rchunks, split, rsplit, split_n, split_off, bounds, rotate, sort, unique (signed integers).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/slice/slice_iter_methods.rs`, `src/slice/slice_is_sorted_methods.rs`, `src/slice/slice_split_off.rs`).

import { CpVec } from "cap:col";

// ==================== I8 (i8) Advanced Slice Algorithms ====================
pub struct RChunksI8 {
    rem: []const i8 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i8, size: usize): RChunksI8 {
        return RChunksI8{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i8)? {
        if (_.rem.len == 0) { return null; }
        const n = if (_.chunk_size < _.rem.len) _.chunk_size else _.rem.len;
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): usize {
        if (_.rem.len == 0) { return 0; }
        return (_.rem.len + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct RChunksExactI8 {
    rem: []const i8 = [];
    remainder_slice: []const i8 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i8, size: usize): RChunksExactI8 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactI8{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const i8 { return _.remainder_slice; }
    pub fn next(*_): ([]const i8)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitI8 {
    rem: []const i8 = [];
    sep: i8 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i8, sep: i8): SliceSplitI8 {
        return SliceSplitI8{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i8)? {
        if (_.finished) { return null; }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                return part;
            }
            i += 1;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceRSplitI8 {
    rem: []const i8 = [];
    sep: i8 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i8, sep: i8): SliceRSplitI8 {
        return SliceRSplitI8{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i8)? {
        if (_.finished) { return null; }
        let i = _.rem.len;
        while (i > 0) {
            i -= 1;
            if (_.rem[i] == _.sep) {
                const part = _.rem[i + 1 .. _.rem.len];
                _.rem = _.rem[0 .. i];
                return part;
            }
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceSplitNI8 {
    rem: []const i8 = [];
    sep: i8 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const i8, sep: i8, max_parts: usize): SliceSplitNI8 {
        return SliceSplitNI8{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const i8)? {
        if (_.remaining_splits == 0) { return null; }
        if (_.remaining_splits == 1) {
            _.remaining_splits = 0;
            return _.rem;
        }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                _.remaining_splits -= 1;
                return part;
            }
            i += 1;
        }
        _.remaining_splits = 0;
        return _.rem;
    }
}

pub struct SliceSplitOffI8 {
    rem: []const i8 = [];
    pub static fn new(slice: []const i8): SliceSplitOffI8 {
        return SliceSplitOffI8{ rem: slice };
    }
    pub fn splitOffFirst(*_): i8? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): i8? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const i8)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const i8)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const i8 { return _.rem; }
}

pub fn sliceIsSortedDescI8(s: []const i8): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedI8(s: []const i8): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqI8(s: []const i8, target: i8): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundI8(s: []const i8, target: i8): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundI8(s: []const i8, target: i8): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointI8(s: []const i8, pred: fn(i8): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyI8(s: []const i8, mid: usize): CpVec<i8> {
    let out = CpVec<i8>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyI8(s: []const i8, k_raw: usize): CpVec<i8> {
    if (s.len == 0) { return CpVec<i8>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyI8(s, s.len - k);
}
pub fn sliceSortCopyI8(s: []const i8): CpVec<i8> {
    let out = CpVec<i8>.withCapacity(s.len);
    let i: usize = 0;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let k: usize = 1;
    while (k < out.len) {
        const key = out.at(k);
        let j = k;
        while (j > 0 && out.at(j - 1) > key) {
            out.set(j, out.at(j - 1));
            j -= 1;
        }
        out.set(j, key);
        k += 1;
    }
    return out;
}
pub fn sliceUniqueCopyI8(s: []const i8): CpVec<i8> {
    let out = CpVec<i8>.new();
    let i: usize = 0;
    while (i < s.len) {
        let found = false;
        let j: usize = 0;
        while (j < out.len) {
            if (out.at(j) == s[i]) { found = true; break; }
            j += 1;
        }
        if (!found) { out.push(s[i]); }
        i += 1;
    }
    return out;
}

// ==================== I16 (i16) Advanced Slice Algorithms ====================
pub struct RChunksI16 {
    rem: []const i16 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i16, size: usize): RChunksI16 {
        return RChunksI16{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i16)? {
        if (_.rem.len == 0) { return null; }
        const n = if (_.chunk_size < _.rem.len) _.chunk_size else _.rem.len;
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): usize {
        if (_.rem.len == 0) { return 0; }
        return (_.rem.len + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct RChunksExactI16 {
    rem: []const i16 = [];
    remainder_slice: []const i16 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i16, size: usize): RChunksExactI16 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactI16{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const i16 { return _.remainder_slice; }
    pub fn next(*_): ([]const i16)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitI16 {
    rem: []const i16 = [];
    sep: i16 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i16, sep: i16): SliceSplitI16 {
        return SliceSplitI16{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i16)? {
        if (_.finished) { return null; }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                return part;
            }
            i += 1;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceRSplitI16 {
    rem: []const i16 = [];
    sep: i16 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i16, sep: i16): SliceRSplitI16 {
        return SliceRSplitI16{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i16)? {
        if (_.finished) { return null; }
        let i = _.rem.len;
        while (i > 0) {
            i -= 1;
            if (_.rem[i] == _.sep) {
                const part = _.rem[i + 1 .. _.rem.len];
                _.rem = _.rem[0 .. i];
                return part;
            }
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceSplitNI16 {
    rem: []const i16 = [];
    sep: i16 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const i16, sep: i16, max_parts: usize): SliceSplitNI16 {
        return SliceSplitNI16{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const i16)? {
        if (_.remaining_splits == 0) { return null; }
        if (_.remaining_splits == 1) {
            _.remaining_splits = 0;
            return _.rem;
        }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                _.remaining_splits -= 1;
                return part;
            }
            i += 1;
        }
        _.remaining_splits = 0;
        return _.rem;
    }
}

pub struct SliceSplitOffI16 {
    rem: []const i16 = [];
    pub static fn new(slice: []const i16): SliceSplitOffI16 {
        return SliceSplitOffI16{ rem: slice };
    }
    pub fn splitOffFirst(*_): i16? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): i16? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const i16)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const i16)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const i16 { return _.rem; }
}

pub fn sliceIsSortedDescI16(s: []const i16): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedI16(s: []const i16): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqI16(s: []const i16, target: i16): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundI16(s: []const i16, target: i16): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundI16(s: []const i16, target: i16): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointI16(s: []const i16, pred: fn(i16): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyI16(s: []const i16, mid: usize): CpVec<i16> {
    let out = CpVec<i16>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyI16(s: []const i16, k_raw: usize): CpVec<i16> {
    if (s.len == 0) { return CpVec<i16>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyI16(s, s.len - k);
}
pub fn sliceSortCopyI16(s: []const i16): CpVec<i16> {
    let out = CpVec<i16>.withCapacity(s.len);
    let i: usize = 0;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let k: usize = 1;
    while (k < out.len) {
        const key = out.at(k);
        let j = k;
        while (j > 0 && out.at(j - 1) > key) {
            out.set(j, out.at(j - 1));
            j -= 1;
        }
        out.set(j, key);
        k += 1;
    }
    return out;
}
pub fn sliceUniqueCopyI16(s: []const i16): CpVec<i16> {
    let out = CpVec<i16>.new();
    let i: usize = 0;
    while (i < s.len) {
        let found = false;
        let j: usize = 0;
        while (j < out.len) {
            if (out.at(j) == s[i]) { found = true; break; }
            j += 1;
        }
        if (!found) { out.push(s[i]); }
        i += 1;
    }
    return out;
}

// ==================== I32 (i32) Advanced Slice Algorithms ====================
pub struct RChunksI32 {
    rem: []const i32 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i32, size: usize): RChunksI32 {
        return RChunksI32{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i32)? {
        if (_.rem.len == 0) { return null; }
        const n = if (_.chunk_size < _.rem.len) _.chunk_size else _.rem.len;
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): usize {
        if (_.rem.len == 0) { return 0; }
        return (_.rem.len + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct RChunksExactI32 {
    rem: []const i32 = [];
    remainder_slice: []const i32 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i32, size: usize): RChunksExactI32 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactI32{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const i32 { return _.remainder_slice; }
    pub fn next(*_): ([]const i32)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitI32 {
    rem: []const i32 = [];
    sep: i32 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i32, sep: i32): SliceSplitI32 {
        return SliceSplitI32{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i32)? {
        if (_.finished) { return null; }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                return part;
            }
            i += 1;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceRSplitI32 {
    rem: []const i32 = [];
    sep: i32 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i32, sep: i32): SliceRSplitI32 {
        return SliceRSplitI32{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i32)? {
        if (_.finished) { return null; }
        let i = _.rem.len;
        while (i > 0) {
            i -= 1;
            if (_.rem[i] == _.sep) {
                const part = _.rem[i + 1 .. _.rem.len];
                _.rem = _.rem[0 .. i];
                return part;
            }
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceSplitNI32 {
    rem: []const i32 = [];
    sep: i32 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const i32, sep: i32, max_parts: usize): SliceSplitNI32 {
        return SliceSplitNI32{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const i32)? {
        if (_.remaining_splits == 0) { return null; }
        if (_.remaining_splits == 1) {
            _.remaining_splits = 0;
            return _.rem;
        }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                _.remaining_splits -= 1;
                return part;
            }
            i += 1;
        }
        _.remaining_splits = 0;
        return _.rem;
    }
}

pub struct SliceSplitOffI32 {
    rem: []const i32 = [];
    pub static fn new(slice: []const i32): SliceSplitOffI32 {
        return SliceSplitOffI32{ rem: slice };
    }
    pub fn splitOffFirst(*_): i32? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): i32? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const i32)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const i32)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const i32 { return _.rem; }
}

pub fn sliceIsSortedDescI32(s: []const i32): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedI32(s: []const i32): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqI32(s: []const i32, target: i32): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundI32(s: []const i32, target: i32): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundI32(s: []const i32, target: i32): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointI32(s: []const i32, pred: fn(i32): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyI32(s: []const i32, mid: usize): CpVec<i32> {
    let out = CpVec<i32>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyI32(s: []const i32, k_raw: usize): CpVec<i32> {
    if (s.len == 0) { return CpVec<i32>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyI32(s, s.len - k);
}
pub fn sliceSortCopyI32(s: []const i32): CpVec<i32> {
    let out = CpVec<i32>.withCapacity(s.len);
    let i: usize = 0;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let k: usize = 1;
    while (k < out.len) {
        const key = out.at(k);
        let j = k;
        while (j > 0 && out.at(j - 1) > key) {
            out.set(j, out.at(j - 1));
            j -= 1;
        }
        out.set(j, key);
        k += 1;
    }
    return out;
}
pub fn sliceUniqueCopyI32(s: []const i32): CpVec<i32> {
    let out = CpVec<i32>.new();
    let i: usize = 0;
    while (i < s.len) {
        let found = false;
        let j: usize = 0;
        while (j < out.len) {
            if (out.at(j) == s[i]) { found = true; break; }
            j += 1;
        }
        if (!found) { out.push(s[i]); }
        i += 1;
    }
    return out;
}

// ==================== I64 (i64) Advanced Slice Algorithms ====================
pub struct RChunksI64 {
    rem: []const i64 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i64, size: usize): RChunksI64 {
        return RChunksI64{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const i64)? {
        if (_.rem.len == 0) { return null; }
        const n = if (_.chunk_size < _.rem.len) _.chunk_size else _.rem.len;
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): usize {
        if (_.rem.len == 0) { return 0; }
        return (_.rem.len + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct RChunksExactI64 {
    rem: []const i64 = [];
    remainder_slice: []const i64 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const i64, size: usize): RChunksExactI64 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactI64{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const i64 { return _.remainder_slice; }
    pub fn next(*_): ([]const i64)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitI64 {
    rem: []const i64 = [];
    sep: i64 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i64, sep: i64): SliceSplitI64 {
        return SliceSplitI64{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i64)? {
        if (_.finished) { return null; }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                return part;
            }
            i += 1;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceRSplitI64 {
    rem: []const i64 = [];
    sep: i64 = 0;
    finished: bool = false;
    pub static fn new(slice: []const i64, sep: i64): SliceRSplitI64 {
        return SliceRSplitI64{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const i64)? {
        if (_.finished) { return null; }
        let i = _.rem.len;
        while (i > 0) {
            i -= 1;
            if (_.rem[i] == _.sep) {
                const part = _.rem[i + 1 .. _.rem.len];
                _.rem = _.rem[0 .. i];
                return part;
            }
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceSplitNI64 {
    rem: []const i64 = [];
    sep: i64 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const i64, sep: i64, max_parts: usize): SliceSplitNI64 {
        return SliceSplitNI64{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const i64)? {
        if (_.remaining_splits == 0) { return null; }
        if (_.remaining_splits == 1) {
            _.remaining_splits = 0;
            return _.rem;
        }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                _.remaining_splits -= 1;
                return part;
            }
            i += 1;
        }
        _.remaining_splits = 0;
        return _.rem;
    }
}

pub struct SliceSplitOffI64 {
    rem: []const i64 = [];
    pub static fn new(slice: []const i64): SliceSplitOffI64 {
        return SliceSplitOffI64{ rem: slice };
    }
    pub fn splitOffFirst(*_): i64? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): i64? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const i64)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const i64)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const i64 { return _.rem; }
}

pub fn sliceIsSortedDescI64(s: []const i64): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedI64(s: []const i64): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqI64(s: []const i64, target: i64): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundI64(s: []const i64, target: i64): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundI64(s: []const i64, target: i64): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointI64(s: []const i64, pred: fn(i64): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyI64(s: []const i64, mid: usize): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyI64(s: []const i64, k_raw: usize): CpVec<i64> {
    if (s.len == 0) { return CpVec<i64>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyI64(s, s.len - k);
}
pub fn sliceSortCopyI64(s: []const i64): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(s.len);
    let i: usize = 0;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let k: usize = 1;
    while (k < out.len) {
        const key = out.at(k);
        let j = k;
        while (j > 0 && out.at(j - 1) > key) {
            out.set(j, out.at(j - 1));
            j -= 1;
        }
        out.set(j, key);
        k += 1;
    }
    return out;
}
pub fn sliceUniqueCopyI64(s: []const i64): CpVec<i64> {
    let out = CpVec<i64>.new();
    let i: usize = 0;
    while (i < s.len) {
        let found = false;
        let j: usize = 0;
        while (j < out.len) {
            if (out.at(j) == s[i]) { found = true; break; }
            j += 1;
        }
        if (!found) { out.push(s[i]); }
        i += 1;
    }
    return out;
}

// ==================== Isize (isize) Advanced Slice Algorithms ====================
pub struct RChunksIsize {
    rem: []const isize = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const isize, size: usize): RChunksIsize {
        return RChunksIsize{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const isize)? {
        if (_.rem.len == 0) { return null; }
        const n = if (_.chunk_size < _.rem.len) _.chunk_size else _.rem.len;
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): usize {
        if (_.rem.len == 0) { return 0; }
        return (_.rem.len + _.chunk_size - 1) / _.chunk_size;
    }
}

pub struct RChunksExactIsize {
    rem: []const isize = [];
    remainder_slice: []const isize = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const isize, size: usize): RChunksExactIsize {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactIsize{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const isize { return _.remainder_slice; }
    pub fn next(*_): ([]const isize)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitIsize {
    rem: []const isize = [];
    sep: isize = 0;
    finished: bool = false;
    pub static fn new(slice: []const isize, sep: isize): SliceSplitIsize {
        return SliceSplitIsize{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const isize)? {
        if (_.finished) { return null; }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                return part;
            }
            i += 1;
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceRSplitIsize {
    rem: []const isize = [];
    sep: isize = 0;
    finished: bool = false;
    pub static fn new(slice: []const isize, sep: isize): SliceRSplitIsize {
        return SliceRSplitIsize{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const isize)? {
        if (_.finished) { return null; }
        let i = _.rem.len;
        while (i > 0) {
            i -= 1;
            if (_.rem[i] == _.sep) {
                const part = _.rem[i + 1 .. _.rem.len];
                _.rem = _.rem[0 .. i];
                return part;
            }
        }
        _.finished = true;
        return _.rem;
    }
}

pub struct SliceSplitNIsize {
    rem: []const isize = [];
    sep: isize = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const isize, sep: isize, max_parts: usize): SliceSplitNIsize {
        return SliceSplitNIsize{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const isize)? {
        if (_.remaining_splits == 0) { return null; }
        if (_.remaining_splits == 1) {
            _.remaining_splits = 0;
            return _.rem;
        }
        let i: usize = 0;
        while (i < _.rem.len) {
            if (_.rem[i] == _.sep) {
                const part = _.rem[0 .. i];
                _.rem = _.rem[i + 1 .. _.rem.len];
                _.remaining_splits -= 1;
                return part;
            }
            i += 1;
        }
        _.remaining_splits = 0;
        return _.rem;
    }
}

pub struct SliceSplitOffIsize {
    rem: []const isize = [];
    pub static fn new(slice: []const isize): SliceSplitOffIsize {
        return SliceSplitOffIsize{ rem: slice };
    }
    pub fn splitOffFirst(*_): isize? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): isize? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const isize)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const isize)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const isize { return _.rem; }
}

pub fn sliceIsSortedDescIsize(s: []const isize): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedIsize(s: []const isize): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqIsize(s: []const isize, target: isize): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundIsize(s: []const isize, target: isize): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundIsize(s: []const isize, target: isize): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointIsize(s: []const isize, pred: fn(isize): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyIsize(s: []const isize, mid: usize): CpVec<isize> {
    let out = CpVec<isize>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyIsize(s: []const isize, k_raw: usize): CpVec<isize> {
    if (s.len == 0) { return CpVec<isize>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyIsize(s, s.len - k);
}
pub fn sliceSortCopyIsize(s: []const isize): CpVec<isize> {
    let out = CpVec<isize>.withCapacity(s.len);
    let i: usize = 0;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let k: usize = 1;
    while (k < out.len) {
        const key = out.at(k);
        let j = k;
        while (j > 0 && out.at(j - 1) > key) {
            out.set(j, out.at(j - 1));
            j -= 1;
        }
        out.set(j, key);
        k += 1;
    }
    return out;
}
pub fn sliceUniqueCopyIsize(s: []const isize): CpVec<isize> {
    let out = CpVec<isize>.new();
    let i: usize = 0;
    while (i < s.len) {
        let found = false;
        let j: usize = 0;
        while (j < out.len) {
            if (out.at(j) == s[i]) { found = true; break; }
            j += 1;
        }
        if (!found) { out.push(s[i]); }
        i += 1;
    }
    return out;
}

