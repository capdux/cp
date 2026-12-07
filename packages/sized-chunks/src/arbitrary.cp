// packages/sized-chunks/src/arbitrary.cp
// Structured fuzzing / arbitrary generation helpers for `Chunk`, `RingBuffer`, `SparseChunk`, and `InlineArray`.
// Ported 1:1 from `sized-chunks/src/arbitrary.rs`.
const std = @import("std");
import { DEFAULT_CAPACITY, MAX_CAPACITY, SizedChunksError } from "./common.cp";
import { Chunk } from "./sized_chunk.cp";
import { RingBuffer } from "./ring_buffer.cp";
import { SparseChunk } from "./sparse_chunk.cp";
import { InlineArray } from "./inline_array.cp";

/// Error set for arbitrary generation from an unstructured byte stream.
pub error ArbitraryError {
    /// Not enough bytes remaining in the unstructured input buffer.
    NotEnoughData,
    /// Invalid or empty capacity requested.
    InvalidChoice,
}

/// Byte-stream source for structured fuzzing / property-based testing.
/// Mirrors `arbitrary::Unstructured<'a>`.
pub struct Unstructured {
    pub data: []const u8,
    pub pos: usize,

    /// Construct a new `Unstructured` reader over `data`.
    pub static fn new(data: []const u8): Unstructured {
        return Unstructured {
            data: data,
            pos: 0,
        };
    }

    /// Return the number of unconsumed bytes remaining.
    pub fn len(): usize {
        return _.data.len - _.pos;
    }

    /// Return true if no bytes remain.
    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    /// Consume a single byte, or return `NotEnoughData`.
    pub fn nextU8(*_): !u8 {
        if (_.pos >= _.data.len) {
            return ArbitraryError.NotEnoughData;
        }
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    /// Consume a little-endian `u32`, or return `NotEnoughData`.
    pub fn nextU32(*_): !u32 {
        if (_.pos + 4 > _.data.len) {
            return ArbitraryError.NotEnoughData;
        }
        const v: u32 = @as(u32, _.data[_.pos])
            | (@as(u32, _.data[_.pos + 1]) << 8)
            | (@as(u32, _.data[_.pos + 2]) << 16)
            | (@as(u32, _.data[_.pos + 3]) << 24);
        _.pos += 4;
        return v;
    }

    /// Consume a little-endian `i32`, or return `NotEnoughData`.
    pub fn nextI32(*_): !i32 {
        const raw = try _.nextU32();
        return @bitCast(raw);
    }

    /// Consume a little-endian `u64`, or return `NotEnoughData`.
    pub fn nextU64(*_): !u64 {
        const lo = @as(u64, try _.nextU32());
        const hi = @as(u64, try _.nextU32());
        return lo | (hi << 32);
    }

    /// Consume a boolean (LSB of the next byte).
    pub fn nextBool(*_): !bool {
        const b = try _.nextU8();
        return (b & 1) != 0;
    }

    /// Generate an integer uniformly in `[min_val, max_val]` inclusive.
    pub fn intInRange(*_, min_val: usize, max_val: usize): !usize {
        if (min_val > max_val) {
            return ArbitraryError.InvalidChoice;
        }
        const span = max_val - min_val;
        if (span == 0) {
            return min_val;
        }
        const raw = try _.nextU8();
        return min_val + (@as(usize, @intCast(raw)) % (span + 1));
    }

    /// Estimate the number of elements of byte size `elem_size` that can be generated,
    /// capped by `max_len`.
    pub fn arbitraryLen(*_, elem_size: usize, max_len: usize): !usize {
        if (_.isEmpty()) return 0;
        const cap_limit: usize = if (elem_size == 0) max_len else @min(max_len, _.len() / elem_size);
        if (cap_limit == 0) return 0;
        return _.intInRange(0, cap_limit);
    }
}

/// Generate an arbitrary `Chunk<A>` with capacity `cap` using `gen_elem(u)` to produce each element.
/// Mirrors `impl<A: Arbitrary, const N: usize> Arbitrary for Chunk<A, N>`.
pub fn arbitraryChunk<A>(
    u: *Unstructured,
    cap: usize,
    gen_elem: fn(*Unstructured): !A,
): !Chunk<A> {
    let chunk = try Chunk<A>.withCapacity(cap);
    const count = try u.arbitraryLen(@sizeOf(A), cap);
    let i: usize = 0;
    while (i < count) {
        const val = try gen_elem(u);
        try chunk.pushBack(val);
        i += 1;
    }
    return chunk;
}

/// Generate an arbitrary `RingBuffer<A>` with capacity `cap` using `gen_elem(u)` to produce each element.
/// Mirrors `impl<A: Arbitrary, const N: usize> Arbitrary for RingBuffer<A, N>`.
pub fn arbitraryRingBuffer<A>(
    u: *Unstructured,
    cap: usize,
    gen_elem: fn(*Unstructured): !A,
): !RingBuffer<A> {
    let rb = try RingBuffer<A>.withCapacity(cap);
    const count = try u.arbitraryLen(@sizeOf(A), cap);
    let i: usize = 0;
    while (i < count) {
        const val = try gen_elem(u);
        const push_front = u.nextBool() catch false;
        if (push_front) {
            try rb.pushFront(val);
        } else {
            try rb.pushBack(val);
        }
        i += 1;
    }
    return rb;
}

/// Generate an arbitrary `SparseChunk<A>` with capacity `cap` using `gen_elem(u)` to produce values
/// at arbitrary indices in `[0, cap)`.
/// Mirrors `impl<A: Arbitrary, const N: usize> Arbitrary for SparseChunk<A, N>`.
pub fn arbitrarySparseChunk<A>(
    u: *Unstructured,
    cap: usize,
    gen_elem: fn(*Unstructured): !A,
): !SparseChunk<A> {
    let sc = try SparseChunk<A>.withCapacity(cap);
    const count = try u.arbitraryLen(@sizeOf(A) + 1, cap);
    let i: usize = 0;
    while (i < count) {
        const idx = try u.intInRange(0, cap - 1);
        const val = try gen_elem(u);
        * = try sc.insert(idx, val);
        i += 1;
    }
    return sc;
}

/// Generate an arbitrary `InlineArray<A, T>` using `gen_elem(u)` to produce elements up to `hostCapacity()`.
/// Mirrors `impl<A: Arbitrary, T> Arbitrary for InlineArray<A, T>`.
pub fn arbitraryInlineArray<A, T>(
    u: *Unstructured,
    gen_elem: fn(*Unstructured): !A,
): !InlineArray<A, T> {
    let arr = try InlineArray<A, T>.new();
    const cap = arr.capacity();
    if (cap == 0) return arr;
    const count = try u.arbitraryLen(@sizeOf(A), cap);
    let i: usize = 0;
    while (i < count) {
        const val = try gen_elem(u);
        try arr.push(val);
        i += 1;
    }
    return arr;
}
