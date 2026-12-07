// Utility helpers, common prefix/postfix stripping, and Hunk / HunkIter types
// ported from imara-diff (src/util.rs & src/lib.rs).

const std = @import("std");
import { Token, RangeU32 } from "./intern.cp";

/// Count matching tokens at the start of `file1` and `file2`.
pub fn commonPrefix(file1: []const Token, file2: []const Token): u32 {
    const limit = @min(file1.len, file2.len);
    let off: usize = 0;
    while (off < limit) {
        if (file1[off].id != file2[off].id) {
            break;
        }
        off += 1;
    }
    return @intCast(off);
}

/// Count matching tokens at the end of `file1` and `file2`.
pub fn commonPostfix(file1: []const Token, file2: []const Token): u32 {
    const limit = @min(file1.len, file2.len);
    let off: usize = 0;
    while (off < limit) {
        if (file1[file1.len - 1 - off].id != file2[file2.len - 1 - off].id) {
            break;
        }
        off += 1;
    }
    return @intCast(off);
}

/// Result pair for `commonEdges`.
pub struct EdgeLengths {
    pub prefix: u32,
    pub postfix: u32,
}

/// Compute both leading common prefix and trailing common postfix lengths.
pub fn commonEdges(file1: []const Token, file2: []const Token): EdgeLengths {
    const prefix = commonPrefix(file1, file2);
    const p: usize = @as(usize, prefix);
    const postfix = commonPostfix(file1[p..], file2[p..]);
    return EdgeLengths { prefix: prefix, postfix: postfix };
}

/// Result of stripping a common prefix or postfix from two token slices.
pub struct StrippedSlices {
    pub first: []const Token,
    pub second: []const Token,
    pub count: u32,
}

/// Strip matching prefix tokens from both slices and return the trimmed pair + count.
pub fn stripCommonPrefix(file1: []const Token, file2: []const Token): StrippedSlices {
    const off = commonPrefix(file1, file2);
    const n: usize = @as(usize, off);
    return StrippedSlices {
        first: file1[n..],
        second: file2[n..],
        count: off,
    };
}

/// Strip matching postfix tokens from both slices and return the trimmed pair + count.
pub fn stripCommonPostfix(file1: []const Token, file2: []const Token): StrippedSlices {
    const off = commonPostfix(file1, file2);
    const n: usize = @as(usize, off);
    return StrippedSlices {
        first: file1[0..file1.len - n],
        second: file2[0..file2.len - n],
        count: off,
    };
}

/// Fast power-of-two approximate square root used by Myers cost/occurrence limits.
pub fn isqrt(val: usize): u32 {
    if (val == 0) {
        return 1;
    }
    const bits: u32 = @bitSizeOf(usize);
    const lz: u32 = @clz(val);
    const nbits: u5 = @intCast((bits - lz) / 2);
    return @as(u32, 1) << nbits;
}

/// Find the relative offset from `pos` to the next `true` entry in `changes`, or `null`.
pub fn findNextChange(changes: []const bool, pos: u32): u32? {
    let i: usize = @as(usize, pos);
    while (i < changes.len) {
        if (changes[i]) {
            return @intCast(i - @as(usize, pos));
        }
        i += 1;
    }
    return null;
}

/// Advance from `pos` past all contiguous `true` entries and return the exclusive end index.
pub fn findHunkEnd(changes: []const bool, pos: u32): u32 {
    let i: usize = @as(usize, pos);
    while (i < changes.len and changes[i]) {
        i += 1;
    }
    return @intCast(i);
}

/// Retreat from `pos` past all contiguous `true` entries and return the inclusive start index.
pub fn findHunkStart(changes: []const bool, pos: u32): u32 {
    let i: usize = @as(usize, pos);
    while (i > 0 and changes[i - 1]) {
        i -= 1;
    }
    return @intCast(i);
}

/// A single change in a `Diff` representing a range of tokens `before` in the
/// original sequence replaced by `after` in the modified sequence.
pub struct Hunk {
    pub before: RangeU32,
    pub after: RangeU32,

