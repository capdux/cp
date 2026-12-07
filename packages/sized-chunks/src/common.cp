// packages/sized-chunks/src/common.cp
// Common constants, error types, ordering, and range bounds for sized-chunks 0.7.0.
const std = @import("std");

/// Default fixed capacity for `Chunk`, `RingBuffer`, and `SparseChunk` (mirrors typenum `U64`).
pub const DEFAULT_CAPACITY: usize = 64;

/// Maximum supported inline fixed capacity (mirrors typenum `U128`).
pub const MAX_CAPACITY: usize = 128;

/// Error set for fallible operations on sized-chunks data structures.
pub error SizedChunksError {
    /// Attempted to push or insert into a chunk/buffer that is already at capacity.
    CapacityExceeded,
    /// Attempted to access, remove, or split at an out-of-bounds index.
    IndexOutOfBounds,
    /// Requested capacity is zero or exceeds `MAX_CAPACITY`.
    InvalidCapacity,
    /// Supplied range bounds are invalid (`start > end` or `end > len`).
    InvalidRange,
    /// Source chunk does not contain enough elements for a drain/take operation.
    InsufficientElements,
    /// Host type `T` for `InlineArray` is smaller than `usize` or cannot align elements.
    InvalidInlineLayout,
}

/// Iterator size hint mirroring Rust `(usize, Option<usize>)`.
pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,

    /// Create an exact size hint where `lower == upper == n`.
    pub static fn exact(n: usize): SizeHint {
        return SizeHint {
            lower: n,
            upper: n,
        };
    }

    /// Equality comparison.
    pub fn eql(other: SizeHint): bool {
        if (_.lower != other.lower) return false;
        if (up1 := _.upper) {
            if (up2 := other.upper) {
                return up1 == up2;
            }
            return false;
        }
        return other.upper == null;
    }
}

/// Three-way comparison ordering mirroring Rust `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,

    /// Reverse the ordering (`Less <-> Greater`, `Equal -> Equal`).
    pub fn reverse(): Ordering {
        switch (_) {
            .Less => return Ordering.Greater,
            .Equal => return Ordering.Equal,
            .Greater => return Ordering.Less,
        }
    }
}

/// Range bounds for slicing operations on `RingBuffer` and `Chunk`.
/// Represents the half-open interval `[start, end)` when normalized against a length.
pub struct RangeBounds {
    pub start: usize?,
    pub end: usize?,
    pub inclusive_end: bool,

    /// Full range `..`.
    pub static fn full(): RangeBounds {
        return RangeBounds {
            start: null,
            end: null,
            inclusive_end: false,
        };
    }

    /// Half-open range `start..end`.
    pub static fn fromTo(start: usize, end: usize): RangeBounds {
        return RangeBounds {
            start: start,
            end: end,
            inclusive_end: false,
        };
    }

    /// Closed range `start..=end`.
    pub static fn inclusive(start: usize, end: usize): RangeBounds {
        return RangeBounds {
            start: start,
            end: end,
            inclusive_end: true,
        };
    }

    /// Open-ended range `start..`.
    pub static fn from(start: usize): RangeBounds {
        return RangeBounds {
            start: start,
            end: null,
            inclusive_end: false,
        };
    }

    /// Prefix range `..end`.
    pub static fn to(end: usize): RangeBounds {
        return RangeBounds {
            start: null,
            end: end,
            inclusive_end: false,
        };
    }

    /// Resolve these bounds into a concrete `[start, end)` pair against `total_len`.
    pub fn resolve(total_len: usize): !ResolvedRange {
        const s = _.start ?? 0;
        let e: usize = total_len;
        if (raw_e := _.end) {
            if (_.inclusive_end) {
                if (raw_e == std.math.maxInt(usize)) {
                    return SizedChunksError.InvalidRange;
                }
                e = raw_e + 1;
            } else {
                e = raw_e;
            }
        }
        if (s > e || e > total_len) {
            return SizedChunksError.InvalidRange;
        }
        return ResolvedRange { start: s, end: e };
    }
}

/// Concrete validated `[start, end)` range.
pub struct ResolvedRange {
    pub start: usize,
    pub end: usize,

    /// Length of the range (`end - start`).
    pub fn len(): usize {
        return _.end - _.start;
    }
}

/// Compute the element capacity of an `InlineArray<A, T>` given host/header/element sizes and alignments.
/// Mirrors `inline_array::capacity` in Rust `sized-chunks`.
pub fn inlineArrayCapacity(
    host_size: usize,
    header_size: usize,
    element_size: usize,
    element_align: usize,
    container_align: usize,
): usize {
    if (element_size == 0) {
        return std.math.maxInt(usize);
    }
    if (element_align <= container_align && host_size > header_size) {
        return (host_size - header_size) / element_size;
    }
    return 0;
}
