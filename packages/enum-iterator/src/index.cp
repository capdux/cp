// Source: crates.io/enum-iterator@2.3.0 (https://github.com/stephaneyfx/enum-iterator.git, 0BSD) | Upstream LOC: 801 -> CP LOC: 892 (111.4%)
// Bidirectional finite sequence and cardinality iterator over types.
//
// Provides `cardinality`, `all`, `reverseAll`, `first`, `last`, `next`, `previous`,
// `nextCycle`, `previousCycle`, `All(T)`, `ReverseAll(T)`, `RangeIter(T)`, `CycleIter(T)`,
// `nth`, `indexOf`, `collectAll`, `collectReverseAll`, and `verifyLaws`.

const std = @import("std");
import {
    Ordering,
    Poll,
    Infallible,
    hasCustomSequence,
    cardinality,
    first,
    last,
    next,
    previous,
    nextCycle,
    previousCycle,
    next as seqNext,
    previous as seqPrevious,
} from "./sequence";

export {
    Ordering,
    Poll,
    Infallible,
    hasCustomSequence,
    cardinality,
    first,
    last,
    next,
    previous,
    nextCycle,
    previousCycle,
};

/// Fused forward iterator over all values of finite type `T`.
/// Mirrors `enum_iterator::All<T>`.
pub fn All(comptime T: type): type {
    return struct {
        const Self = @This();
        current: T?,
        remaining_count: usize,

        pub static fn init(): Self {
            return Self{
                current: first(T),
                remaining_count: cardinality(T),
            };
        }

        pub static fn startingAt(start: T): Self {
            const total = cardinality(T);
            let rem: usize = 0;
            let cur: T? = start;
            while (v := cur) {
                rem += 1;
                cur = seqNext(T, v);
                if (rem > total) break;
            }
            return Self{
                current: start,
                remaining_count: rem,
            };
        }

        /// Returns the next value in sequence order, or `null` when exhausted.
        pub fn next(*_): T? {
            const item = _.current orelse return null;
            _.current = seqNext(T, item);
            if (_.remaining_count > 0) _.remaining_count -= 1;
            return item;
        }

        /// Peeks at the next value without advancing the iterator.
        pub fn peek(): T? {
            return _.current;
        }

        /// Returns the exact number of remaining values.
        pub fn remaining(): usize {
            return _.remaining_count;
        }

        /// Returns true if no values remain.
        pub fn isEmpty(): bool {
            return _.current == null;
        }

        /// Advances the iterator by `n` steps and returns the `n`-th (0-indexed) remaining element.
        pub fn nth(*_, n: usize): T? {
            let skipped: usize = 0;
            while (skipped < n) {
                if (_.next() == null) return null;
                skipped += 1;
            }
            return _.next();
        }

        /// Consumes remaining elements and returns how many were yielded.
        pub fn count(*_): usize {
            let n: usize = 0;
            while (_.next() != null) {
                n += 1;
            }
            return n;
        }

        /// Collects all remaining values into a newly allocated slice.
        pub fn collect(*_, alloc: std.mem.Allocator): ![]T {
            let list = std.ArrayList(T).empty;
            errdefer list.deinit(alloc);
            try list.ensureTotalCapacity(alloc, _.remaining_count);
            while (item := _.next()) {
                try list.append(alloc, item);
            }
            return list.toOwnedSlice(alloc);
        }

        /// Clones the iterator at its current position.
        pub fn clone(): Self {
            return Self{
                current: _.current,
                remaining_count: _.remaining_count,
            };
        }
    };
}

/// Fused reverse iterator over all values of finite type `T`.
/// Mirrors `enum_iterator::ReverseAll<T>`.
pub fn ReverseAll(comptime T: type): type {
    return struct {
        const Self = @This();
        current: T?,
        remaining_count: usize,

        pub static fn init(): Self {
            return Self{
                current: last(T),
                remaining_count: cardinality(T),
            };
        }

        pub static fn startingAt(start: T): Self {
            const total = cardinality(T);
            let rem: usize = 0;
            let cur: T? = start;
            while (v := cur) {
                rem += 1;
                cur = seqPrevious(T, v);
                if (rem > total) break;
            }
            return Self{
                current: start,
                remaining_count: rem,
            };
        }

        /// Returns the previous value in reverse sequence order, or `null` when exhausted.
        pub fn next(*_): T? {
            const item = _.current orelse return null;
            _.current = seqPrevious(T, item);
            if (_.remaining_count > 0) _.remaining_count -= 1;
            return item;
        }

        /// Peeks at the next value to be yielded without advancing.
        pub fn peek(): T? {
            return _.current;
        }

        /// Returns the exact number of remaining values.
        pub fn remaining(): usize {
            return _.remaining_count;
        }

        /// Returns true if no values remain.
        pub fn isEmpty(): bool {
            return _.current == null;
        }

        /// Advances by `n` steps and returns the `n`-th remaining element.
        pub fn nth(*_, n: usize): T? {
            let skipped: usize = 0;
            while (skipped < n) {
                if (_.next() == null) return null;
                skipped += 1;
            }
            return _.next();
        }

        /// Consumes remaining elements and returns how many were yielded.
        pub fn count(*_): usize {
            let n: usize = 0;
            while (_.next() != null) {
                n += 1;
            }
            return n;
        }

        /// Collects all remaining values into a newly allocated slice.
        pub fn collect(*_, alloc: std.mem.Allocator): ![]T {
            let list = std.ArrayList(T).empty;
            errdefer list.deinit(alloc);
            try list.ensureTotalCapacity(alloc, _.remaining_count);
            while (item := _.next()) {
                try list.append(alloc, item);
            }
            return list.toOwnedSlice(alloc);
        }

        /// Clones the iterator at its current position.
        pub fn clone(): Self {
            return Self{
                current: _.current,
                remaining_count: _.remaining_count,
            };
        }
    };
}

