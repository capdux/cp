// packages/chumsky/src/container.cp — Containers, Seq, OrderedSeq, and IterParser accumulators (chumsky::container)
// Faithful port of chumsky@0.14.2 src/container.rs.

const std = @import("std");
import { encodeCodepoint } from "cap:utf8";
import { ParseValue, ParseEntry } from "./extra.cp";

/// Bounds controlling how many iterations `Repeated` or `SeparatedBy` accepts.
pub struct RepeatBounds {
    min: usize = 0,
    max: usize? = null,
    allow_leading: bool = false,
    allow_trailing: bool = false,

    static fn zeroOrMore(): RepeatBounds {
        return RepeatBounds{ min: 0, max: null };
    }

    static fn oneOrMore(): RepeatBounds {
        return RepeatBounds{ min: 1, max: null };
    }

    static fn exactly(n: usize): RepeatBounds {
        return RepeatBounds{ min: n, max: n };
    }

    static fn atLeast(n: usize): RepeatBounds {
        return RepeatBounds{ min: n, max: null };
    }

    static fn atMost(n: usize): RepeatBounds {
        return RepeatBounds{ min: 0, max: n };
    }

    static fn between(min_n: usize, max_n: usize): RepeatBounds {
        return RepeatBounds{ min: min_n, max: max_n };
    }

    fn withAtLeast(n: usize): RepeatBounds {
        return RepeatBounds{ min: n, max: _.max, allow_leading: _.allow_leading, allow_trailing: _.allow_trailing };
    }

    fn withAtMost(n: usize): RepeatBounds {
        return RepeatBounds{ min: _.min, max: n, allow_leading: _.allow_leading, allow_trailing: _.allow_trailing };
    }

    fn withExactly(n: usize): RepeatBounds {
        return RepeatBounds{ min: n, max: n, allow_leading: _.allow_leading, allow_trailing: _.allow_trailing };
    }

    fn withAllowLeading(allow: bool): RepeatBounds {
        return RepeatBounds{ min: _.min, max: _.max, allow_leading: allow, allow_trailing: _.allow_trailing };
    }

    fn withAllowTrailing(allow: bool): RepeatBounds {
        return RepeatBounds{ min: _.min, max: _.max, allow_leading: _.allow_leading, allow_trailing: allow };
    }

    fn hasReachedMax(count: usize): bool {
        if (mx := _.max) {
            return count >= mx;
        }
        return false;
    }

    fn satisfiesMin(count: usize): bool {
        return count >= _.min;
    }

    fn isExact(): bool {
        if (mx := _.max) {
            return _.min == mx;
        }
        return false;
    }
}

/// Strategy for collecting repeated parser outputs (mirrors `chumsky::container::Container`).
pub enum ContainerKind {
    /// Collect all items into a `ParseValue.List`.
    List,
    /// Concatenate bytes/chars/strings into a `ParseValue.OwnedStr`.
    String,
    /// Count occurrences into a `ParseValue.UInt` (mirrors `chumsky::container::Container` for `usize`).
    Count,
    /// Discard all items and yield `ParseValue.Unit` (mirrors `()`).
    Discard,
    /// Keep only the first item (or `Optional(null)` if empty).
    First,
    /// Keep only the last item (or `Optional(null)` if empty).
    Last,
    /// Collect `Pair(Str, Value)` items into a `ParseValue.Map`.
    Map,
    /// Collect unique items into a deduplicated `ParseValue.List` (mirrors `HashSet`/`BTreeSet`).
    Set,
}

/// Accumulator state implementing `chumsky::container::Container` across all `ContainerKind` modes.
pub struct ContainerAccumulator {
    kind: ContainerKind = .List,
    list: std.ArrayListUnmanaged(ParseValue) = .empty,
    text: std.ArrayListUnmanaged(u8) = .empty,
    entries: std.ArrayListUnmanaged(ParseEntry) = .empty,
    count: u64 = 0,
    first_item: ParseValue? = null,
    last_item: ParseValue? = null,

    static fn init(kind: ContainerKind): ContainerAccumulator {
        return ContainerAccumulator{ kind: kind };
    }

