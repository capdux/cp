// Typed arena, unique arena, handles, handle ranges, handle sets, and handle vectors.
// Ported from `naga-31.0.1/src/arena/{mod,handle,range,unique_arena,handle_set,handlevec}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { NonMaxU32, Span, SpanContext } from "./span.cp";

/// An index stored inside a `Handle(T)`.
pub type Index = NonMaxU32;

/// Error returned when a handle is out of bounds or not yet accessible in an arena.
/// Mirrors `naga::arena::BadHandle`.
pub struct BadHandle {
    kind: string,
    index: usize,

    static fn new(kind: string, index: usize): BadHandle {
        return BadHandle{
            kind: kind,
            index: index,
        };
    }

    fn eql(other: BadHandle): bool {
        return _.index == other.index && std.mem.eql(u8, _.kind, other.kind);
    }

    fn formatBuf(buf: []u8): string {
        return std.fmt.bufPrint(
            buf,
            "Handle {d} of {s} is either not present, or inaccessible yet",
            [_.index, _.kind],
        ) catch "BadHandle";
    }
}

/// Error returned when a `Range(T)` is invalid for a given arena.
/// Mirrors `naga::arena::BadRangeError`.
pub struct BadRangeError {
    kind: string,
    start: u32,
    end: u32,

    static fn new(kind: string, start: u32, end: u32): BadRangeError {
        return BadRangeError{
            kind: kind,
            start: start,
            end: end,
        };
    }

    fn eql(other: BadRangeError): bool {
        return _.start == other.start &&
            _.end == other.end &&
            std.mem.eql(u8, _.kind, other.kind);
    }

    fn formatBuf(buf: []u8): string {
        return std.fmt.bufPrint(
            buf,
            "Handle range [{d}..{d}] of {s} is either not present, or inaccessible yet",
            [_.start, _.end, _.kind],
        ) catch "BadRangeError";
    }
}

/// Error set for arena handle/range validation operations.
pub err ArenaError {
    BadHandle,
    BadRange,
    HandleOverflow,
    OutOfMemory,
}

/// A strongly typed index into an `Arena(T)` or `UniqueArena(T)`.
/// Mirrors `naga::Handle<T>`.
pub fn Handle(comptime T: type): type {
    return struct {
        index_val: NonMaxU32,

        const Self = @This();
        pub const ItemType = T;

        pub fn new(idx: NonMaxU32): Self {
            return Self{ index_val: idx };
        }

        pub fn fromU32(idx: u32): Self {
            return Self{ index_val: NonMaxU32.newUnchecked(idx) };
        }

        pub fn fromUsize(idx: usize): Self {
            return Self{ index_val: NonMaxU32.newUnchecked(u32(idx)) };
        }

        pub fn tryFromUsize(idx: usize): Self? {
            if (nm := NonMaxU32.fromUsize(idx)) {
                return Self{ index_val: nm };
            }
            return null;
        }

        pub fn index(): usize {
            return _.index_val.asUsize();
        }

        pub fn raw(): u32 {
            return _.index_val.get();
        }

        pub fn eql(other: Self): bool {
            return _.index_val.eql(other.index_val);
        }

        pub fn lessThan(other: Self): bool {
            return _.index_val.lessThan(other.index_val);
        }

        pub fn order(other: Self): std.math.Order {
            return _.index_val.order(other.index_val);
        }

        pub fn badHandle(): BadHandle {
            return BadHandle.new(@typeName(T), _.index());
        }

        pub fn formatPrefixed(buf: []u8, prefix: string): string {
            return std.fmt.bufPrint(buf, "{s}{d}", [prefix, _.index()]) catch prefix;
        }
    };
}

