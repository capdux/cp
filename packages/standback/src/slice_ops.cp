// standback::slice_ops — Rust 1.40 - 1.60 slice & array backports (fill, strip_prefix/suffix, rotate, chunks, zip)
const std = @import("std");

/// Fill every element of `slice` with `value` (`slice::fill`, Rust 1.50).
pub fn fillBytes(slice: []u8, value: u8) {
    @memset(slice, value);
}

/// Fill every element of an `i64` slice with `value`.
pub fn fillI64(slice: []i64, value: i64) {
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        slice[i] = value;
    }
}

/// Return a subslice with `prefix` removed, or `null` if `slice` does not start with `prefix` (`slice::strip_prefix`, Rust 1.51).
pub fn stripPrefixBytes(slice: []const u8, prefix: []const u8): ([]const u8)? {
    if (slice.len < prefix.len) return null;
    if (!std.mem.eql(u8, slice[0..prefix.len], prefix)) return null;
    return slice[prefix.len..];
}

/// Return a subslice with `suffix` removed, or `null` if `slice` does not end with `suffix` (`slice::strip_suffix`, Rust 1.51).
pub fn stripSuffixBytes(slice: []const u8, suffix: []const u8): ([]const u8)? {
    if (slice.len < suffix.len) return null;
    const start = slice.len - suffix.len;
    if (!std.mem.eql(u8, slice[start..], suffix)) return null;
    return slice[0..start];
}

/// Reverse a byte slice in place.
pub fn reverseBytes(slice: []u8) {
    if (slice.len <= 1) return;
    let lo: usize = 0;
    let hi: usize = slice.len - 1;
    while (lo < hi) {
        const tmp = slice[lo];
        slice[lo] = slice[hi];
        slice[hi] = tmp;
        lo += 1;
        hi -= 1;
    }
}

/// Rotate `slice` left in-place by `mid` positions (`slice::rotate_left`).
pub fn rotateLeftBytes(slice: []u8, mid: usize) {
    if (slice.len <= 1) return;
    const k = mid % slice.len;
    if (k == 0) return;
    reverseBytes(slice[0..k]);
    reverseBytes(slice[k..]);
    reverseBytes(slice);
}

/// Rotate `slice` right in-place by `k` positions (`slice::rotate_right`).
pub fn rotateRightBytes(slice: []u8, k: usize) {
    if (slice.len <= 1) return;
    const shift = k % slice.len;
    if (shift == 0) return;
    rotateLeftBytes(slice, slice.len - shift);
}

/// Copy a range `src_start..src_end` within `slice` to `dest` handling overlaps (`slice::copy_within`, Rust 1.37).
pub fn copyWithinBytes(slice: []u8, src_start: usize, src_end: usize, dest: usize): bool {
    if (src_start > src_end or src_end > slice.len) return false;
    const count = src_end - src_start;
    if (dest + count > slice.len) return false;
    @memmove(slice[dest .. dest + count], slice[src_start..src_end]);
    return true;
}

/// Swap the contents of two equal-length byte slices (`slice::swap_with_slice`).
pub fn swapWithSliceBytes(a: []u8, b: []u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const tmp = a[i];
        a[i] = b[i];
        b[i] = tmp;
    }
    return true;
}

/// Fixed-size pair produced by `zipSlicesI64` (`core::iter::zip`, Rust 1.59).
pub struct ZipPairI64 {
    pub first: i64,
    pub second: i64,
}

/// Zip two `i64` slices up to `min(a.len, b.len)` (`standback::free::v1_59::zip`).
pub fn zipSlicesI64(allocator: std.mem.Allocator, a: []const i64, b: []const i64): ![]ZipPairI64 {
    const n = if (a.len < b.len) a.len else b.len;
    let out = try unsafe { allocator.alloc(ZipPairI64, n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = .{ .first = a[i], .second = b[i] };
    }
    return out;
}

/// Exact chunks iterator over a byte slice (`slice::chunks_exact`).
pub struct ChunksExactBytes {
    pub data: []const u8,
    pub chunk_size: usize,
    pub pos: usize,

    pub static fn init(data: []const u8, chunk_size: usize): ChunksExactBytes {
        return .{
            .data = data,
            .chunk_size = if (chunk_size == 0) 1 else chunk_size,
            .pos = 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos + _.chunk_size > _.data.len) return null;
        const chunk = _.data[_.pos .. _.pos + _.chunk_size];
        _.pos += _.chunk_size;
        return chunk;
    }

    pub fn remainder(): []const u8 {
        const full_chunks = _.data.len / _.chunk_size;
        return _.data[full_chunks * _.chunk_size ..];
    }
}

/// Sliding windows iterator over a byte slice (`slice::windows`).
pub struct WindowsBytes {
    pub data: []const u8,
    pub window_size: usize,
    pub pos: usize,

    pub static fn init(data: []const u8, window_size: usize): WindowsBytes {
        return .{
            .data = data,
            .window_size = if (window_size == 0) 1 else window_size,
            .pos = 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos + _.window_size > _.data.len) return null;
        const win = _.data[_.pos .. _.pos + _.window_size];
        _.pos += 1;
        return win;
    }
}

/// Split a slice into two halves at `mid` (`slice::split_at_checked`).
pub struct SplitPairBytes {
    pub left: []const u8,
    pub right: []const u8,
}

pub fn splitAtCheckedBytes(slice: []const u8, mid: usize): SplitPairBytes? {
    if (mid > slice.len) return null;
    return .{ .left = slice[0..mid], .right = slice[mid..] };
}
