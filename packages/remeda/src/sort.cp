const std = @import("std");

pub enum SortDirection {
    asc,
    desc,
}

/// Stable merge sort using comparator `cmp(a, b) < 0` when `a` precedes `b`.
fn mergeSortSlice(alloc: std.mem.Allocator, comptime T: type, buf: []T, tmp: []T, cmp: fn (T, T) i32) {
    if (buf.len <= 1) return;
    if (buf.len <= 16) {
        let i: usize = 1;
        while (i < buf.len) : (i += 1) {
            const key = buf[i];
            let j: usize = i;
            while (j > 0 && cmp(buf[j - 1], key) > 0) : (j -= 1) {
                buf[j] = buf[j - 1];
            }
            buf[j] = key;
        }
        return;
    }
    const mid = buf.len / 2;
    mergeSortSlice(alloc, T, buf[0..mid], tmp[0..mid], cmp);
    mergeSortSlice(alloc, T, buf[mid..], tmp[mid..], cmp);

    let li: usize = 0;
    let ri: usize = mid;
    let wi: usize = 0;
    while (li < mid && ri < buf.len) : (wi += 1) {
        if (cmp(buf[li], buf[ri]) <= 0) {
            tmp[wi] = buf[li];
            li += 1;
        } else {
            tmp[wi] = buf[ri];
            ri += 1;
        }
    }
    while (li < mid) {
        tmp[wi] = buf[li];
        li += 1;
        wi += 1;
    }
    while (ri < buf.len) {
        tmp[wi] = buf[ri];
        ri += 1;
        wi += 1;
    }
    @memcpy(buf, tmp[0..buf.len]);
}

pub fn sort(alloc: std.mem.Allocator, comptime T: type, data: []const T, cmp: fn (T, T) i32): ![]T {
    let out = try unsafe { alloc.dupe(T, data) };
    if (out.len <= 1) return out;
    let tmp = try unsafe { alloc.alloc(T, out.len) };
    defer { unsafe { alloc.free(tmp); } }
    mergeSortSlice(alloc, T, out, tmp, cmp);
    return out;
}

