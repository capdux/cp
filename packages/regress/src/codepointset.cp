// packages/regress/src/codepointset.cp — Interval, FoldRange, and CodePointSet (mirrors regress::codepointset & regress::unicode::FoldRange)
const std = @import("std");

/// Maximum valid Unicode scalar value (`U+10FFFF`).
pub const MAX_CODEPOINT: u32 = 0x10FFFF;

/// Fixed-capacity Unicode code-point sequence for Emoji string properties (up to 10 code points).
pub struct EmojiSeq {
    pub len: u8,
    pub cps: [10]u32,

    pub fn slice(): []const u32 {
        return _.cps[0..@as(usize, @intCast(_.len))];
    }
}

/// Inclusive range of Unicode code points `[first, last]`.
/// Mirrors `regress::codepointset::Interval`.
pub struct Interval {
    pub first: u32,
    pub last: u32,

    pub static fn new(first: u32, last: u32): Interval {
        return Interval { first: first, last: last };
    }

    pub static fn single(cp: u32): Interval {
        return Interval { first: cp, last: cp };
    }

    pub fn contains(cp: u32): bool {
        return cp >= _.first and cp <= _.last;
    }

    pub fn len(): u32 {
        if (_.last < _.first) return 0;
        return (_.last - _.first) + 1;
    }

    pub fn overlapsOrAdjacent(other: Interval): bool {
        if (_.last < MAX_CODEPOINT and _.last + 1 < other.first) return false;
        if (other.last < MAX_CODEPOINT and other.last + 1 < _.first) return false;
        return true;
    }

    pub fn merge(other: Interval): Interval {
        const lo = if (_.first < other.first) _.first else other.first;
        const hi = if (_.last > other.last) _.last else other.last;
        return Interval { first: lo, last: hi };
    }

    pub fn equals(other: Interval): bool {
        return _.first == other.first and _.last == other.last;
    }
}

/// Compact Unicode case-folding range (mirrors `regress::unicode::FoldRange`).
/// Represents code points `first + k * modulo` (for `0 <= k * modulo < length`)
/// mapping to `cp + delta`.
pub struct FoldRange {
    pub first: u32,
    pub length: u32,
    pub delta: i32,
    pub modulo: u32,

    pub static fn init(first: u32, length: u32, delta: i32, modulo: u32): FoldRange {
        return FoldRange {
            first: first,
            length: length,
            delta: delta,
            modulo: modulo,
        };
    }

    /// End code point (inclusive).
    pub fn last(): u32 {
        if (_.length == 0) return _.first;
        return _.first + _.length - 1;
    }

    /// Returns true if `cp` lies inside `[first, first + length)` and matches `modulo`.
    pub fn matches(cp: u32): bool {
        if (cp < _.first) return false;
        const off = cp - _.first;
        if (off >= _.length) return false;
        if (_.modulo <= 1) return true;
        return (off % _.modulo) == 0;
    }

    /// Apply fold delta to `cp` if it matches this range.
    pub fn apply(cp: u32): u32? {
        if (!_.matches(cp)) return null;
        const signed: i64 = @as(i64, @intCast(cp)) + @as(i64, @intCast(_.delta));
        if (signed < 0 or signed > MAX_CODEPOINT) return null;
        return @intCast(signed);
    }
}