    /// Sentinel hunk equivalent to `None` (`u32::MAX..u32::MAX`).
    pub const NONE: Hunk = Hunk {
        before: RangeU32 { start: std.math.maxInt(u32), end: std.math.maxInt(u32) },
        after: RangeU32 { start: std.math.maxInt(u32), end: std.math.maxInt(u32) },
    };

    pub static fn default(): Hunk {
        return Hunk {
            before: RangeU32.empty(0),
            after: RangeU32.empty(0),
        };
    }

    /// Invert a hunk so it represents the reverse edit.
    pub fn invert(): Hunk {
        return Hunk {
            before: _.after,
            after: _.before,
        };
    }

    /// Returns `true` if tokens are only inserted (no tokens removed).
    pub fn isPureInsertion(): bool {
        return _.before.isEmpty();
    }

    /// Returns `true` if tokens are only removed (no tokens inserted).
    pub fn isPureRemoval(): bool {
        return _.after.isEmpty();
    }

    pub fn eql(other: Hunk): bool {
        return _.before.eql(other.before) and _.after.eql(other.after);
    }

    /// Advance this hunk to the next changed region in `added` while keeping
    /// `before` synchronized with `removed`. Used by the postprocessor.
    pub fn nextHunk(*_, removed: []const bool, added: []const bool): bool {
        const off = findNextChange(added, _.after.end) orelse return false;
        let off_before: u32 = 0;
        while (true) {
            const rem_next = findNextChange(removed, _.before.end);
            let unchanged_tokens: u32 = @as(u32, @intCast(removed.len)) - _.before.end;
            if (rn := rem_next) {
                unchanged_tokens = rn;
            }
            if (off_before + unchanged_tokens > off) {
                _.before.start = _.before.end + (off - off_before);
                _.before.end = _.before.start;
                break;
            }
            off_before += unchanged_tokens;
            _.before.start = _.before.end + unchanged_tokens;
            _.before.end = findHunkEnd(removed, _.before.end + unchanged_tokens);
            if (off_before == off) {
                break;
            }
        }
        _.after.start = _.after.end + off;
        _.after.end = findHunkEnd(added, _.after.start);
        return true;
    }
}

/// Iterator yielding all `Hunk`s in a `Diff` in strictly monotonically
/// increasing order.
pub struct HunkIter {
    removed: []const bool,
    added: []const bool,
    rem_idx: usize,
    add_idx: usize,
    pos_before: u32,
    pos_after: u32,

    pub static fn init(removed: []const bool, added: []const bool): HunkIter {
        return HunkIter {
            removed: removed,
            added: added,
            rem_idx: 0,
            add_idx: 0,
            pos_before: 0,
            pos_after: 0,
        };
    }

    pub fn next(*_): Hunk? {
        while (true) {
            let rem_count: u32 = 0;
            while (_.rem_idx < _.removed.len and _.removed[_.rem_idx]) {
                _.rem_idx += 1;
                rem_count += 1;
            }
            let add_count: u32 = 0;
            while (_.add_idx < _.added.len and _.added[_.add_idx]) {
                _.add_idx += 1;
                add_count += 1;
            }
            if (rem_count != 0 or add_count != 0) {
                const start_before = _.pos_before;
                const start_after = _.pos_after;
                _.pos_before += rem_count;
                _.pos_after += add_count;
                const hunk = Hunk {
                    before: RangeU32.init(start_before, _.pos_before),
                    after: RangeU32.init(start_after, _.pos_after),
                };
                if (_.rem_idx < _.removed.len) {
                    _.rem_idx += 1;
                }
                if (_.add_idx < _.added.len) {
                    _.add_idx += 1;
                }
                _.pos_before += 1;
                _.pos_after += 1;
                return hunk;
            } else if (_.rem_idx >= _.removed.len and _.add_idx >= _.added.len) {
                return null;
            } else {
                if (_.rem_idx < _.removed.len) {
                    _.rem_idx += 1;
                }
                if (_.add_idx < _.added.len) {
                    _.add_idx += 1;
                }
                _.pos_before += 1;
                _.pos_after += 1;
            }
        }
    }
}
