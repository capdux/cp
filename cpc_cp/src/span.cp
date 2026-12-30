// cpc_cp/src/span.cp
// Source byte spans, 1-based line/column mapping, and line-index lookup table.
// Source parity: cpc/src/lib.rs (Span) + cpc/src/diagnostic.rs (offset_to_line_col).

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";

pub const NO_NODE: u32 = 0xFFFFFFFF;

pub struct Span {
    pub start: u32 = 0,
    pub end: u32 = 0,

    pub static fn new(start: u32, end: u32): Span {
        return Span{ start: start, end: end };
    }

    pub static fn fromUsize(start: usize, end: usize): Span {
        return Span{ start: start as u32, end: end as u32 };
    }

    pub static fn empty(): Span {
        return Span{ start: 0, end: 0 };
    }

    pub fn merge(other: Span): Span {
        const s = if (_.start <= other.start) _.start else other.start;
        const e = if (_.end >= other.end) _.end else other.end;
        return Span{ start: s, end: e };
    }

    pub fn len(): u32 {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn slice(source: []const u8): []const u8 {
        const s = _.start as usize;
        const e = _.end as usize;
        if (s >= source.len or e <= s) return &.{};
        const clamped_e = if (e > source.len) source.len else e;
        return source[s..clamped_e];
    }
}

pub struct LineCol {
    pub line: u32 = 1,
    pub col: u32 = 1,
}

/// Precomputed line-start byte offsets for O(log N) byte-offset -> (line, col) conversion.
pub struct LineIndex {
    pub line_starts: ManagedVec<u32>,

    pub static fn build(alloc: std.mem.Allocator, source: []const u8): RaiiColError!LineIndex {
        let starts = ManagedVec<u32>.init(alloc);
        starts.push(0)?;
        let i: usize = 0;
        while (i < source.len) : (i += 1) {
            if (source[i] == '\n') {
                starts.push((i + 1) as u32)?;
            }
        }
        return LineIndex{ line_starts: starts };
    }

    pub fn lineCount(): u32 {
        return _.line_starts.len as u32;
    }

    pub fn lineCol(offset: u32): LineCol {
        const n = _.line_starts.len;
        if (n == 0) {
            return LineCol{ line: 1, col: 1 };
        }
        let lo: usize = 0;
        let hi: usize = n;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.line_starts.items[mid] <= offset) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        const line_start = _.line_starts.items[lo];
        const col = if (offset >= line_start) (offset - line_start + 1) else 1;
        return LineCol{
            line: (lo as u32) + 1,
            col: col,
        };
    }

    /// Extract the raw line slice (without trailing '\r' or '\n') for 1-based line number.
    pub fn lineText(source: []const u8, line_1based: u32): []const u8 {
        if (line_1based == 0) return &.{};
        const idx = (line_1based - 1) as usize;
        if (idx >= _.line_starts.len) return &.{};
        const start = _.line_starts.items[idx] as usize;
        let end: usize = if (idx + 1 < _.line_starts.len) (_.line_starts.items[idx + 1] as usize) else source.len;
        if (end > start and end <= source.len and source[end - 1] == '\n') {
            end -= 1;
        }
        if (end > start and end <= source.len and source[end - 1] == '\r') {
            end -= 1;
        }
        if (start >= source.len or end <= start) return &.{};
        return source[start..end];
    }
}