/// A strongly typed half-open range of handles `[start, end)`.
/// Mirrors `naga::Range<T>`.
pub fn Range(comptime T: type): type {
    return struct {
        start: u32,
        end: u32,

        const Self = @This();
        pub const HandleType = Handle(T);

        static fn empty(): Self {
            return Self{ start: 0, end: 0 };
        }

        static fn new(start: u32, end: u32): Self {
            return Self{ start: start, end: end };
        }

        /// Creates a range inclusive of both `first` and `last`.
        static fn newFromBounds(first: Handle(T), last: Handle(T)): Self {
            return Self{
                start: first.raw(),
                end: last.raw() + 1,
            };
        }

        static fn fromIndexRange(start: usize, end: usize): Self {
            return Self{
                start: u32(start),
                end: u32(end),
            };
        }

        pub fn len(): usize {
            if (_.end <= _.start) {
                return 0;
            }
            return usize(_.end - _.start);
        }

        pub fn isEmpty(): bool {
            return _.end <= _.start;
        }

        pub fn firstAndLast(): ([2]Handle(T))? {
            if (_.start < _.end) {
                return [
                    Handle(T).fromU32(_.start),
                    Handle(T).fromU32(_.end - 1),
                ];
            }
            return null;
        }

        pub fn contains(handle: Handle(T)): bool {
            const raw = handle.raw();
            return raw >= _.start && raw < _.end;
        }

        pub fn get(offset: usize): Handle(T)? {
            const pos = usize(_.start) + offset;
            if (pos >= usize(_.end)) {
                return null;
            }
            return Handle(T).fromUsize(pos);
        }

        pub fn eql(other: Self): bool {
            return _.start == other.start && _.end == other.end;
        }

        pub fn badRange(): BadRangeError {
            return BadRangeError.new(@typeName(T), _.start, _.end);
        }

        pub fn iter(): RangeIter(T) {
            return RangeIter(T).init(_.start, _.end);
        }
    };
}

/// Iterator over a `Range(T)` yielding `Handle(T)` values.
pub fn RangeIter(comptime T: type): type {
    return struct {
        current: u32,
        end: u32,

        const Self = @This();

        pub fn init(start: u32, end: u32): Self {
            return Self{
                current: start,
                end: end,
            };
        }

        pub fn next(*_): Handle(T)? {
            if (_.current >= _.end) {
                return null;
            }
            const h = Handle(T).fromU32(_.current);
            _.current += 1;
            return h;
        }
    };
}