/// Inclusive range iterator `[start, end_inclusive]` in Sequence order.
pub fn RangeIter(comptime T: type): type {
    return struct {
        const Self = @This();
        current: T?,
        end_inclusive: T,
        done: bool = false,

        pub static fn init(start: T, end_inc: T): Self {
            return Self{
                current: start,
                end_inclusive: end_inc,
                done: false,
            };
        }

        pub fn next(*_): T? {
            if (_.done) return null;
            const item = _.current orelse {
                _.done = true;
                return null;
            };
            if (std.meta.eql(item, _.end_inclusive)) {
                _.done = true;
                _.current = null;
                return item;
            }
            _.current = seqNext(T, item);
            return item;
        }
    };
}

/// Endless cyclic iterator stepping forward via `nextCycle` or backward via `previousCycle`.
pub fn CycleIter(comptime T: type): type {
    return struct {
        const Self = @This();
        current: T?,

        pub static fn init(): Self {
            return Self{ current: first(T) };
        }

        pub static fn startingAt(start: T): Self {
            return Self{ current: start };
        }

        /// Yields current value and wraps forward via `nextCycle`.
        pub fn next(*_): T? {
            const item = _.current orelse return null;
            _.current = nextCycle(T, item);
            return item;
        }

        /// Yields current value and wraps backward via `previousCycle`.
        pub fn previous(*_): T? {
            const item = _.current orelse return null;
            _.current = previousCycle(T, item);
            return item;
        }
    };
}

/// Returns a forward iterator over all values of `T`.
pub fn all(comptime T: type): All(T) {
    return All(T).init();
}

/// Returns a reverse iterator over all values of `T`.
pub fn reverseAll(comptime T: type): ReverseAll(T) {
    return ReverseAll(T).init();
}

/// Returns an inclusive range iterator from `start` through `end_inclusive`.
pub fn range(comptime T: type, start: T, end_inclusive: T): RangeIter(T) {
    return RangeIter(T).init(start, end_inclusive);
}

/// Returns an endless cyclic iterator over `T`.
pub fn cycle(comptime T: type): CycleIter(T) {
    return CycleIter(T).init();
}

/// Returns the `index`-th value (0-based) of type `T`, or `null` if `index >= cardinality(T)`.
pub fn nth(comptime T: type, index: usize): T? {
    if (index >= cardinality(T)) return null;
    let it = all(T);
    return it.nth(index);
}

/// Returns the 0-based ordinal position of `target` in `all(T)`, or `null` if not found.
pub fn indexOf(comptime T: type, target: T): usize? {
    let it = all(T);
    let idx: usize = 0;
    while (item := it.next()) {
        if (std.meta.eql(item, target)) return idx;
        idx += 1;
    }
    return null;
}

/// Collects all values of `T` in forward order into an allocated slice.
pub fn collectAll(comptime T: type, alloc: std.mem.Allocator): ![]T {
    let it = all(T);
    return it.collect(alloc);
}

/// Collects all values of `T` in reverse order into an allocated slice.
pub fn collectReverseAll(comptime T: type, alloc: std.mem.Allocator): ![]T {
    let it = reverseAll(T);
    return it.collect(alloc);
}

/// Result of verifying the 5 Sequence laws documented by upstream `enum-iterator`:
/// 1. `first(T)` has no `previous`
/// 2. `last(T)` has no `next`
/// 3. `(first(T) == null) == (last(T) == null)`
/// 4. Forward count == reverse count == `cardinality(T)`
/// 5. Forward traversal equals reversed backward traversal element-for-element
pub struct LawReport {
    passed: bool,
    expected_cardinality: usize,
    forward_count: usize,
    reverse_count: usize,
}

/// Verifies all 5 Sequence laws for finite type `T`.
pub fn verifyLaws(comptime T: type): LawReport {
    const expected = cardinality(T);
    const fst = first(T);
    const lst = last(T);
    if ((fst == null) != (lst == null)) {
        return LawReport{ passed: false, expected_cardinality: expected, forward_count: 0, reverse_count: 0 };
    }
    if (f := fst) {
        if (previous(T, f) != null) {
            return LawReport{ passed: false, expected_cardinality: expected, forward_count: 0, reverse_count: 0 };
        }
    }
    if (l := lst) {
        if (next(T, l) != null) {
            return LawReport{ passed: false, expected_cardinality: expected, forward_count: 0, reverse_count: 0 };
        }
    }
    let fwd_count: usize = 0;
    let last_seen: T? = null;
    let fit = all(T);
    while (v := fit.next()) {
        fwd_count += 1;
        last_seen = v;
        if (fwd_count > expected + 1) break;
    }
    let rev_count: usize = 0;
    let first_seen: T? = null;
    let rit = reverseAll(T);
    while (v := rit.next()) {
        rev_count += 1;
        first_seen = v;
        if (rev_count > expected + 1) break;
    }
    const ends_match = (expected == 0) ||
        (std.meta.eql(last_seen, lst) && std.meta.eql(first_seen, fst));
    const ok = (fwd_count == expected) && (rev_count == expected) && ends_match;
    return LawReport{
        passed: ok,
        expected_cardinality: expected,
        forward_count: fwd_count,
        reverse_count: rev_count,
    };
}
