// standback::iter_ops — Rust iterator combinators, partition_point, is_sorted, dedup, and retain
const std = @import("std");

/// Enumerated item `(index, value)` for `i64`.
pub struct EnumeratedI64 {
    pub index: usize,
    pub value: i64,
}

/// `Iterator::step_by` over `[]const i64`.
pub struct StepByI64 {
    pub data: []const i64,
    pub step: usize,
    pub pos: usize,

    pub static fn init(data: []const i64, step: usize): StepByI64 {
        return StepByI64{
            data: data,
            step: if (step == 0) 1 else step,
            pos: 0,
        };
    }

    pub fn next(*_): i64? {
        if (_.pos >= _.data.len) return null;
        let v = _.data[_.pos];
        _.pos += _.step;
        return v;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return ((_.data.len - _.pos) + _.step - 1) / _.step;
    }
}

/// `Iterator::chain` over two `[]const i64` slices.
pub struct ChainI64 {
    pub first: []const i64,
    pub second: []const i64,
    pub idx: usize,

    pub static fn init(first: []const i64, second: []const i64): ChainI64 {
        return ChainI64{ first: first, second: second, idx: 0 };
    }

    pub fn next(*_): i64? {
        if (_.idx < _.first.len) {
            let v = _.first[_.idx];
            _.idx += 1;
            return v;
        }
        let s_idx = _.idx - _.first.len;
        if (s_idx < _.second.len) {
            let v = _.second[s_idx];
            _.idx += 1;
            return v;
        }
        return null;
    }

    pub fn totalLen(): usize {
        return _.first.len + _.second.len;
    }
}

/// `Iterator::zip` over two `[]const i64` slices.
pub struct ZipI64 {
    pub left: []const i64,
    pub right: []const i64,
    pub pos: usize,

    pub static fn init(left: []const i64, right: []const i64): ZipI64 {
        return ZipI64{ left: left, right: right, pos: 0 };
    }

    pub fn next(*_): ZipItemI64? {
        if (_.pos >= _.left.len or _.pos >= _.right.len) return null;
        let item = ZipItemI64{ left: _.left[_.pos], right: _.right[_.pos] };
        _.pos += 1;
        return item;
    }

    pub fn len(): usize {
        let m = if (_.left.len < _.right.len) _.left.len else _.right.len;
        if (_.pos >= m) return 0;
        return m - _.pos;
    }
}

pub struct ZipItemI64 {
    pub left: i64,
    pub right: i64,
}

/// `Iterator::enumerate` over `[]const i64`.
pub struct EnumerateI64 {
    pub data: []const i64,
    pub pos: usize,

    pub static fn init(data: []const i64): EnumerateI64 {
        return EnumerateI64{ data: data, pos: 0 };
    }

    pub fn next(*_): EnumeratedI64? {
        if (_.pos >= _.data.len) return null;
        let item = EnumeratedI64{ index: _.pos, value: _.data[_.pos] };
        _.pos += 1;
        return item;
    }
}

/// `Iterator::take` over `[]const i64`.
pub struct TakeI64 {
    pub data: []const i64,
    pub limit: usize,
    pub pos: usize,

    pub static fn init(data: []const i64, limit: usize): TakeI64 {
        let cap = if (limit < data.len) limit else data.len;
        return TakeI64{ data: data, limit: cap, pos: 0 };
    }

    pub fn next(*_): i64? {
        if (_.pos >= _.limit) return null;
        let v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
}

/// `Iterator::skip` over `[]const i64`.
pub struct SkipI64 {
    pub data: []const i64,
    pub pos: usize,

    pub static fn init(data: []const i64, skip_count: usize): SkipI64 {
        let start = if (skip_count < data.len) skip_count else data.len;
        return SkipI64{ data: data, pos: start };
    }

