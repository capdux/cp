// Lazy tensor slicing over raw safetensors buffers.
// Ported 1:1 from Rust `safetensors` 0.8.0 (`src/slice.rs`).

const std = @import("std");
import { Dtype, dtypeBitsize } from "./dtype.cp";

/// Error representing an invalid tensor slicing attempt.
pub const InvalidSlice = error {
    TooManySlices,
    SliceOutOfRange,
    MisalignedSlice,
    InvalidStep,
    OutOfMemory,
};

/// Kind of bound on one end of a narrow slice.
pub enum SliceBoundKind {
    Unbounded,
    Included,
    Excluded,
}

/// Bound on one end of a narrow slice (`Bound<usize>`).
pub struct SliceBound {
    pub kind: SliceBoundKind,
    pub value: usize,

    pub static fn unbounded(): SliceBound {
        return SliceBound { kind: SliceBoundKind.Unbounded, value: 0 };
    }

    pub static fn included(v: usize): SliceBound {
        return SliceBound { kind: SliceBoundKind.Included, value: v };
    }

    pub static fn excluded(v: usize): SliceBound {
        return SliceBound { kind: SliceBoundKind.Excluded, value: v };
    }
}

/// Kind of per-dimension tensor indexer.
pub enum TensorIndexerKind {
    Select,
    Narrow,
}

/// Generic structure used to index a single dimension of a tensor.
pub struct TensorIndexer {
    pub kind: TensorIndexerKind,
    pub select_index: usize,
    pub left: SliceBound,
    pub right: SliceBound,
    pub step: usize,

    /// Select a single index along a dimension (removes that dimension).
    pub static fn select(index: usize): TensorIndexer {
        return TensorIndexer {
            kind: TensorIndexerKind.Select,
            select_index: index,
            left: SliceBound.unbounded(),
            right: SliceBound.unbounded(),
            step: 1,
        };
    }

    /// Slice `start..stop` with step 1.
    pub static fn range(start: usize, stop: usize): TensorIndexer {
        return TensorIndexer {
            kind: TensorIndexerKind.Narrow,
            select_index: 0,
            left: SliceBound.included(start),
            right: SliceBound.excluded(stop),
            step: 1,
        };
    }

    /// Slice `start..=stop` with step 1.
    pub static fn rangeInclusive(start: usize, stop: usize): TensorIndexer {
        return TensorIndexer {
            kind: TensorIndexerKind.Narrow,
            select_index: 0,
            left: SliceBound.included(start),
            right: SliceBound.included(stop),
            step: 1,
        };
    }

    /// Slice `start..` with step 1.
    pub static fn rangeFrom(start: usize): TensorIndexer {
        return TensorIndexer {
            kind: TensorIndexerKind.Narrow,
            select_index: 0,
            left: SliceBound.included(start),
            right: SliceBound.unbounded(),
            step: 1,
        };
    }

    /// Slice `..stop` with step 1.
    pub static fn rangeTo(stop: usize): TensorIndexer {
        return TensorIndexer {
            kind: TensorIndexerKind.Narrow,
            select_index: 0,
            left: SliceBound.unbounded(),
            right: SliceBound.excluded(stop),
            step: 1,
        };
    }

    /// Full slice `..` with step 1.
    pub static fn rangeFull(): TensorIndexer {
        return TensorIndexer {
            kind: TensorIndexerKind.Narrow,
            select_index: 0,
            left: SliceBound.unbounded(),
            right: SliceBound.unbounded(),
            step: 1,
        };
    }

    /// General narrow slice with arbitrary bounds and positive `step >= 1`.
    pub static fn narrow(left: SliceBound, right: SliceBound, step: usize): TensorIndexer {
        return TensorIndexer {
            kind: TensorIndexerKind.Narrow,
            select_index: 0,
            left: left,
            right: right,
            step: if (step == 0) 1 else step,
        };
    }
}

/// Half-open byte range `[start, stop)` into a tensor's raw data buffer.
pub struct ByteRange {
    pub start: usize,
    pub stop: usize,
}

/// Result of computing byte ranges and resulting shape for a slice operation.
pub struct SliceResult {
    allocator: std.mem.Allocator,
    pub ranges: []ByteRange,
    pub newshape: []usize,

    pub fn deinit(*_) {
        if (_.ranges.len > 0) _.allocator.free(_.ranges);
        if (_.newshape.len > 0) _.allocator.free(_.newshape);
        _.ranges = @as([]ByteRange, &.{});
        _.newshape = @as([]usize, &.{});
    }
}

struct BoundsPair {
    start: usize,
    stop: usize,
}

fn narrowBounds(left: SliceBound, right: SliceBound, dim: usize): BoundsPair {
    const start: usize = switch (left.kind) {
        .Unbounded => 0,
        .Included => left.value,
        .Excluded => left.value + 1,
    };
    const stop: usize = switch (right.kind) {
        .Unbounded => dim,
        .Included => right.value + 1,
        .Excluded => right.value,
    };
    return BoundsPair { start: start, stop: stop };
}

fn divCeilUsize(num: usize, den: usize): usize {
    if (num == 0) return 0;
    return ((num - 1) / den) + 1;
}