/// Binary search a sorted disjoint slice of `Interval`s for `cp`.
pub fn intervalsContain(intervals: []const Interval, cp: u32): bool {
    let lo: usize = 0;
    let hi: usize = intervals.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const iv = intervals[mid];
        if (cp < iv.first) {
            hi = mid;
        } else if (cp > iv.last) {
            lo = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

/// Binary search a sorted slice of `FoldRange`s and fold `cp` if matched.
pub fn foldWithTable(table: []const FoldRange, cp: u32): u32 {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const fr = table[mid];
        if (cp < fr.first) {
            hi = mid;
        } else if (cp >= fr.first + fr.length) {
            lo = mid + 1;
        } else {
            return fr.apply(cp) orelse cp;
        }
    }
    return cp;
}

/// Mutable sorted set of disjoint Unicode `Interval`s.
/// Mirrors `regress::codepointset::CodePointSet`.
pub struct CodePointSet {
    pub intervals: std.ArrayListUnmanaged(Interval),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): CodePointSet {
        return CodePointSet {
            intervals: std.ArrayListUnmanaged(Interval).empty,
            allocator: allocator,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, src: []const Interval): CodePointSet? {
        let s = CodePointSet.init(allocator);
        if (src.len > 0) {
            s.intervals.appendSlice(allocator, src) catch return null;
        }
        return s;
    }

    pub fn deinit(*_) {
        _.intervals.deinit(_.allocator);
    }

    pub fn clone(): CodePointSet? {
        return CodePointSet.fromSlice(_.allocator, _.intervals.items);
    }

    pub fn isEmpty(): bool {
        return _.intervals.items.len == 0;
    }

    pub fn intervalCount(): usize {
        return _.intervals.items.len;
    }

    pub fn contains(cp: u32): bool {
        return intervalsContain(_.intervals.items, cp);
    }

    pub fn isAsciiOnly(): bool {
        if (_.intervals.items.len == 0) return true;
        return _.intervals.items[_.intervals.items.len - 1].last <= 0x7F;
    }

    /// Add an inclusive interval `[first, last]`, maintaining sorted disjoint invariants.
    pub fn add(*_, iv: Interval): bool {
        if (iv.first > iv.last) return true;
        let merged = iv;

        // Find insertion / overlap window
        let i: usize = 0;
        while (i < _.intervals.items.len) {
            const cur = _.intervals.items[i];
            if (cur.last < MAX_CODEPOINT and cur.last + 1 < merged.first) {
                i += 1;
                continue;
            }
            break;
        }

        let j = i;
        while (j < _.intervals.items.len) {
            const cur = _.intervals.items[j];
            if (merged.last < MAX_CODEPOINT and merged.last + 1 < cur.first) {
                break;
            }
            merged = merged.merge(cur);
            j += 1;
        }

        if (i == j) {
            _.intervals.insert(_.allocator, i, merged) catch return false;
        } else {
            _.intervals.items[i] = merged;
            const removeCount = j - (i + 1);
            if (removeCount > 0) {
                const tailStart = j;
                const tailLen = _.intervals.items.len - tailStart;
                if (tailLen > 0) {
                    std.mem.copyForwards(Interval, _.intervals.items[i + 1..i + 1 + tailLen], _.intervals.items[tailStart..]);
                }
                _.intervals.items.len -= removeCount;
            }
        }
        return true;
    }

    /// Add a single code point.
    pub fn addOne(*_, cp: u32): bool {
        return _.add(Interval.single(cp));
    }

    /// Add all intervals from a slice.
    pub fn addSlice(*_, slice: []const Interval): bool {
        let i: usize = 0;
        while (i < slice.len) {
            if (!_.add(slice[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Union with another `CodePointSet`.
    pub fn addSet(*_, other: *const CodePointSet): bool {
        return _.addSlice(other.intervals.items);
    }

    /// Invert this set across `[0, MAX_CODEPOINT]`.
    pub fn invert(*_): bool {
        let next = std.ArrayListUnmanaged(Interval).empty;
        let cursor: u32 = 0;
        let i: usize = 0;
        while (i < _.intervals.items.len) {
            const iv = _.intervals.items[i];
            if (cursor < iv.first) {
                next.append(_.allocator, Interval.new(cursor, iv.first - 1)) catch {
                    next.deinit(_.allocator);
                    return false;
                };
            }
            if (iv.last == MAX_CODEPOINT) {
                cursor = MAX_CODEPOINT + 1;
                break;
            }
            cursor = iv.last + 1;
            i += 1;
        }
        if (cursor <= MAX_CODEPOINT) {
            next.append(_.allocator, Interval.new(cursor, MAX_CODEPOINT)) catch {
                next.deinit(_.allocator);
                return false;
            };
        }
        _.intervals.deinit(_.allocator);
        _.intervals = next;
        return true;
    }

    /// Clear all intervals.
    pub fn clear(*_) {
        _.intervals.clearRetainingCapacity();
    }
}