    static fn withCapacity(alloc: std.mem.Allocator, kind: ContainerKind, cap: usize): ContainerAccumulator! {
        let acc = ContainerAccumulator{ kind: kind };
        if (kind == .List || kind == .Set) {
            try acc.list.ensureTotalCapacity(alloc, cap);
        } else if (kind == .String) {
            try acc.text.ensureTotalCapacity(alloc, cap);
        } else if (kind == .Map) {
            try acc.entries.ensureTotalCapacity(alloc, cap);
        }
        return acc;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.list.items.len) : (i += 1) {
            _.list.items[i].deinit(alloc);
        }
        _.list.deinit(alloc);
        _.text.deinit(alloc);
        let j: usize = 0;
        while (j < _.entries.items.len) : (j += 1) {
            _.entries.items[j].value.deinit(alloc);
        }
        _.entries.deinit(alloc);
        if (*f := _.first_item) {
            f.deinit(alloc);
            _.first_item = null;
        }
        if (*l := _.last_item) {
            l.deinit(alloc);
            _.last_item = null;
        }
    }

    /// Push a single parsed value into the accumulator.
    fn push(*_, alloc: std.mem.Allocator, item: ParseValue)! {
        _.count += 1;
        switch (_.kind) {
            .List => {
                try _.list.append(alloc, item);
            },
            .String => {
                let tmp = item;
                defer tmp.deinit(alloc);
                switch (tmp) {
                    .Byte b => try _.text.append(alloc, b),
                    .Char cp => {
                        let buf: [4]u8 = [0; 4];
                        const n = encodeCodepoint(cp, buf[0..4]);
                        if (n > 0) {
                            try _.text.appendSlice(alloc, buf[0..n]);
                        }
                    },
                    .Str s => try _.text.appendSlice(alloc, s),
                    .OwnedStr s => try _.text.appendSlice(alloc, s),
                    .Bytes b => try _.text.appendSlice(alloc, b),
                    else => {},
                }
            },
            .Count => {
                let tmp = item;
                tmp.deinit(alloc);
            },
            .Discard => {
                let tmp = item;
                tmp.deinit(alloc);
            },
            .First => {
                if (_.first_item == null) {
                    _.first_item = item;
                } else {
                    let tmp = item;
                    tmp.deinit(alloc);
                }
            },
            .Last => {
                if (*prev := _.last_item) {
                    prev.deinit(alloc);
                }
                _.last_item = item;
            },
            .Map => {
                let tmp = item;
                if (k_opt := tmp.pairFirst()) {
                    if (v_opt := tmp.pairSecond()) {
                        if (k_str := k_opt.asStr()) {
                            const cloned_v = try v_opt.clone(alloc);
                            try _.entries.append(alloc, ParseEntry{ key: k_str, value: cloned_v });
                        }
                    }
                }
                tmp.deinit(alloc);
            },
            .Set => {
                let i: usize = 0;
                while (i < _.list.items.len) : (i += 1) {
                    if (_.list.items[i].eq(item)) {
                        let tmp = item;
                        tmp.deinit(alloc);
                        return;
                    }
                }
                try _.list.append(alloc, item);
            },
        }
    }

    /// Finalize the accumulator into its resulting `ParseValue` (transfers ownership).
    fn finish(*_, alloc: std.mem.Allocator): ParseValue! {
        switch (_.kind) {
            .List => {
                const slice = try _.list.toOwnedSlice(alloc);
                return .List(slice);
            },
            .Set => {
                const slice = try _.list.toOwnedSlice(alloc);
                return .List(slice);
            },
            .String => {
                const slice = try _.text.toOwnedSlice(alloc);
                return .OwnedStr(slice);
            },
            .Count => {
                return .UInt(_.count);
            },
            .Discard => {
                return .Unit;
            },
            .First => {
                const res = try ParseValue.makeOptional(alloc, _.first_item);
                _.first_item = null;
                return res;
            },
            .Last => {
                const res = try ParseValue.makeOptional(alloc, _.last_item);
                _.last_item = null;
                return res;
            },
            .Map => {
                const slice = try _.entries.toOwnedSlice(alloc);
                return .Map(slice);
            },
        }
    }

    fn len(): usize {
        return usize(_.count);
    }
}

