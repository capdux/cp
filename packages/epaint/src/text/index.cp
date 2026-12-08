// packages/epaint/src/text/index.cp — Strongly-typed ByteIndex, CharIndex, ByteRange, CharRange (epaint::text::index)
const std = @import("std");
import { countChars } from "./unicode.cp";

/// A byte offset into a UTF-8 string.
pub struct ByteIndex {
    value: usize = 0,

    pub const ZERO: ByteIndex = ByteIndex{ value: 0 };

    pub static fn new(index: usize): ByteIndex {
        return ByteIndex{ value: index };
    }

    pub fn toUsize(): usize {
        return _.value;
    }

    pub fn saturatingAdd(rhs: usize): ByteIndex {
        return ByteIndex{ value: _.value +| rhs };
    }

    pub fn saturatingSub(rhs: usize): ByteIndex {
        return ByteIndex{ value: _.value -| rhs };
    }

    pub fn addUsize(rhs: usize): ByteIndex {
        return ByteIndex{ value: _.value + rhs };
    }

    pub fn add(rhs: ByteIndex): ByteIndex {
        return ByteIndex{ value: _.value + rhs.value };
    }

    pub fn subUsize(rhs: usize): ByteIndex {
        return ByteIndex{ value: _.value - rhs };
    }

    pub fn sub(rhs: ByteIndex): ByteIndex {
        return ByteIndex{ value: _.value - rhs.value };
    }

    pub fn addAssignUsize(*_, rhs: usize) {
        _.value += rhs;
    }

    pub fn addAssign(*_, rhs: ByteIndex) {
        _.value += rhs.value;
    }

    pub fn subAssignUsize(*_, rhs: usize) {
        _.value -= rhs;
    }

    pub fn eq(other: ByteIndex): bool {
        return _.value == other.value;
    }

    pub fn cmp(other: ByteIndex): std.math.Order {
        return std.math.order(_.value, other.value);
    }
}

/// A character (Unicode scalar) offset into a string.
pub struct CharIndex {
    value: usize = 0,

    pub const ZERO: CharIndex = CharIndex{ value: 0 };

    pub static fn new(index: usize): CharIndex {
        return CharIndex{ value: index };
    }

    pub fn toUsize(): usize {
        return _.value;
    }

    pub fn saturatingAdd(rhs: usize): CharIndex {
        return CharIndex{ value: _.value +| rhs };
    }

    pub fn saturatingSub(rhs: usize): CharIndex {
        return CharIndex{ value: _.value -| rhs };
    }

    pub fn addUsize(rhs: usize): CharIndex {
        return CharIndex{ value: _.value + rhs };
    }

    pub fn add(rhs: CharIndex): CharIndex {
        return CharIndex{ value: _.value + rhs.value };
    }

    pub fn subUsize(rhs: usize): CharIndex {
        return CharIndex{ value: _.value - rhs };
    }

    pub fn sub(rhs: CharIndex): CharIndex {
        return CharIndex{ value: _.value - rhs.value };
    }

    pub fn addAssignUsize(*_, rhs: usize) {
        _.value += rhs;
    }

    pub fn addAssign(*_, rhs: CharIndex) {
        _.value += rhs.value;
    }

    pub fn subAssignUsize(*_, rhs: usize) {
        _.value -= rhs;
    }

    pub fn eq(other: CharIndex): bool {
        return _.value == other.value;
    }

    pub fn cmp(other: CharIndex): std.math.Order {
        return std.math.order(_.value, other.value);
    }
}

/// A half-open byte range `[start, end)` into a UTF-8 string.
pub struct ByteRange {
    start: ByteIndex = ByteIndex.ZERO,
    end: ByteIndex = ByteIndex.ZERO,

    pub static fn new(start: usize, end: usize): ByteRange {
        return ByteRange{
            start: ByteIndex.new(start),
            end: ByteIndex.new(end),
        };
    }

    pub static fn full(text: []const u8): ByteRange {
        return ByteRange{
            start: ByteIndex.ZERO,
            end: ByteIndex.new(text.len),
        };
    }

    pub fn len(): usize {
        if (_.end.value <= _.start.value) return 0;
        return _.end.value - _.start.value;
    }

    pub fn isEmpty(): bool {
        return _.start.value >= _.end.value;
    }

    pub fn slice(text: []const u8): []const u8 {
        const s = @min(_.start.value, text.len);
        const e = @min(_.end.value, text.len);
        if (s >= e) return "";
        return text[s..e];
    }

    pub fn eq(other: ByteRange): bool {
        return _.start.eq(other.start) && _.end.eq(other.end);
    }
}

/// A half-open character range `[start, end)` into a string.
pub struct CharRange {
    start: CharIndex = CharIndex.ZERO,
    end: CharIndex = CharIndex.ZERO,

    pub static fn new(start: usize, end: usize): CharRange {
        return CharRange{
            start: CharIndex.new(start),
            end: CharIndex.new(end),
        };
    }

    pub static fn full(text: []const u8): CharRange {
        return CharRange{
            start: CharIndex.ZERO,
            end: CharIndex.new(countChars(text)),
        };
    }

    pub fn len(): usize {
        if (_.end.value <= _.start.value) return 0;
        return _.end.value - _.start.value;
    }

    pub fn isEmpty(): bool {
        return _.start.value >= _.end.value;
    }

    pub fn eq(other: CharRange): bool {
        return _.start.eq(other.start) && _.end.eq(other.end);
    }
}