    pub fn next(*_): i64? {
        if (_.pos >= _.data.len) return null;
        let v = _.data[_.pos];
        _.pos += 1;
        return v;
    }
}

/// `slice::partition_point` (Rust 1.52) — binary search for first index where `pred(x)` is false.
pub fn partitionPointByI64(data: []const i64, pred: *const fn (i64) bool): usize {
    let lo: usize = 0;
    let hi: usize = data.len;
    while (lo < hi) {
        let mid = lo + (hi - lo) / 2;
        if (pred(data[mid])) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// `slice::is_sorted` (Rust 1.82) for `i64`.
pub fn iterIsSortedI64(data: []const i64): bool {
    if (data.len < 2) return true;
    let i: usize = 1;
    while (i < data.len) : (i += 1) {
        if (data[i] < data[i - 1]) return false;
    }
    return true;
}

/// `slice::is_sorted_by` (Rust 1.82) for `i64`.
pub fn isSortedByI64(data: []const i64, cmp: *const fn (i64, i64) bool): bool {
    if (data.len < 2) return true;
    let i: usize = 1;
    while (i < data.len) : (i += 1) {
        if (!cmp(data[i - 1], data[i])) return false;
    }
    return true;
}

/// `Vec::dedup` in-place on a mutable slice; returns the new logical length.
pub fn iterDedupLenI64(data: []i64): usize {
    if (data.len < 2) return data.len;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < data.len) : (read_idx += 1) {
        if (data[read_idx] != data[write_idx - 1]) {
            data[write_idx] = data[read_idx];
            write_idx += 1;
        }
    }
    return write_idx;
}

/// `Vec::retain` in-place on a mutable slice; returns the new logical length.
pub fn retainInPlaceI64(data: []i64, pred: *const fn (i64) bool): usize {
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < data.len) : (read_idx += 1) {
        if (pred(data[read_idx])) {
            data[write_idx] = data[read_idx];
            write_idx += 1;
        }
    }
    return write_idx;
}

/// `Iterator::fold` for `i64`.
pub fn foldI64(data: []const i64, initial: i64, f: *const fn (i64, i64) i64): i64 {
    let acc = initial;
    for (v of data) {
        acc = f(acc, v);
    }
    return acc;
}

/// `Iterator::all` for `i64`.
pub fn allI64(data: []const i64, pred: *const fn (i64) bool): bool {
    for (v of data) {
        if (!pred(v)) return false;
    }
    return true;
}

/// `Iterator::any` for `i64`.
pub fn anyI64(data: []const i64, pred: *const fn (i64) bool): bool {
    for (v of data) {
        if (pred(v)) return true;
    }
    return false;
}

/// `Iterator::position` for `i64`.
pub fn positionI64(data: []const i64, pred: *const fn (i64) bool): usize? {
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        if (pred(data[i])) return i;
    }
    return null;
}

/// `Iterator::rposition` for `i64`.
pub fn rpositionI64(data: []const i64, pred: *const fn (i64) bool): usize? {
    let i = data.len;
    while (i > 0) {
        i -= 1;
        if (pred(data[i])) return i;
    }
    return null;
}

/// `Iterator::min` for `i64`.
pub fn minI64(data: []const i64): i64? {
    if (data.len == 0) return null;
    let best = data[0];
    for (v of data[1..]) {
        if (v < best) best = v;
    }
    return best;
}

/// `Iterator::max` for `i64`.
pub fn maxI64(data: []const i64): i64? {
    if (data.len == 0) return null;
    let best = data[0];
    for (v of data[1..]) {
        if (v > best) best = v;
    }
    return best;
}

/// `Iterator::sum` for `i64` (saturating).
pub fn sumI64(data: []const i64): i64 {
    let acc: i64 = 0;
    for (v of data) {
        acc +|= v;
    }
    return acc;
}

/// `Iterator::intersperse` for `i64` allocating a new slice.
pub fn intersperseI64(allocator: std.mem.Allocator, data: []const i64, sep: i64): ![]i64 {
    if (data.len == 0) return try unsafe { allocator.alloc(i64, 0) };
    let out = try unsafe { allocator.alloc(i64, data.len * 2 - 1) };
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        out[i * 2] = data[i];
        if (i + 1 < data.len) {
            out[i * 2 + 1] = sep;
        }
    }
    return out;
}

/// `Iterator::cmp` lexicographical ordering of two `i64` slices (`-1`, `0`, `1`).
pub fn lexCmpI64(a: []const i64, b: []const i64): i8 {
    let n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