/// Sequence membership matcher mirroring `chumsky::container::Seq` / `OrderedSeq`.
/// Supports matching a single byte, ASCII/UTF-8 character set, byte range, or string sequence.
pub enum SeqKind {
    SingleByte,
    ByteSlice,
    ByteRange,
    CharRange,
    StringSlice,
}

/// Concrete sequence descriptor used by `just`, `one_of`, and `none_of`.
pub struct Seq {
    kind: SeqKind = .ByteSlice,
    single_byte: u8 = 0,
    bytes: []const u8 = "",
    range_lo: u32 = 0,
    range_hi: u32 = 0,
    strings: []const string = [],

    static fn byte(b: u8): Seq {
        return Seq{ kind: .SingleByte, single_byte: b };
    }

    static fn fromBytes(s: []const u8): Seq {
        return Seq{ kind: .ByteSlice, bytes: s };
    }

    static fn fromStr(s: string): Seq {
        return Seq{ kind: .ByteSlice, bytes: s };
    }

    static fn byteRange(lo: u8, hi: u8): Seq {
        return Seq{
            kind: .ByteRange,
            range_lo: u32(lo),
            range_hi: u32(hi),
        };
    }

    static fn charRange(lo: u32, hi: u32): Seq {
        return Seq{
            kind: .CharRange,
            range_lo: lo,
            range_hi: hi,
        };
    }

    static fn fromStrings(items: []const string): Seq {
        return Seq{
            kind: .StringSlice,
            strings: items,
        };
    }

    /// Check whether `b` is a member of this sequence (for `one_of` / `none_of`).
    fn containsByte(b: u8): bool {
        return switch (_.kind) {
            .SingleByte => b == _.single_byte,
            .ByteSlice => {
                let i: usize = 0;
                while (i < _.bytes.len) : (i += 1) {
                    if (_.bytes[i] == b) return true;
                }
                return false;
            },
            .ByteRange => u32(b) >= _.range_lo && u32(b) <= _.range_hi,
            .CharRange => u32(b) >= _.range_lo && u32(b) <= _.range_hi,
            .StringSlice => false,
        };
    }

    /// Check whether Unicode scalar `cp` is a member of this sequence.
    fn containsChar(cp: u32): bool {
        return switch (_.kind) {
            .SingleByte => cp == u32(_.single_byte),
            .ByteSlice => {
                if (cp > 0x7F) return false;
                return _.containsByte(cp as u8);
            },
            .ByteRange => cp >= _.range_lo && cp <= _.range_hi,
            .CharRange => cp >= _.range_lo && cp <= _.range_hi,
            .StringSlice => false,
        };
    }

    /// Check whether `text` matches any entry in a `StringSlice` sequence.
    fn containsStr(text: string): bool {
        if (_.kind == .ByteSlice) {
            return std.mem.eql(u8, _.bytes, text);
        }
        if (_.kind == .StringSlice) {
            let i: usize = 0;
            while (i < _.strings.len) : (i += 1) {
                if (std.mem.eql(u8, _.strings[i], text)) return true;
            }
        }
        return false;
    }

    fn isOrdered(): bool {
        return _.kind == .SingleByte || _.kind == .ByteSlice;
    }

    fn len(): usize {
        return switch (_.kind) {
            .SingleByte => 1,
            .ByteSlice => _.bytes.len,
            .ByteRange => if (_.range_hi >= _.range_lo) usize(_.range_hi - _.range_lo + 1) else 0,
            .CharRange => if (_.range_hi >= _.range_lo) usize(_.range_hi - _.range_lo + 1) else 0,
            .StringSlice => _.strings.len,
        };
    }

    fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Typed `Container` helper wrapping a `std.ArrayListUnmanaged(T)` for generic collection.
pub struct TypedContainer<T> {
    items: std.ArrayListUnmanaged(T) = .empty,

    static fn init(): TypedContainer<T> {
        return TypedContainer<T>{ items: .empty };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.items.deinit(alloc);
    }

    fn push(*_, alloc: std.mem.Allocator, val: T)! {
        try _.items.append(alloc, val);
    }

    fn len(): usize {
        return _.items.items.len;
    }

    fn slice(): []const T {
        return _.items.items;
    }

    fn toOwnedSlice(*_, alloc: std.mem.Allocator): ([]T)! {
        return _.items.toOwnedSlice(alloc);
    }
}
