// standback::v1_48_slice_chunks — Rust 1.48+ slice chunking, windowing, and fill backports
const std = @import("std");

/// Forward exact-size chunk iterator over `[]const u8` (`slice::chunks_exact`).
pub struct ByteChunksExact {
    pub data: []const u8,
    pub chunk_size: usize,
    pub pos: usize,

    pub static fn init(data: []const u8, chunk_size: usize): ByteChunksExact {
        let cs = if (chunk_size == 0) 1 else chunk_size;
        let full_len = (data.len / cs) * cs;
        return ByteChunksExact{
            data: data[0..full_len],
            chunk_size: cs,
            pos: 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos + _.chunk_size > _.data.len) return null;
        let start = _.pos;
        _.pos += _.chunk_size;
        return _.data[start.._.pos];
    }

    pub fn len(): usize {
        if (_.pos >= _.data.len) return 0;
        return (_.data.len - _.pos) / _.chunk_size;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Remainder of `slice::chunks_exact`.
pub fn byteChunksExactRemainder(data: []const u8, chunk_size: usize): []const u8 {
    let cs = if (chunk_size == 0) 1 else chunk_size;
    let rem = data.len % cs;
    return data[data.len - rem ..];
}

/// Reverse exact-size chunk iterator (`slice::rchunks_exact`).
pub struct ByteRChunksExact {
    pub data: []const u8,
    pub chunk_size: usize,
    pub end: usize,

    pub static fn init(data: []const u8, chunk_size: usize): ByteRChunksExact {
        let cs = if (chunk_size == 0) 1 else chunk_size;
        let rem = data.len % cs;
        return ByteRChunksExact{
            data: data[rem..],
            chunk_size: cs,
            end: data.len - rem,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.end < _.chunk_size) return null;
        let e = _.end;
        _.end -= _.chunk_size;
        return _.data[_.end..e];
    }

    pub fn len(): usize {
        return _.end / _.chunk_size;
    }
}

/// Remainder of `slice::rchunks_exact`.
pub fn byteRChunksExactRemainder(data: []const u8, chunk_size: usize): []const u8 {
    let cs = if (chunk_size == 0) 1 else chunk_size;
    let rem = data.len % cs;
    return data[0..rem];
}

/// Sliding window iterator over `[]const u8` (`slice::windows`).
pub struct ByteWindows {
    pub data: []const u8,
    pub size: usize,
    pub pos: usize,

    pub static fn init(data: []const u8, size: usize): ByteWindows {
        return ByteWindows{
            data: data,
            size: if (size == 0) 1 else size,
            pos: 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos + _.size > _.data.len) return null;
        let start = _.pos;
        _.pos += 1;
        return _.data[start .. start + _.size];
    }

    pub fn remaining(): usize {
        if (_.pos + _.size > _.data.len) return 0;
        return _.data.len - _.size - _.pos + 1;
    }
}

/// Sliding window iterator over `[]const i64`.
pub struct I64Windows {
    pub data: []const i64,
    pub size: usize,
    pub pos: usize,

    pub static fn init(data: []const i64, size: usize): I64Windows {
        return I64Windows{
            data: data,
            size: if (size == 0) 1 else size,
            pos: 0,
        };
    }

    pub fn next(*_): ([]const i64)? {
        if (_.pos + _.size > _.data.len) return null;
        let start = _.pos;
        _.pos += 1;
        return _.data[start .. start + _.size];
    }

    pub fn remaining(): usize {
        if (_.pos + _.size > _.data.len) return 0;
        return _.data.len - _.size - _.pos + 1;
    }
}

/// Split-at-most-N iterator over bytes (`slice::splitn`).
pub struct ByteSplitN {
    pub data: []const u8,
    pub delim: u8,
    pub remaining_parts: usize,
    pub pos: usize,
    pub finished: bool,

    pub static fn init(data: []const u8, delim: u8, n: usize): ByteSplitN {
        return ByteSplitN{
            data: data,
            delim: delim,
            remaining_parts: n,
            pos: 0,
            finished: n == 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.finished) return null;
        if (_.remaining_parts == 1) {
            _.finished = true;
            _.remaining_parts = 0;
            return _.data[_.pos..];
        }
        let i = _.pos;
        while (i < _.data.len) : (i += 1) {
            if (_.data[i] == _.delim) {
                let start = _.pos;
                _.pos = i + 1;
                _.remaining_parts -= 1;
                return _.data[start..i];
            }
        }
        _.finished = true;
        _.remaining_parts = 0;
        return _.data[_.pos..];
    }
}

/// Split-first result for `[]const u8`.
pub struct SplitFirstByte {
    pub first: u8,
    pub rest: []const u8,
}

/// Split-last result for `[]const u8`.
pub struct SplitLastByte {
    pub last: u8,
    pub init_slice: []const u8,
}

/// `slice::split_first` for `[]const u8`.
pub fn splitFirstByte(data: []const u8): SplitFirstByte? {
    if (data.len == 0) return null;
    return SplitFirstByte{ first: data[0], rest: data[1..] };
}

/// `slice::split_last` for `[]const u8`.
pub fn splitLastByte(data: []const u8): SplitLastByte? {
    if (data.len == 0) return null;
    return SplitLastByte{ last: data[data.len - 1], init_slice: data[0 .. data.len - 1] };
}

/// `slice::fill` (Rust 1.50) for bytes.
pub fn chunkFillBytes(dst: []u8, value: u8) {
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = value;
    }
}

/// `slice::fill` (Rust 1.50) for `i64`.
pub fn chunkFillI64(dst: []i64, value: i64) {
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = value;
    }
}