pub fn sortByScore(alloc: std.mem.Allocator, comptime T: type, data: []const T, score: fn (T) f64, dir: SortDirection): ![]T {
    let out = try unsafe { alloc.dupe(T, data) };
    if (out.len <= 1) return out;
    // Stable insertion sort for simplicity and zero extra comparator closure overhead
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        const key_s = score(key);
        let j: usize = i;
        while (j > 0) : (j -= 1) {
            const prev_s = score(out[j - 1]);
            const should_swap = if (dir == .asc) (prev_s > key_s) else (prev_s < key_s);
            if (!should_swap) break;
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return out;
}

/// Binary search cutoff index: returns the smallest index `i` in `0..data.len` where `pred(data[i])` is true.
pub fn binarySearchCutoffIndex(comptime T: type, data: []const T, pred: fn (T) bool): usize {
    let lo: usize = 0;
    let hi: usize = data.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pred(data[mid])) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

pub fn sortedIndex(comptime T: type, data: []const T, item: T): usize {
    let lo: usize = 0;
    let hi: usize = data.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (data[mid] >= item) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

pub fn sortedLastIndex(comptime T: type, data: []const T, item: T): usize {
    let lo: usize = 0;
    let hi: usize = data.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (data[mid] > item) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

pub fn sortedIndexBy(comptime T: type, data: []const T, item: T, score: fn (T) f64): usize {
    const target = score(item);
    let lo: usize = 0;
    let hi: usize = data.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (score(data[mid]) >= target) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

pub fn sortedLastIndexBy(comptime T: type, data: []const T, item: T, score: fn (T) f64): usize {
    const target = score(item);
    let lo: usize = 0;
    let hi: usize = data.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (score(data[mid]) > target) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

pub fn sortedIndexWith(comptime T: type, data: []const T, is_less: fn (T) bool): usize {
    let lo: usize = 0;
    let hi: usize = data.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (!is_less(data[mid])) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

pub fn firstBy(comptime T: type, data: []const T, score: fn (T) f64, dir: SortDirection): T? {
    if (data.len == 0) return null;
    let best = data[0];
    let best_s = score(best);
    let i: usize = 1;
    while (i < data.len) : (i += 1) {
        const s = score(data[i]);
        const better = if (dir == .asc) (s < best_s) else (s > best_s);
        if (better) {
            best = data[i];
            best_s = s;
        }
    }
    return best;
}

pub fn takeFirstBy(alloc: std.mem.Allocator, comptime T: type, data: []const T, n: usize, score: fn (T) f64, dir: SortDirection): ![]T {
    if (n == 0 || data.len == 0) return &.{};
    const sorted = try sortByScore(alloc, T, data, score, dir);
    defer { unsafe { alloc.free(sorted); } }
    const count = if (n < sorted.len) n else sorted.len;
    return unsafe { alloc.dupe(T, sorted[0..count]) };
}

pub fn dropFirstBy(alloc: std.mem.Allocator, comptime T: type, data: []const T, n: usize, score: fn (T) f64, dir: SortDirection): ![]T {
    if (n >= data.len) return &.{};
    const sorted = try sortByScore(alloc, T, data, score, dir);
    defer { unsafe { alloc.free(sorted); } }
    return unsafe { alloc.dupe(T, sorted[n..]) };
}

pub fn nthBy(alloc: std.mem.Allocator, comptime T: type, data: []const T, index: isize, score: fn (T) f64, dir: SortDirection): !T? {
    if (data.len == 0) return null;
    const slen: isize = @intCast(data.len);
    const idx = if (index < 0) slen + index else index;
    if (idx < 0 || idx >= slen) return null;
    const sorted = try sortByScore(alloc, T, data, score, dir);
    defer { unsafe { alloc.free(sorted); } }
    const uidx: usize = @intCast(idx);
    return sorted[uidx];
}

/// Returns the 0-based rank of `item` within `data` according to `score` and `dir`.
pub fn rankBy(comptime T: type, data: []const T, item: T, score: fn (T) f64, dir: SortDirection): usize {
    const target = score(item);
    let rank: usize = 0;
    for (el of data) {
        const s = score(el);
        if (dir == .asc) {
            if (s < target) rank += 1;
        } else {
            if (s > target) rank += 1;
        }
    }
    return rank;
}

/// Binary min-heap of f64-keyed items (mirroring Remeda's internal `heap` for top-K operations).
pub struct ScoredItem {
    index: usize,
    score: f64,
}

pub struct BinaryMinHeap {
    alloc: std.mem.Allocator,
    items: std.ArrayList(ScoredItem) = .empty,

    pub static fn init(alloc: std.mem.Allocator): BinaryMinHeap {
        return BinaryMinHeap{ alloc: alloc };
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn peek(): ScoredItem? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    pub fn push(*_, item: ScoredItem): !void {
        try _.items.append(_.alloc, item);
        let i = _.items.items.len - 1;
        while (i > 0) {
            const parent = (i - 1) / 2;
            if (_.items.items[parent].score <= _.items.items[i].score) break;
            const tmp = _.items.items[parent];
            _.items.items[parent] = _.items.items[i];
            _.items.items[i] = tmp;
            i = parent;
        }
    }

    pub fn pop(*_): ScoredItem? {
        const n = _.items.items.len;
        if (n == 0) return null;
        const top = _.items.items[0];
        if (n == 1) {
            _.items.items.len = 0;
            return top;
        }
        _.items.items[0] = _.items.items[n - 1];
        _.items.items.len = n - 1;
        let i: usize = 0;
        const sz = _.items.items.len;
        while (true) {
            const left = 2 * i + 1;
            const right = 2 * i + 2;
            let smallest = i;
            if (left < sz && _.items.items[left].score < _.items.items[smallest].score) smallest = left;
            if (right < sz && _.items.items[right].score < _.items.items[smallest].score) smallest = right;
            if (smallest == i) break;
            const tmp = _.items.items[i];
            _.items.items[i] = _.items.items[smallest];
            _.items.items[smallest] = tmp;
            i = smallest;
        }
        return top;
    }
}
