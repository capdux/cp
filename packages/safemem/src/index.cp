// Source: crates.io/safemem@0.3.3 (https://github.com/abonander/safemem, MIT/Apache-2.0) | Upstream LOC: 99 -> CP LOC: 80 (80.8%)
// Safe wrappers for memory-accessing functions like `std::ptr::copy()`.

const std = @import("std");

/// Panics if `idx >= slice_len` (upstream `idx_check!`).
pub fn idxCheck(slice_len: usize, idx: usize) {
    if (idx >= slice_len) {
        std.debug.panic("index ({d}) out of bounds. Length: {d}", .{ idx, slice_len });
    }
}

/// Panics if `start + count` overflows or exceeds `slice_len` (upstream `len_check!`).
pub fn lenCheck(slice_len: usize, start: usize, count: usize) {
    const end = std.math.add(usize, start, count) catch {
        std.debug.panic("Overflow evaluating start ({d}) + len ({d})", .{ start, count });
    };
    if (end > slice_len) {
        std.debug.panic("Length {d} starting at {d} is out of bounds (slice len {d}).", .{ count, start, slice_len });
    }
}

fn copySliceOverlap<T>(slice: []T, src_idx: usize, dest_idx: usize, count: usize) {
    if (count == 0 or src_idx == dest_idx) return;
    let mut_slice = slice;
    const src = mut_slice[src_idx .. src_idx + count];
    let dst = mut_slice[dest_idx .. dest_idx + count];
    if (dest_idx < src_idx) {
        std.mem.copyForwards(T, dst, src);
    } else {
        std.mem.copyBackwards(T, dst, src);
    }
}

/// Copy `count` elements from `src_idx` to `dest_idx` within `slice` (ranges may overlap).
pub fn copyOver<T>(slice: []T, src_idx: usize, dest_idx: usize, count: usize) {
    if (slice.len == 0) return;
    idxCheck(slice.len, src_idx);
    idxCheck(slice.len, dest_idx);
    lenCheck(slice.len, src_idx, count);
    lenCheck(slice.len, dest_idx, count);
    copySliceOverlap(T, slice, src_idx, dest_idx, count);
}

/// Non-panicking checked variant of `copyOver`.
pub fn tryCopyOver<T>(slice: []T, src_idx: usize, dest_idx: usize, count: usize): !void {
    if (slice.len == 0) return;
    if (src_idx >= slice.len or dest_idx >= slice.len) {
        return error.IndexOutOfBounds;
    }
    const src_end = std.math.add(usize, src_idx, count) catch return error.Overflow;
    const dst_end = std.math.add(usize, dest_idx, count) catch return error.Overflow;
    if (src_end > slice.len or dst_end > slice.len) {
        return error.LengthOutOfBounds;
    }
    copySliceOverlap(T, slice, src_idx, dest_idx, count);
}

/// Safe wrapper for `std::ptr::write_bytes()` / `memset()`.
pub fn writeBytes(slice: []u8, byte: u8) {
    if (slice.len == 0) return;
    let mut_slice = slice;
    @memset(mut_slice, byte);
}

/// Prepend `elems` to `vec`, resizing if necessary.
pub fn prepend<T>(alloc: std.mem.Allocator, elems: []const T, vec: *std.ArrayList(T)): !void {
    const elems_len = elems.len;
    if (elems_len == 0) return;
    const old_len = vec.items.len;
    if (old_len == 0) {
        try vec.appendSlice(alloc, elems);
        return;
    }
    const new_len = std.math.add(usize, old_len, elems_len) catch return error.Overflow;
    try vec.ensureTotalCapacity(alloc, new_len);
    vec.items.len = new_len;
    std.mem.copyBackwards(T, vec.items[elems_len..new_len], vec.items[0..old_len]);
    @memcpy(vec.items[0..elems_len], elems);
}