/// Compute the byte ranges and post-slice shape for a slicing operation
/// without requiring the underlying data buffer.
pub fn sliceByteRanges(
    allocator: std.mem.Allocator,
    dtype: Dtype,
    shape: []const usize,
    slices: []const TensorIndexer,
): SliceResult ! InvalidSlice {
    const n_slice: usize = slices.len;
    const n_shape: usize = shape.len;
    if (n_slice > n_shape) {
        return InvalidSlice.TooManySlices;
    }

    let rev_shape: std.ArrayListUnmanaged(usize) = .empty;
    defer rev_shape.deinit(allocator);

    let indices: std.ArrayListUnmanaged(ByteRange) = .empty;
    errdefer indices.deinit(allocator);

    let span: usize = dtypeBitsize(dtype);
    let idx_rev: usize = n_shape;
    while (idx_rev > 0) {
        idx_rev -= 1;
        const i: usize = idx_rev;
        const dim: usize = shape[i];

        if (i >= slices.len) {
            try rev_shape.append(allocator, dim);
        } else {
            const sl = slices[i];
            let start: usize = 0;
            let stop: usize = 0;
            let step: usize = 1;
            if (sl.kind == TensorIndexerKind.Select) {
                start = sl.select_index;
                stop = sl.select_index + 1;
                step = 1;
            } else {
                const bp = narrowBounds(sl.left, sl.right, dim);
                start = bp.start;
                stop = bp.stop;
                step = sl.step;
                if (step == 0) return InvalidSlice.InvalidStep;
            }

            if (start >= dim || stop > dim || start > stop) {
                return InvalidSlice.SliceOutOfRange;
            }

            if (sl.kind != TensorIndexerKind.Select) {
                try rev_shape.append(allocator, divCeilUsize(stop - start, step));
            }

            if (indices.items.len == 0) {
                if (step == 1 && start == 0 && stop == dim) {
                    // Full range, nothing sliced yet; just grow span.
                } else if (step == 1) {
                    if ((start * span) % 8 != 0 || (stop * span) % 8 != 0) {
                        return InvalidSlice.MisalignedSlice;
                    }
                    const offset: usize = (start * span) / 8;
                    const end_off: usize = (stop * span) / 8;
                    try indices.append(allocator, ByteRange { start: offset, stop: end_off });
                } else {
                    let n: usize = start;
                    while (n < stop) {
                        if ((n * span) % 8 != 0 || ((n + 1) * span) % 8 != 0) {
                            return InvalidSlice.MisalignedSlice;
                        }
                        try indices.append(allocator, ByteRange {
                            start: (n * span) / 8,
                            stop: ((n + 1) * span) / 8,
                        });
                        n += step;
                    }
                }
            } else {
                const count: usize = divCeilUsize(stop - start, step);
                let new_indices: std.ArrayListUnmanaged(ByteRange) = .empty;
                errdefer new_indices.deinit(allocator);
                try new_indices.ensureTotalCapacity(allocator, count * indices.items.len);

                let n: usize = start;
                while (n < stop) {
                    if ((n * span) % 8 != 0) {
                        return InvalidSlice.MisalignedSlice;
                    }
                    const offset: usize = (n * span) / 8;
                    for (j of 0..indices.items.len) {
                        const old = indices.items[j];
                        new_indices.appendAssumeCapacity(ByteRange {
                            start: old.start + offset,
                            stop: old.stop + offset,
                        });
                    }
                    n += step;
                }
                indices.deinit(allocator);
                indices = new_indices;
            }
        }
        span *= dim;
    }

    if (indices.items.len == 0) {
        if (span % 8 != 0) {
            return InvalidSlice.MisalignedSlice;
        }
        try indices.append(allocator, ByteRange { start: 0, stop: span / 8 });
    }

    // Reverse `rev_shape` into final `newshape`.
    let newshape = try allocator.alloc(usize, rev_shape.items.len);
    for (k of 0..rev_shape.items.len) {
        newshape[k] = rev_shape.items[rev_shape.items.len - 1 - k];
    }

    const ranges = try indices.toOwnedSlice(allocator);
    return SliceResult {
        allocator: allocator,
        ranges: ranges,
        newshape: newshape,
    };
}

/// Iterator yielding contiguous byte chunks for a sliced tensor view.
pub struct SliceIterator {
    allocator: std.mem.Allocator,
    data: []const u8,
    ranges: []ByteRange,
    cursor: usize,
    shape: []usize,

    pub static fn new(
        allocator: std.mem.Allocator,
        dtype: Dtype,
        shape: []const usize,
        data: []const u8,
        slices: []const TensorIndexer,
    ): SliceIterator ! InvalidSlice {
        const res = try sliceByteRanges(allocator, dtype, shape, slices);
        return SliceIterator {
            allocator: allocator,
            data: data,
            ranges: res.ranges,
            cursor: 0,
            shape: res.newshape,
        };
    }

    pub fn deinit(*_) {
        if (_.ranges.len > 0) _.allocator.free(_.ranges);
        if (_.shape.len > 0) _.allocator.free(_.shape);
        _.ranges = @as([]ByteRange, &.{});
        _.shape = @as([]usize, &.{});
    }

    /// Return the next contiguous byte chunk of the sliced tensor, or `null` when done.
    pub fn next(*_): ([]const u8)? {
        if (_.cursor >= _.ranges.len) return null;
        const r = _.ranges[_.cursor];
        _.cursor += 1;
        return _.data[r.start..r.stop];
    }

    /// Return the total number of bytes remaining in this iterator.
    pub fn remainingByteLen(): usize {
        let total: usize = 0;
        for (i of _.cursor.._.ranges.len) {
            total += _.ranges[i].stop - _.ranges[i].start;
        }
        return total;
    }

    /// Return the post-slice tensor shape.
    pub fn newshape(): []const usize {
        return _.shape;
    }

    /// Materialize all remaining chunks into a single dense owned byte buffer.
    pub fn collectBytes(*_, allocator: std.mem.Allocator): ![]u8 {
        const total: usize = _.remainingByteLen();
        let out = try allocator.alloc(u8, total);
        let pos: usize = 0;
        while (chunk := _.next()) {
            @memcpy(out[pos..(pos + chunk.len)], chunk);
            pos += chunk.len;
        }
        return out;
    }
}