/// An arena holding a contiguous list of `T` items and associated source `Span`s,
/// indexed by strongly typed `Handle(T)` values.
/// Mirrors `naga::Arena<T>`.
pub fn Arena(comptime T: type): type {
    return struct {
        data: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
        span_info: ManagedVec<Span> = ManagedVec<Span>.init(std.heap.page_allocator),

        const Self = @This();
        pub const HandleType = Handle(T);
        pub const RangeType = Range(T);

        pub fn init(): Self {
            return Self{
                data: ManagedVec<T>.init(std.heap.page_allocator),
                span_info: ManagedVec<Span>.init(std.heap.page_allocator),
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            * = allocator;
            _.data.deinit();
            _.span_info.deinit();
        }

        pub fn len(): usize {
            return _.data.items.len;
        }

        pub fn isEmpty(): bool {
            return _.data.items.len == 0;
        }

        pub fn slice(): []const T {
            return _.data.items;
        }

        pub fn sliceMut(*_): []T {
            return _.data.items;
        }

        pub fn spans(): []const Span {
            return _.span_info.items;
        }

        pub fn clear(*_) {
            _.data.clearRetainingCapacity();
            _.span_info.clearRetainingCapacity();
        }

        /// Appends a new item with its source span, returning its `Handle(T)`.
        pub fn append(*_, allocator: std.mem.Allocator, value: T, span: Span): Handle(T)! {
            const idx = _.data.items.len;
            if (idx >= std.math.maxInt(u32)) {
                return error.HandleOverflow;
            }
            if (_.data.buf.len == 0) _.data.alloc = allocator;
            if (_.span_info.buf.len == 0) _.span_info.alloc = allocator;
            try _.data.push(value);
            errdefer * = _.data.pop();
            try _.span_info.push(span);
            return Handle(T).fromUsize(idx);
        }

        /// Returns a copy of the item at `handle`.
        pub fn get(handle: Handle(T)): T {
            return _.data.items[handle.index()];
        }

        /// Returns a const pointer to the item at `handle`.
        pub fn getConstPtr(handle: Handle(T)): *const T {
            return &_.data.items[handle.index()];
        }

        /// Returns a mutable pointer to the item at `handle`.
        pub fn getPtr(*_, handle: Handle(T)): *T {
            return &_.data.items[handle.index()];
        }

        /// Safely looks up the item at `handle`, returning `null` if out of bounds.
        pub fn tryGet(handle: Handle(T)): (*const T)? {
            const idx = handle.index();
            if (idx >= _.data.items.len) {
                return null;
            }
            return &_.data.items[idx];
        }

        /// Safely looks up a mutable pointer to the item at `handle`.
        pub fn tryGetPtr(*_, handle: Handle(T)): (*T)? {
            const idx = handle.index();
            if (idx >= _.data.items.len) {
                return null;
            }
            return &_.data.items[idx];
        }

        /// Returns the `Span` associated with `handle`.
        pub fn getSpan(handle: Handle(T)): Span {
            const idx = handle.index();
            if (idx < _.span_info.items.len) {
                return _.span_info.items[idx];
            }
            return Span.UNDEFINED;
        }

        /// Returns a `SpanContext` for `handle`.
        pub fn getSpanContext(handle: Handle(T)): SpanContext {
            return SpanContext.new(_.getSpan(handle), @typeName(T));
        }

        /// Returns the range of all handles from `old_length` to current `len()`.
        pub fn rangeFrom(old_length: usize): Range(T) {
            return Range(T).fromIndexRange(old_length, _.data.items.len);
        }

        /// Returns the full range of all handles currently in this arena.
        pub fn fullRange(): Range(T) {
            return Range(T).fromIndexRange(0, _.data.items.len);
        }

        /// Validates that `handle` is within bounds of this arena.
        pub fn checkContainsHandle(handle: Handle(T)): BadHandle? {
            if (handle.index() < _.data.items.len) {
                return null;
            }
            return handle.badHandle();
        }

        /// Validates that `range` is well-ordered and within bounds of this arena.
        pub fn checkContainsRange(range: Range(T)): BadRangeError? {
            if (range.start <= range.end && usize(range.end) <= _.data.items.len) {
                return null;
            }
            return range.badRange();
        }

        /// Returns a slice of items covered by `range`.
        pub fn getRangeSlice(range: Range(T)): []const T {
            const s = usize(range.start);
            const e = usize(range.end);
            if (s > e || e > _.data.items.len) {
                return [];
            }
            return _.data.items[s..e];
        }

        /// Finds the first handle whose item satisfies `predicate`.
        pub fn fetchIf(predicate: fn (*const T) bool): Handle(T)? {
            let i: usize = 0;
            while (i < _.data.items.len) {
                if (predicate(&_.data.items[i])) {
                    return Handle(T).fromUsize(i);
                }
                i += 1;
            }
            return null;
        }

        /// Finds an existing item equal to `value` via `eqFn`, or appends `value`.
        pub fn fetchIfOrAppend(
            *_,
            allocator: std.mem.Allocator,
            value: T,
            span: Span,
            eqFn: fn (*const T, *const T) bool,
        ): Handle(T)! {
            let i: usize = 0;
            while (i < _.data.items.len) {
                if (eqFn(&_.data.items[i], &value)) {
                    return Handle(T).fromUsize(i);
                }
                i += 1;
            }
            return try _.append(allocator, value, span);
        }

        /// Retains only elements where `keep(handle, item)` returns true.
        pub fn retainMut(*_, keep: fn (Handle(T), *T) bool) {
            let write_idx: usize = 0;
            let read_idx: usize = 0;
            while (read_idx < _.data.items.len) {
                const h = Handle(T).fromUsize(read_idx);
                if (keep(h, &_.data.items[read_idx])) {
                    if (write_idx != read_idx) {
                        _.data.items[write_idx] = _.data.items[read_idx];
                        _.span_info.items[write_idx] = _.span_info.items[read_idx];
                    }
                    write_idx += 1;
                }
                read_idx += 1;
            }
            _.data.truncate(write_idx);
            _.span_info.truncate(write_idx);
        }
    };
}

/// An arena that deduplicates inserted values using structural equality (`eql`),
/// guaranteeing each unique value appears at most once.
/// Mirrors `naga::UniqueArena<T>`.
pub fn UniqueArena(comptime T: type): type {
    return struct {
        data: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
        span_info: ManagedVec<Span> = ManagedVec<Span>.init(std.heap.page_allocator),

        const Self = @This();
        pub const HandleType = Handle(T);
        pub const RangeType = Range(T);

        pub fn init(): Self {
            return Self{
                data: ManagedVec<T>.init(std.heap.page_allocator),
                span_info: ManagedVec<Span>.init(std.heap.page_allocator),
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            * = allocator;
            _.data.deinit();
            _.span_info.deinit();
        }

        pub fn len(): usize {
            return _.data.items.len;
        }

        pub fn isEmpty(): bool {
            return _.data.items.len == 0;
        }

        pub fn slice(): []const T {
            return _.data.items;
        }

        pub fn sliceMut(*_): []T {
            return _.data.items;
        }

        pub fn clear(*_) {
            _.data.clearRetainingCapacity();
            _.span_info.clearRetainingCapacity();
        }

        /// Inserts `value` if not already present (using `T.eql` or `std.meta.eql`),
        /// returning its unique `Handle(T)`.
        pub fn insert(*_, allocator: std.mem.Allocator, value: T, span: Span): Handle(T)! {
            let i: usize = 0;
            while (i < _.data.items.len) {
                if (uniqueItemEql(T, &_.data.items[i], &value)) {
                    return Handle(T).fromUsize(i);
                }
                i += 1;
            }
            const idx = _.data.items.len;
            if (idx >= std.math.maxInt(u32)) {
                return error.HandleOverflow;
            }
            if (_.data.buf.len == 0) _.data.alloc = allocator;
            if (_.span_info.buf.len == 0) _.span_info.alloc = allocator;
            try _.data.push(value);
            errdefer * = _.data.pop();
            try _.span_info.push(span);
            return Handle(T).fromUsize(idx);
        }

        /// Inserts `value` with a custom equality predicate.
        pub fn insertWithEq(
            *_,
            allocator: std.mem.Allocator,
            value: T,
            span: Span,
            eqFn: fn (*const T, *const T) bool,
        ): Handle(T)! {
            let i: usize = 0;
            while (i < _.data.items.len) {
                if (eqFn(&_.data.items[i], &value)) {
                    return Handle(T).fromUsize(i);
                }
                i += 1;
            }
            const idx = _.data.items.len;
            if (idx >= std.math.maxInt(u32)) {
                return error.HandleOverflow;
            }
            if (_.data.buf.len == 0) _.data.alloc = allocator;
            if (_.span_info.buf.len == 0) _.span_info.alloc = allocator;
            try _.data.push(value);
            errdefer * = _.data.pop();
            try _.span_info.push(span);
            return Handle(T).fromUsize(idx);
        }

        /// Looks up the handle for an existing value equal to `value`.
        pub fn getHandle(value: T): Handle(T)? {
            let i: usize = 0;
            while (i < _.data.items.len) {
                if (uniqueItemEql(T, &_.data.items[i], &value)) {
                    return Handle(T).fromUsize(i);
                }
                i += 1;
            }
            return null;
        }

        pub fn get(handle: Handle(T)): T {
            return _.data.items[handle.index()];
        }

        pub fn getConstPtr(handle: Handle(T)): *const T {
            return &_.data.items[handle.index()];
        }

        pub fn getPtr(*_, handle: Handle(T)): *T {
            return &_.data.items[handle.index()];
        }

        pub fn tryGet(handle: Handle(T)): (*const T)? {
            const idx = handle.index();
            if (idx >= _.data.items.len) {
                return null;
            }
            return &_.data.items[idx];
        }

        pub fn getSpan(handle: Handle(T)): Span {
            const idx = handle.index();
            if (idx < _.span_info.items.len) {
                return _.span_info.items[idx];
            }
            return Span.UNDEFINED;
        }

        pub fn getSpanContext(handle: Handle(T)): SpanContext {
            return SpanContext.new(_.getSpan(handle), @typeName(T));
        }

        /// Replaces the value at `handle` in-place.
        pub fn replace(*_, handle: Handle(T), new_value: T) {
            _.data.items[handle.index()] = new_value;
        }

        pub fn checkContainsHandle(handle: Handle(T)): BadHandle? {
            if (handle.index() < _.data.items.len) {
                return null;
            }
            return handle.badHandle();
        }
    };
}

fn uniqueItemEql(comptime T: type, a: *const T, b: *const T): bool {
    if (@hasDecl(T, "eql")) {
        return a.eql(b.*);
    }
    return std.meta.eql(a.*, b.*);
}

/// A compact bitset tracking membership of `Handle(T)` values.
/// Mirrors `naga::arena::HandleSet<T>`.
pub fn HandleSet(comptime T: type): type {
    return struct {
        bits: ManagedVec<u64> = ManagedVec<u64>.init(std.heap.page_allocator),
        capacity_handles: usize = 0,

        const Self = @This();

        pub fn init(): Self {
            return Self{
                bits: ManagedVec<u64>.init(std.heap.page_allocator),
                capacity_handles: 0,
            };
        }

        pub fn forSize(allocator: std.mem.Allocator, size: usize): Self! {
            let s = Self.init();
            try s.resize(allocator, size);
            return s;
        }

        pub fn forArena(allocator: std.mem.Allocator, arena: *const Arena(T)): Self! {
            return try Self.forSize(allocator, arena.len());
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            * = allocator;
            _.bits.deinit();
        }

        pub fn resize(*_, allocator: std.mem.Allocator, size: usize): void! {
            const words = (size + 63) / 64;
            const old_words = _.bits.items.len;
            if (words > old_words) {
                if (_.bits.buf.len == 0) _.bits.alloc = allocator;
                try _.bits.reserve(words - old_words);
                let i: usize = old_words;
                while (i < words) {
                    try _.bits.push(0);
                    i += 1;
                }
            }
            _.capacity_handles = size;
        }

        pub fn clear(*_) {
            let i: usize = 0;
            while (i < _.bits.items.len) {
                _.bits.items[i] = 0;
                i += 1;
            }
        }

        /// Inserts `handle` into the set. Returns true if it was not already present.
        pub fn insert(*_, handle: Handle(T)): bool {
            const idx = handle.index();
            const word = idx / 64;
            if (word >= _.bits.items.len) {
                return false;
            }
            const mask: u64 = u64(1) << u6(idx % 64);
            const was_present = (_.bits.items[word] & mask) != 0;
            _.bits.items[word] |= mask;
            return !was_present;
        }

        /// Inserts `handle`, growing the underlying bitset if needed.
        pub fn insertGrow(*_, allocator: std.mem.Allocator, handle: Handle(T)): bool! {
            const idx = handle.index();
            if (idx >= _.capacity_handles) {
                try _.resize(allocator, idx + 1);
            }
            return _.insert(handle);
        }

        /// Removes `handle` from the set. Returns true if it was present.
        pub fn remove(*_, handle: Handle(T)): bool {
            const idx = handle.index();
            const word = idx / 64;
            if (word >= _.bits.items.len) {
                return false;
            }
            const mask: u64 = u64(1) << u6(idx % 64);
            const was_present = (_.bits.items[word] & mask) != 0;
            _.bits.items[word] &= ~mask;
            return was_present;
        }

        pub fn contains(handle: Handle(T)): bool {
            const idx = handle.index();
            const word = idx / 64;
            if (word >= _.bits.items.len) {
                return false;
            }
            const mask: u64 = u64(1) << u6(idx % 64);
            return (_.bits.items[word] & mask) != 0;
        }

        pub fn addAll(*_) {
            let i: usize = 0;
            while (i < _.capacity_handles) {
                const word = i / 64;
                const mask: u64 = u64(1) << u6(i % 64);
                _.bits.items[word] |= mask;
                i += 1;
            }
        }

        pub fn unionWith(*_, other: *const Self) {
            const limit = if (_.bits.items.len < other.bits.items.len) _.bits.items.len else other.bits.items.len;
            let i: usize = 0;
            while (i < limit) {
                _.bits.items[i] |= other.bits.items[i];
                i += 1;
            }
        }

        pub fn isEmpty(): bool {
            for (w of _.bits.items) {
                if (w != 0) {
                    return false;
                }
            }
            return true;
        }

        pub fn count(): usize {
            let total: usize = 0;
            for (w of _.bits.items) {
                total += usize(@popCount(w));
            }
            return total;
        }

        /// Pops the highest-index handle from the set, or returns `null` if empty.
        pub fn pop(*_): Handle(T)? {
            let word_idx: usize = _.bits.items.len;
            while (word_idx > 0) {
                word_idx -= 1;
                const w = _.bits.items[word_idx];
                if (w != 0) {
                    const leading: usize = usize(@clz(w));
                    const bit: usize = 63 - leading;
                    _.bits.items[word_idx] &= ~(u64(1) << u6(bit));
                    return Handle(T).fromUsize(word_idx * 64 + bit);
                }
            }
            return null;
        }
    };
}

/// A vector indexed by `Handle(T)` values storing items of type `U`.
/// Mirrors `naga::arena::HandleVec<T, U>`.
pub fn HandleVec(comptime T: type, comptime U: type): type {
    return struct {
        inner: ManagedVec<U> = ManagedVec<U>.init(std.heap.page_allocator),

        const Self = @This();

        pub fn init(): Self {
            return Self{
                inner: ManagedVec<U>.init(std.heap.page_allocator),
            };
        }

        pub fn withCapacity(allocator: std.mem.Allocator, cap: usize): Self! {
            let list = ManagedVec<U>.init(allocator);
            try list.reserve(cap);
            return Self{ inner: list };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            * = allocator;
            _.inner.deinit();
        }

        pub fn len(): usize {
            return _.inner.items.len;
        }

        pub fn isEmpty(): bool {
            return _.inner.items.len == 0;
        }

        pub fn clear(*_) {
            _.inner.clearRetainingCapacity();
        }

        pub fn insert(*_, allocator: std.mem.Allocator, handle: Handle(T), value: U): void! {
            if (_.inner.buf.len == 0) _.inner.alloc = allocator;
            const idx = handle.index();
            if (idx == _.inner.items.len) {
                try _.inner.push(value);
            } else if (idx < _.inner.items.len) {
                _.inner.items[idx] = value;
            } else {
                try _.inner.reserve(idx + 1 - _.inner.items.len);
                while (_.inner.items.len < idx) {
                    try _.inner.push(undefined);
                }
                try _.inner.push(value);
            }
        }

        pub fn get(handle: Handle(T)): U {
            return _.inner.items[handle.index()];
        }

        pub fn getConstPtr(handle: Handle(T)): *const U {
            return &_.inner.items[handle.index()];
        }

        pub fn getPtr(*_, handle: Handle(T)): *U {
            return &_.inner.items[handle.index()];
        }

        pub fn tryGet(handle: Handle(T)): (*const U)? {
            const idx = handle.index();
            if (idx >= _.inner.items.len) {
                return null;
            }
            return &_.inner.items[idx];
        }

        pub fn slice(): []const U {
            return _.inner.items;
        }

        pub fn sliceMut(*_): []U {
            return _.inner.items;
        }
    };
}
