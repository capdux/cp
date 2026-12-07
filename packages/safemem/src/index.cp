// Source: crates.io/safemem@0.3.3 (https://github.com/abonander/safemem, MIT/Apache-2.0) | Upstream LOC: 99 -> CP LOC: 131 (132.3%)
//
// Safe wrappers for memory-accessing functions like `std::ptr::copy()`.
//
// Ported 1:1 from Rust `safemem` 0.3.3 to pure CP.

const std = @import("std");

/// Checked index validation helper corresponding to upstream `idx_check!` macro.
///
/// Panics if `idx >= slice_len`.
pub fn idxCheck(slice_len: usize, idx: usize) {
    if (idx >= slice_len) {
        std.debug.panic("index ({d}) out of bounds. Length: {d}", .{ idx, slice_len });
    }
}

/// Checked range length validation helper corresponding to upstream `len_check!` macro.
///
/// Panics if `start + count` overflows or exceeds `slice_len`.
pub fn lenCheck(slice_len: usize, start: usize, count: usize) {
    const end = std.math.add(usize, start, count) catch {
        std.debug.panic("Overflow evaluating start ({d}) + len ({d})", .{ start, count });
    };
    if (end > slice_len) {
        std.debug.panic(
            "Length {d} starting at {d} is out of bounds (slice len {d}).",
            .{ count, start, slice_len },
        );
    }
}

/// Copy `count` elements from `src_idx` to `dest_idx` within `slice`. Ranges may overlap.
///
/// Safe wrapper for `memmove()` / `std::ptr::copy()`.
///
/// ### Panics
/// * If either `src_idx` or `dest_idx` are out of bounds, or if either of these plus `count`
///   is out of bounds.
/// * If `src_idx + count` or `dest_idx + count` overflows.
pub fn copyOver<T>(slice: []T, src_idx: usize, dest_idx: usize, count: usize) {
    if (slice.len == 0) {
        return;
    }

    idxCheck(slice.len, src_idx);
    idxCheck(slice.len, dest_idx);
    lenCheck(slice.len, src_idx, count);
    lenCheck(slice.len, dest_idx, count);

    if (count == 0 or src_idx == dest_idx) {
        return;
    }

    let mut_slice = slice;
    const src = mut_slice[src_idx .. src_idx + count];
    let dst = mut_slice[dest_idx .. dest_idx + count];
    if (dest_idx < src_idx) {
        std.mem.copyForwards(T, dst, src);
    } else {
        std.mem.copyBackwards(T, dst, src);
    }
}

/// Non-panicking checked variant of `copyOver`.
///
/// Returns `error.IndexOutOfBounds`, `error.Overflow`, or `error.LengthOutOfBounds`
/// instead of panicking on invalid indices or ranges.
pub fn tryCopyOver<T>(slice: []T, src_idx: usize, dest_idx: usize, count: usize): !void {
    if (slice.len == 0) {
        return;
    }
    if (src_idx >= slice.len or dest_idx >= slice.len) {
        return error.IndexOutOfBounds;
    }
    const src_end = std.math.add(usize, src_idx, count) catch return error.Overflow;
    const dst_end = std.math.add(usize, dest_idx, count) catch return error.Overflow;
    if (src_end > slice.len or dst_end > slice.len) {
        return error.LengthOutOfBounds;
    }
    if (count == 0 or src_idx == dest_idx) {
        return;
    }

    let mut_slice = slice;
    const src = mut_slice[src_idx .. src_idx + count];
    let dst = mut_slice[dest_idx .. dest_idx + count];
    if (dest_idx < src_idx) {
        std.mem.copyForwards(T, dst, src);
    } else {
        std.mem.copyBackwards(T, dst, src);
    }
}

/// Safe wrapper for `std::ptr::write_bytes()` / `memset()`.
///
/// Sets every byte in `slice` to `byte`.
pub fn writeBytes(slice: []u8, byte: u8) {
    if (slice.len == 0) {
        return;
    }
    let mut_slice = slice;
    @memset(mut_slice, byte);
}

/// Prepend `elems` to `vec`, resizing if necessary.
///
/// ### Panics / Errors
/// Returns an error if `vec.items.len + elems.len` overflows or allocation fails.
pub fn prepend<T>(alloc: std.mem.Allocator, elems: []const T, vec: *std.ArrayList(T)): !void {
    const elems_len = elems.len;
    if (elems_len == 0) {
        return;
    }

    const old_len = vec.items.len;
    if (old_len == 0) {
        // Prepend == append when vector is empty.
        try vec.appendSlice(alloc, elems);
        return;
    }

    const new_len = std.math.add(usize, old_len, elems_len) catch return error.Overflow;
    try vec.ensureTotalCapacity(alloc, new_len);
    vec.items.len = new_len;

    // Move the old elements down to the end (ranges may overlap, so copy backwards).
    std.mem.copyBackwards(T, vec.items[elems_len..new_len], vec.items[0..old_len]);
    // Copy the input elements to the start (non-overlapping).
    @memcpy(vec.items[0..elems_len], elems);
}