/// `slice::fill_with` (Rust 1.50) for `i64` using a generator function.
pub fn fillI64With(dst: []i64, f: *const fn (usize) i64) {
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = f(i);
    }
}

/// `slice::swap_with_slice` for bytes; returns `false` on length mismatch.
pub fn swapWithSliceBytes(a: []u8, b: []u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let tmp = a[i];
        a[i] = b[i];
        b[i] = tmp;
    }
    return true;
}

/// `slice::swap_with_slice` for `i64`; returns `false` on length mismatch.
pub fn swapWithSliceI64(a: []i64, b: []i64): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let tmp = a[i];
        a[i] = b[i];
        b[i] = tmp;
    }
    return true;
}

/// `slice::copy_within` (Rust 1.37) for `u8` with overlap safety.
pub fn copyWithinBytes(buf: []u8, src_start: usize, src_end: usize, dest: usize): bool {
    if (src_start > src_end or src_end > buf.len) return false;
    let count = src_end - src_start;
    if (dest + count > buf.len) return false;
    if (count == 0 or src_start == dest) return true;
    if (dest < src_start) {
        let i: usize = 0;
        while (i < count) : (i += 1) {
            buf[dest + i] = buf[src_start + i];
        }
    } else {
        let i = count;
        while (i > 0) {
            i -= 1;
            buf[dest + i] = buf[src_start + i];
        }
    }
    return true;
}

/// `slice::rotate_left` (Rust 1.26) for `i64`.
pub fn rotateLeftI64(buf: []i64, mid: usize): bool {
    if (mid > buf.len) return false;
    if (mid == 0 or mid == buf.len) return true;
    reverseI64(buf[0..mid]);
    reverseI64(buf[mid..]);
    reverseI64(buf);
    return true;
}

/// `slice::rotate_right` (Rust 1.26) for `i64`.
pub fn rotateRightI64(buf: []i64, k: usize): bool {
    if (k > buf.len) return false;
    return rotateLeftI64(buf, buf.len - k);
}

fn reverseI64(buf: []i64) {
    if (buf.len < 2) return;
    let lo: usize = 0;
    let hi: usize = buf.len - 1;
    while (lo < hi) {
        let tmp = buf[lo];
        buf[lo] = buf[hi];
        buf[hi] = tmp;
        lo += 1;
        hi -= 1;
    }
}

/// `slice::strip_prefix` (Rust 1.51) for `[]const u8`.
pub fn sliceStripPrefix(data: []const u8, prefix: []const u8): ([]const u8)? {
    if (data.len < prefix.len) return null;
    if (!std.mem.eql(u8, data[0..prefix.len], prefix)) return null;
    return data[prefix.len..];
}

/// `slice::strip_suffix` (Rust 1.51) for `[]const u8`.
pub fn sliceStripSuffix(data: []const u8, suffix: []const u8): ([]const u8)? {
    if (data.len < suffix.len) return null;
    let start = data.len - suffix.len;
    if (!std.mem.eql(u8, data[start..], suffix)) return null;
    return data[0..start];
}

/// `slice::split_at_checked` (Rust 1.80) pair for `[]const u8`.
pub struct ByteSlicePair {
    pub left: []const u8,
    pub right: []const u8,
}

pub fn splitAtCheckedBytes(data: []const u8, mid: usize): ByteSlicePair? {
    if (mid > data.len) return null;
    return ByteSlicePair{
        left: data[0..mid],
        right: data[mid..],
    };
}
