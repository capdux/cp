// Range and ID primitives for git chunk files.
// Ported 1:1 from Rust `gix-chunk` 0.10.2 (`src/lib.rs`).
const std = @import("std");

/// An identifier to describe the kind of chunk, unique within a chunk file, typically in ASCII.
pub type Id = [4]u8;

/// The offset to a chunk as seen relative to the beginning of the file containing it.
pub type Offset = u64;

/// A special value denoting the end of the chunk file table of contents.
pub const SENTINEL: Id = [0, 0, 0, 0];

/// Compare two 4-byte chunk IDs for equality.
pub fn idEquals(a: Id, b: Id): bool {
    return a[0] == b[0] and a[1] == b[1] and a[2] == b[2] and a[3] == b[3];
}

/// A half-open range `[start, end)` of `Offset` (`u64`) values.
pub struct OffsetRange {
    pub start: Offset,
    pub end: Offset,

    pub fn len(): Offset {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn eql(other: OffsetRange): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// A half-open range `[start, end)` of `usize` values.
pub struct UsizeRange {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn eql(other: UsizeRange): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// Turn a `u64` `OffsetRange` into a `UsizeRange` safely, to make chunk ranges useful in memory mapped files.
pub fn intoUsize(range: OffsetRange): UsizeRange? {
    const max_u: u64 = @as(u64, std.math.maxInt(usize));
    if (range.start > max_u or range.end > max_u) {
        return null;
    }
    return UsizeRange {
        start: @as(usize, @intCast(range.start)),
        end: @as(usize, @intCast(range.end)),
    };
}

/// Similar to `intoUsize()`, but panics assuming that the memory map couldn't be created if offsets
/// stored are too high.
///
/// This is only true for correctly formed files, as it's entirely possible to provide out of bounds offsets
/// which are checked for separately - we wouldn't be here if that was the case.
pub fn intoUsizeOrPanic(range: OffsetRange): UsizeRange {
    const res = intoUsize(range);
    if (res == null) {
        @panic("memory maps can't be created if files are too large");
    }
    return res.?;
}
