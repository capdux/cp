// Entity index types and range utilities for `regalloc2`.
// Ported from `crates.io/regalloc2@0.15.4/src/index.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Sentinel raw index value representing an invalid index.
pub const INVALID_INDEX_U32: u32 = 0xffff_ffff;

/// Instruction index into a `Function`.
pub struct Inst {
    pub raw: u32 = INVALID_INDEX_U32;

    pub static fn new(i: usize): Inst {
        return Inst { raw: @intCast(i) };
    }

    pub static fn fromRaw(raw: u32): Inst {
        return Inst { raw: raw };
    }

    pub static fn invalid(): Inst {
        return Inst { raw: INVALID_INDEX_U32 };
    }

    pub fn index(): usize {
        std.debug.assert(_.isValid());
        return @as(usize, _.raw);
    }

    pub fn isInvalid(): bool {
        return _.raw == INVALID_INDEX_U32;
    }

    pub fn isValid(): bool {
        return _.raw != INVALID_INDEX_U32;
    }

    pub fn next(): Inst {
        std.debug.assert(_.isValid());
        return Inst { raw: _.raw + 1 };
    }

    pub fn prev(): Inst {
        std.debug.assert(_.isValid());
        return Inst { raw: _.raw - 1 };
    }

    pub fn rawU32(): u32 {
        return _.raw;
    }

    pub fn eql(other: Inst): bool {
        return _.raw == other.raw;
    }

    pub fn lt(other: Inst): bool {
        return _.raw < other.raw;
    }

    pub fn le(other: Inst): bool {
        return _.raw <= other.raw;
    }

    pub fn gt(other: Inst): bool {
        return _.raw > other.raw;
    }

    pub fn ge(other: Inst): bool {
        return _.raw >= other.raw;
    }

    pub fn order(other: Inst): std.math.Order {
        return std.math.order(_.raw, other.raw);
    }
}

/// Basic block index into a `Function`.
pub struct Block {
    pub raw: u32 = INVALID_INDEX_U32;

    pub static fn new(i: usize): Block {
        return Block { raw: @intCast(i) };
    }

    pub static fn fromRaw(raw: u32): Block {
        return Block { raw: raw };
    }

    pub static fn invalid(): Block {
        return Block { raw: INVALID_INDEX_U32 };
    }

    pub fn index(): usize {
        std.debug.assert(_.isValid());
        return @as(usize, _.raw);
    }

    pub fn isInvalid(): bool {
        return _.raw == INVALID_INDEX_U32;
    }

    pub fn isValid(): bool {
        return _.raw != INVALID_INDEX_U32;
    }

    pub fn next(): Block {
        std.debug.assert(_.isValid());
        return Block { raw: _.raw + 1 };
    }

    pub fn prev(): Block {
        std.debug.assert(_.isValid());
        return Block { raw: _.raw - 1 };
    }

    pub fn rawU32(): u32 {
        return _.raw;
    }

    pub fn eql(other: Block): bool {
        return _.raw == other.raw;
    }

    pub fn lt(other: Block): bool {
        return _.raw < other.raw;
    }

    pub fn le(other: Block): bool {
        return _.raw <= other.raw;
    }

    pub fn order(other: Block): std.math.Order {
        return std.math.order(_.raw, other.raw);
    }
}

/// Half-open range of instruction indices `[start, end)`.
pub struct InstRange {
    pub start: Inst = Inst.invalid();
    pub end: Inst = Inst.invalid();

    pub static fn new(start: Inst, end: Inst): InstRange {
        std.debug.assert(start.raw <= end.raw);
        return InstRange { start: start, end: end };
    }

    pub static fn empty(): InstRange {
        return InstRange { start: Inst.new(0), end: Inst.new(0) };
    }

    pub fn first(): Inst {
        std.debug.assert(_.len() > 0);
        return _.start;
    }

    pub fn last(): Inst {
        std.debug.assert(_.len() > 0);
        return _.end.prev();
    }

    pub fn rest(): InstRange {
        std.debug.assert(_.len() > 0);
        return InstRange.new(_.start.next(), _.end);
    }

    pub fn len(): usize {
        return @as(usize, _.end.raw) - @as(usize, _.start.raw);
    }

    pub fn isEmpty(): bool {
        return _.start.raw == _.end.raw;
    }

    pub fn contains(inst: Inst): bool {
        return inst.raw >= _.start.raw and inst.raw < _.end.raw;
    }

    pub fn iter(): InstRangeIter {
        return InstRangeIter { cur: _.start.raw, end: _.end.raw };
    }

    pub fn revIter(): InstRangeRevIter {
        return InstRangeRevIter { start: _.start.raw, cur: _.end.raw };
    }
}

/// Forward iterator over an `InstRange`.
pub struct InstRangeIter {
    pub cur: u32 = 0;
    pub end: u32 = 0;

    pub fn next(*_): Inst? {
        if (_.cur >= _.end) {
            return null;
        }
        const out = Inst.fromRaw(_.cur);
        _.cur += 1;
        return out;
    }
}

/// Reverse iterator over an `InstRange`.
pub struct InstRangeRevIter {
    pub start: u32 = 0;
    pub cur: u32 = 0;

    pub fn next(*_): Inst? {
        if (_.cur <= _.start) {
            return null;
        }
        _.cur -= 1;
        return Inst.fromRaw(_.cur);
    }
}

/// Generic typed index wrapper factory for Ion and allocator internal tables.
pub fn TypedIndex(comptime Tag: type): type {
    return struct {
        pub const Self = @This();
        pub const _tag = Tag;
        pub raw: u32 = INVALID_INDEX_U32;

        pub static fn new(i: usize): Self {
            return Self { raw: @intCast(i) };
        }

        pub static fn fromRaw(raw: u32): Self {
            return Self { raw: raw };
        }

        pub static fn invalid(): Self {
            return Self { raw: INVALID_INDEX_U32 };
        }

        pub fn index(): usize {
            std.debug.assert(_.isValid());
            return @as(usize, _.raw);
        }

        pub fn isInvalid(): bool {
            return _.raw == INVALID_INDEX_U32;
        }

        pub fn isValid(): bool {
            return _.raw != INVALID_INDEX_U32;
        }

        pub fn next(): Self {
            std.debug.assert(_.isValid());
            return Self { raw: _.raw + 1 };
        }

        pub fn prev(): Self {
            std.debug.assert(_.isValid());
            return Self { raw: _.raw - 1 };
        }

        pub fn rawU32(): u32 {
            return _.raw;
        }

        pub fn eql(other: Self): bool {
            return _.raw == other.raw;
        }

        pub fn lt(other: Self): bool {
            return _.raw < other.raw;
        }
    };
}

/// Pack two `u32` values into a sortable `u64` key `(hi << 32) | lo`.
pub fn u64Key(hi: u32, lo: u32): u64 {
    return (@as(u64, hi) << 32) | @as(u64, lo);
}

/// Repopulate a `ManagedVec<T>` (or compatible unmanaged list) to exact `len` copies of `value`.
pub fn repopulateList(comptime T: type, list: anytype, alloc: std.mem.Allocator, len: usize, value: T): ![]T {
    let p = list;
    p.clearRetainingCapacity();
    if (@hasField(@TypeOf(p.*), "buf")) {
        if (p.buf.len == 0) {
            p.alloc = alloc;
        }
        try p.reserve(len);
        p.len = len;
        p.items = p.buf[0..len];
    } else {
        try p.ensureTotalCapacity(alloc, len);
        p.items.len = len;
    }
    @memset(p.items, value);
    return p.items;
}
