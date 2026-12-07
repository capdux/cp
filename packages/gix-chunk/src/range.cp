const std = @import("std");

pub type Id = [4]u8;
pub type Offset = u64;
pub const SENTINEL: Id = [0, 0, 0, 0];

pub fn idEquals(a: Id, b: Id): bool {
    return std.mem.eql(u8, &a, &b);
}

pub struct OffsetRange {
    pub start: Offset,
    pub end: Offset,

    pub fn len(): Offset {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn eql(other: OffsetRange): bool {
        return _.start == other.start and _.end == other.end;
    }
}

pub struct UsizeRange {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn eql(other: UsizeRange): bool {
        return _.start == other.start and _.end == other.end;
    }
}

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

pub fn intoUsizeOrPanic(range: OffsetRange): UsizeRange {
    return intoUsize(range) orelse @panic("memory maps can't be created if files are too large");
}
