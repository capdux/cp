// KaTeX SourceLocation
// Ported from src/SourceLocation.ts
const std = @import("std");

pub struct SourceLocation {
    input: []const u8 = "",
    start: usize = 0,
    end: usize = 0,

    pub static fn init(input: []const u8, start: usize, end: usize): SourceLocation {
        return SourceLocation{
            input: input,
            start: start,
            end: end,
        };
    }

    /// Merging two SourceLocations returns a new SourceLocation from first.start to second.end.
    pub static fn range(first: SourceLocation?, second: SourceLocation?): SourceLocation? {
        if (second == null) {
            return first;
        }
        if (first == null) {
            return second;
        }
        const f = first.?;
        const s = second.?;
        if (f.input.ptr != s.input.ptr) {
            return null;
        }
        return SourceLocation{
            input: f.input,
            start: f.start,
            end: s.end,
        };
    }

    pub fn slice(): []const u8 {
        if (_.start > _.input.len || _.end > _.input.len || _.start > _.end) {
            return "";
        }
        return _.input[_.start.._.end];
    }

    pub fn len(): usize {
        if (_.end >= _.start) return _.end - _.start;
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }
}
