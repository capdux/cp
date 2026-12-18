// konst/src/slice_algo_unsigned.cp — Advanced const slice algorithms: rchunks, split, rsplit, split_n, split_off, bounds, rotate, sort, unique (unsigned integers).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/slice/slice_iter_methods.rs`, `src/slice/slice_is_sorted_methods.rs`, `src/slice/slice_split_off.rs`).

import { CpVec } from "cap:col";

// ==================== U8 (u8) Advanced Slice Algorithms ====================
pub struct RChunksU8 {
    rem: []const u8 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u8, size: usize): RChunksU8 {
        return RChunksU8{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u8)? {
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

pub struct RChunksExactU8 {
    rem: []const u8 = [];
    remainder_slice: []const u8 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u8, size: usize): RChunksExactU8 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactU8{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const u8 { return _.remainder_slice; }
    pub fn next(*_): ([]const u8)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitU8 {
    rem: []const u8 = [];
    sep: u8 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u8, sep: u8): SliceSplitU8 {
        return SliceSplitU8{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u8)? {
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

pub struct SliceRSplitU8 {
    rem: []const u8 = [];
    sep: u8 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u8, sep: u8): SliceRSplitU8 {
        return SliceRSplitU8{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u8)? {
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

pub struct SliceSplitNU8 {
    rem: []const u8 = [];
    sep: u8 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const u8, sep: u8, max_parts: usize): SliceSplitNU8 {
        return SliceSplitNU8{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const u8)? {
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

pub struct SliceSplitOffU8 {
    rem: []const u8 = [];
    pub static fn new(slice: []const u8): SliceSplitOffU8 {
        return SliceSplitOffU8{ rem: slice };
    }
    pub fn splitOffFirst(*_): u8? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): u8? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const u8)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const u8)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const u8 { return _.rem; }
}

pub fn sliceIsSortedDescU8(s: []const u8): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedU8(s: []const u8): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqU8(s: []const u8, target: u8): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundU8(s: []const u8, target: u8): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundU8(s: []const u8, target: u8): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointU8(s: []const u8, pred: fn(u8): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyU8(s: []const u8, mid: usize): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyU8(s: []const u8, k_raw: usize): CpVec<u8> {
    if (s.len == 0) { return CpVec<u8>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyU8(s, s.len - k);
}
pub fn sliceSortCopyU8(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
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
pub fn sliceUniqueCopyU8(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.new();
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

// ==================== U16 (u16) Advanced Slice Algorithms ====================
pub struct RChunksU16 {
    rem: []const u16 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u16, size: usize): RChunksU16 {
        return RChunksU16{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u16)? {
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

pub struct RChunksExactU16 {
    rem: []const u16 = [];
    remainder_slice: []const u16 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u16, size: usize): RChunksExactU16 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactU16{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const u16 { return _.remainder_slice; }
    pub fn next(*_): ([]const u16)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitU16 {
    rem: []const u16 = [];
    sep: u16 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u16, sep: u16): SliceSplitU16 {
        return SliceSplitU16{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u16)? {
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

pub struct SliceRSplitU16 {
    rem: []const u16 = [];
    sep: u16 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u16, sep: u16): SliceRSplitU16 {
        return SliceRSplitU16{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u16)? {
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

pub struct SliceSplitNU16 {
    rem: []const u16 = [];
    sep: u16 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const u16, sep: u16, max_parts: usize): SliceSplitNU16 {
        return SliceSplitNU16{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const u16)? {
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

pub struct SliceSplitOffU16 {
    rem: []const u16 = [];
    pub static fn new(slice: []const u16): SliceSplitOffU16 {
        return SliceSplitOffU16{ rem: slice };
    }
    pub fn splitOffFirst(*_): u16? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): u16? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const u16)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const u16)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const u16 { return _.rem; }
}

pub fn sliceIsSortedDescU16(s: []const u16): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedU16(s: []const u16): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqU16(s: []const u16, target: u16): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundU16(s: []const u16, target: u16): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundU16(s: []const u16, target: u16): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointU16(s: []const u16, pred: fn(u16): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyU16(s: []const u16, mid: usize): CpVec<u16> {
    let out = CpVec<u16>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyU16(s: []const u16, k_raw: usize): CpVec<u16> {
    if (s.len == 0) { return CpVec<u16>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyU16(s, s.len - k);
}
pub fn sliceSortCopyU16(s: []const u16): CpVec<u16> {
    let out = CpVec<u16>.withCapacity(s.len);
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
pub fn sliceUniqueCopyU16(s: []const u16): CpVec<u16> {
    let out = CpVec<u16>.new();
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

// ==================== U32 (u32) Advanced Slice Algorithms ====================
pub struct RChunksU32 {
    rem: []const u32 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u32, size: usize): RChunksU32 {
        return RChunksU32{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u32)? {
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

pub struct RChunksExactU32 {
    rem: []const u32 = [];
    remainder_slice: []const u32 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u32, size: usize): RChunksExactU32 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactU32{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const u32 { return _.remainder_slice; }
    pub fn next(*_): ([]const u32)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitU32 {
    rem: []const u32 = [];
    sep: u32 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u32, sep: u32): SliceSplitU32 {
        return SliceSplitU32{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u32)? {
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

pub struct SliceRSplitU32 {
    rem: []const u32 = [];
    sep: u32 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u32, sep: u32): SliceRSplitU32 {
        return SliceRSplitU32{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u32)? {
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

pub struct SliceSplitNU32 {
    rem: []const u32 = [];
    sep: u32 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const u32, sep: u32, max_parts: usize): SliceSplitNU32 {
        return SliceSplitNU32{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const u32)? {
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

pub struct SliceSplitOffU32 {
    rem: []const u32 = [];
    pub static fn new(slice: []const u32): SliceSplitOffU32 {
        return SliceSplitOffU32{ rem: slice };
    }
    pub fn splitOffFirst(*_): u32? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): u32? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const u32)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const u32)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const u32 { return _.rem; }
}

pub fn sliceIsSortedDescU32(s: []const u32): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedU32(s: []const u32): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqU32(s: []const u32, target: u32): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundU32(s: []const u32, target: u32): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundU32(s: []const u32, target: u32): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointU32(s: []const u32, pred: fn(u32): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyU32(s: []const u32, mid: usize): CpVec<u32> {
    let out = CpVec<u32>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyU32(s: []const u32, k_raw: usize): CpVec<u32> {
    if (s.len == 0) { return CpVec<u32>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyU32(s, s.len - k);
}
pub fn sliceSortCopyU32(s: []const u32): CpVec<u32> {
    let out = CpVec<u32>.withCapacity(s.len);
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
pub fn sliceUniqueCopyU32(s: []const u32): CpVec<u32> {
    let out = CpVec<u32>.new();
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

// ==================== U64 (u64) Advanced Slice Algorithms ====================
pub struct RChunksU64 {
    rem: []const u64 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u64, size: usize): RChunksU64 {
        return RChunksU64{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const u64)? {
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

pub struct RChunksExactU64 {
    rem: []const u64 = [];
    remainder_slice: []const u64 = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const u64, size: usize): RChunksExactU64 {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactU64{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const u64 { return _.remainder_slice; }
    pub fn next(*_): ([]const u64)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitU64 {
    rem: []const u64 = [];
    sep: u64 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u64, sep: u64): SliceSplitU64 {
        return SliceSplitU64{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u64)? {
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

pub struct SliceRSplitU64 {
    rem: []const u64 = [];
    sep: u64 = 0;
    finished: bool = false;
    pub static fn new(slice: []const u64, sep: u64): SliceRSplitU64 {
        return SliceRSplitU64{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const u64)? {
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

pub struct SliceSplitNU64 {
    rem: []const u64 = [];
    sep: u64 = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const u64, sep: u64, max_parts: usize): SliceSplitNU64 {
        return SliceSplitNU64{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const u64)? {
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

pub struct SliceSplitOffU64 {
    rem: []const u64 = [];
    pub static fn new(slice: []const u64): SliceSplitOffU64 {
        return SliceSplitOffU64{ rem: slice };
    }
    pub fn splitOffFirst(*_): u64? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): u64? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const u64)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const u64)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const u64 { return _.rem; }
}

pub fn sliceIsSortedDescU64(s: []const u64): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedU64(s: []const u64): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqU64(s: []const u64, target: u64): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundU64(s: []const u64, target: u64): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundU64(s: []const u64, target: u64): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointU64(s: []const u64, pred: fn(u64): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyU64(s: []const u64, mid: usize): CpVec<u64> {
    let out = CpVec<u64>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyU64(s: []const u64, k_raw: usize): CpVec<u64> {
    if (s.len == 0) { return CpVec<u64>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyU64(s, s.len - k);
}
pub fn sliceSortCopyU64(s: []const u64): CpVec<u64> {
    let out = CpVec<u64>.withCapacity(s.len);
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
pub fn sliceUniqueCopyU64(s: []const u64): CpVec<u64> {
    let out = CpVec<u64>.new();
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

// ==================== Usize (usize) Advanced Slice Algorithms ====================
pub struct RChunksUsize {
    rem: []const usize = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const usize, size: usize): RChunksUsize {
        return RChunksUsize{ rem: slice, chunk_size: if (size == 0) 1 else size };
    }
    pub fn next(*_): ([]const usize)? {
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

pub struct RChunksExactUsize {
    rem: []const usize = [];
    remainder_slice: []const usize = [];
    chunk_size: usize = 1;
    pub static fn new(slice: []const usize, size: usize): RChunksExactUsize {
        const cs = if (size == 0) 1 else size;
        const rlen = slice.len % cs;
        return RChunksExactUsize{ rem: slice[rlen .. slice.len], remainder_slice: slice[0 .. rlen], chunk_size: cs };
    }
    pub fn remainder(): []const usize { return _.remainder_slice; }
    pub fn next(*_): ([]const usize)? {
        if (_.rem.len < _.chunk_size) { return null; }
        const out = _.rem[_.rem.len - _.chunk_size .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - _.chunk_size];
        return out;
    }
}

pub struct SliceSplitUsize {
    rem: []const usize = [];
    sep: usize = 0;
    finished: bool = false;
    pub static fn new(slice: []const usize, sep: usize): SliceSplitUsize {
        return SliceSplitUsize{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const usize)? {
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

pub struct SliceRSplitUsize {
    rem: []const usize = [];
    sep: usize = 0;
    finished: bool = false;
    pub static fn new(slice: []const usize, sep: usize): SliceRSplitUsize {
        return SliceRSplitUsize{ rem: slice, sep: sep, finished: false };
    }
    pub fn next(*_): ([]const usize)? {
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

pub struct SliceSplitNUsize {
    rem: []const usize = [];
    sep: usize = 0;
    remaining_splits: usize = 0;
    pub static fn new(slice: []const usize, sep: usize, max_parts: usize): SliceSplitNUsize {
        return SliceSplitNUsize{ rem: slice, sep: sep, remaining_splits: max_parts };
    }
    pub fn next(*_): ([]const usize)? {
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

pub struct SliceSplitOffUsize {
    rem: []const usize = [];
    pub static fn new(slice: []const usize): SliceSplitOffUsize {
        return SliceSplitOffUsize{ rem: slice };
    }
    pub fn splitOffFirst(*_): usize? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[0];
        _.rem = _.rem[1 .. _.rem.len];
        return v;
    }
    pub fn splitOffLast(*_): usize? {
        if (_.rem.len == 0) { return null; }
        const v = _.rem[_.rem.len - 1];
        _.rem = _.rem[0 .. _.rem.len - 1];
        return v;
    }
    pub fn splitOffPrefix(*_, n: usize): ([]const usize)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[0 .. n];
        _.rem = _.rem[n .. _.rem.len];
        return out;
    }
    pub fn splitOffSuffix(*_, n: usize): ([]const usize)? {
        if (n > _.rem.len) { return null; }
        const out = _.rem[_.rem.len - n .. _.rem.len];
        _.rem = _.rem[0 .. _.rem.len - n];
        return out;
    }
    pub fn remaining(): []const usize { return _.rem; }
}

pub fn sliceIsSortedDescUsize(s: []const usize): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] > s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceIsStrictlySortedUsize(s: []const usize): bool {
    let i: usize = 1;
    while (i < s.len) { if (s[i] <= s[i - 1]) { return false; } i += 1; }
    return true;
}
pub fn sliceCountEqUsize(s: []const usize, target: usize): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < s.len) { if (s[i] == target) { c += 1; } i += 1; }
    return c;
}
pub fn sliceLowerBoundUsize(s: []const usize, target: usize): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceUpperBoundUsize(s: []const usize, target: usize): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn slicePartitionPointUsize(s: []const usize, pred: fn(usize): bool): usize {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(s[mid])) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
pub fn sliceRotateLeftCopyUsize(s: []const usize, mid: usize): CpVec<usize> {
    let out = CpVec<usize>.withCapacity(s.len);
    if (s.len == 0) { return out; }
    const k = mid % s.len;
    let i = k;
    while (i < s.len) { out.push(s[i]); i += 1; }
    let j: usize = 0;
    while (j < k) { out.push(s[j]); j += 1; }
    return out;
}
pub fn sliceRotateRightCopyUsize(s: []const usize, k_raw: usize): CpVec<usize> {
    if (s.len == 0) { return CpVec<usize>.new(); }
    const k = k_raw % s.len;
    return sliceRotateLeftCopyUsize(s, s.len - k);
}
pub fn sliceSortCopyUsize(s: []const usize): CpVec<usize> {
    let out = CpVec<usize>.withCapacity(s.len);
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
pub fn sliceUniqueCopyUsize(s: []const usize): CpVec<usize> {
    let out = CpVec<usize>.new();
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

