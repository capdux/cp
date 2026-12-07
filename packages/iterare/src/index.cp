// Source: npm/iterare@1.2.1 (https://github.com/felixfbecker/iterare, ISC) | Upstream LOC: 378 -> CP LOC: 448 (118.5%)
const std = @import("std");

pub struct ZipPair<A, B> {
    pub first: A,
    pub second: B,
}

pub struct EnumEntry<T> {
    pub index: usize,
    pub value: T,
}

/// Iterator over a borrowed slice `[]const T`.
pub struct SliceIter<T> {
    items: []const T,
    index: usize = 0,

    pub static fn init(items: []const T): SliceIter<T> {
        return SliceIter<T> { items: items, index: 0 };
    }

    pub fn next(*_): T? {
        if (_.index >= _.items.len) return null;
        const val = _.items[_.index];
        _.index += 1;
        return val;
    }
}

/// Numeric range iterator yielding `[start, end)` (or descending when `step < 0`).
pub struct RangeIter {
    current: i64,
    end: i64,
    step: i64,

    pub static fn init(start: i64, end: i64, step: i64): RangeIter {
        return RangeIter { current: start, end: end, step: step };
    }

    pub fn next(*_): i64? {
        if (_.step == 0) return null;
        if (_.step > 0 and _.current >= _.end) return null;
        if (_.step < 0 and _.current <= _.end) return null;
        const val = _.current;
        _.current += _.step;
        return val;
    }
}

/// Iterator that yields a fixed value `remaining` times.
pub struct RepeatIter<T> {
    value: T,
    remaining: usize,

    pub static fn init(value: T, times: usize): RepeatIter<T> {
        return RepeatIter<T> { value: value, remaining: times };
    }

    pub fn next(*_): T? {
        if (_.remaining == 0) return null;
        _.remaining -= 1;
        return _.value;
    }
}

/// Lazy mapping adapter transforming `T -> U`.
pub struct MapIter<Iter, T, U> {
    source: Iter,
    mapper: *const fn (T) U,

    pub fn next(*_): U? {
        if (item := _.source.next()) {
            return _.mapper(item);
        }
        return null;
    }
}

/// Lazy filtering adapter yielding only elements matching `pred`.
pub struct FilterIter<Iter, T> {
    source: Iter,
    pred: *const fn (T) bool,

    pub fn next(*_): T? {
        while (item := _.source.next()) {
            if (_.pred(item)) return item;
        }
        return null;
    }
}

/// Lazy adapter yielding at most `remaining` elements.
pub struct TakeIter<Iter, T> {
    source: Iter,
    remaining: usize,

    pub fn next(*_): T? {
        if (_.remaining == 0) return null;
        if (item := _.source.next()) {
            _.remaining -= 1;
            return item;
        }
        _.remaining = 0;
        return null;
    }
}

/// Lazy adapter skipping the first `toDrop` elements.
pub struct DropIter<Iter, T> {
    source: Iter,
    toDrop: usize,
    dropped: bool = false,

    pub fn next(*_): T? {
        if (!_.dropped) {
            _.dropped = true;
            let skipped: usize = 0;
            while (skipped < _.toDrop) {
                if (_.source.next() == null) return null;
                skipped += 1;
            }
        }
        return _.source.next();
    }
}

/// Lazy adapter yielding elements while `pred` holds true.
pub struct TakeWhileIter<Iter, T> {
    source: Iter,
    pred: *const fn (T) bool,
    done: bool = false,

    pub fn next(*_): T? {
        if (_.done) return null;
        if (item := _.source.next()) {
            if (_.pred(item)) return item;
            _.done = true;
            return null;
        }
        _.done = true;
        return null;
    }
}

/// Lazy adapter skipping leading elements while `pred` holds true.
pub struct DropWhileIter<Iter, T> {
    source: Iter,
    pred: *const fn (T) bool,
    dropping: bool = true,

    pub fn next(*_): T? {
        if (!_.dropping) return _.source.next();
        while (item := _.source.next()) {
            if (!_.pred(item)) {
                _.dropping = false;
                return item;
            }
        }
        _.dropping = false;
        return null;
    }
}

/// Lazy slice adapter yielding items in `[start, end)`.
pub struct SliceOpIter<Iter, T> {
    source: Iter,
    start: usize,
    end: usize,
    pos: usize = 0,

    pub fn next(*_): T? {
        while (_.pos < _.start) {
            if (_.source.next() == null) return null;
            _.pos += 1;
        }
        if (_.pos >= _.end) return null;
        _.pos += 1;
        return _.source.next();
    }
}

/// Lazy concatenation of two iterators yielding `T`.
pub struct ConcatIter<IterA, IterB, T> {
    first: IterA,
    second: IterB,
    inSecond: bool = false,

    pub fn next(*_): T? {
        if (!_.inSecond) {
            if (item := _.first.next()) return item;
            _.inSecond = true;
        }
        return _.second.next();
    }
}

/// Lazy zip adapter pairing items from two iterators until either ends.
pub struct ZipIter<IterA, IterB, A, B> {
    a: IterA,
    b: IterB,

    pub fn next(*_): ZipPair<A, B>? {
        const av = _.a.next() orelse return null;
        const bv = _.b.next() orelse return null;
        return ZipPair<A, B> { first: av, second: bv };
    }
}

/// Lazy enumeration adapter attaching a zero-based index to each element.
pub struct EnumerateIter<Iter, T> {
    source: Iter,
    index: usize = 0,

    pub fn next(*_): EnumEntry<T>? {
        if (item := _.source.next()) {
            const idx = _.index;
            _.index += 1;
            return EnumEntry<T> { index: idx, value: item };
        }
        return null;
    }
}

/// Lazy single-level flatten adapter over an outer iterator of `[]const T`.
pub struct FlattenIter<Outer, T> {
    outer: Outer,
    inner: []const T = &.{},
    innerIdx: usize = 0,

    pub fn next(*_): T? {
        while (true) {
            if (_.innerIdx < _.inner.len) {
                const val = _.inner[_.innerIdx];
                _.innerIdx += 1;
                return val;
            }
            if (nextSlice := _.outer.next()) {
                _.inner = nextSlice;
                _.innerIdx = 0;
            } else {
                return null;
            }
        }
    }
}

/// Lazy step-by adapter yielding every `step`-th item (starting with the first).
pub struct StepByIter<Iter, T> {
    source: Iter,
    step: usize,
    first: bool = true,

    pub fn next(*_): T? {
        if (_.step == 0) return null;
        if (_.first) {
            _.first = false;
            return _.source.next();
        }
        let skip: usize = 1;
        while (skip < _.step) {
            if (_.source.next() == null) return null;
            skip += 1;
        }
        return _.source.next();
    }
}

/// Composable iterator wrapper (`IteratorWithOperators` in upstream `iterare`).
pub struct Chain<Iter, T> {
    source: Iter,

    pub static fn init(source: Iter): Chain<Iter, T> {
        return Chain<Iter, T> { source: source };
    }

    pub fn next(*_): T? {
        return _.source.next();
    }

    pub fn map(comptime U: type, mapper: *const fn (T) U): Chain<MapIter<Iter, T, U>, U> {
        return Chain<MapIter<Iter, T, U>, U>.init(MapIter<Iter, T, U> { source: _.source, mapper: mapper });
    }

    pub fn filter(pred: *const fn (T) bool): Chain<FilterIter<Iter, T>, T> {
        return Chain<FilterIter<Iter, T>, T>.init(FilterIter<Iter, T> { source: _.source, pred: pred });
    }

    pub fn take(limit: usize): Chain<TakeIter<Iter, T>, T> {
        return Chain<TakeIter<Iter, T>, T>.init(TakeIter<Iter, T> { source: _.source, remaining: limit });
    }

    pub fn drop(n: usize): Chain<DropIter<Iter, T>, T> {
        return Chain<DropIter<Iter, T>, T>.init(DropIter<Iter, T> { source: _.source, toDrop: n });
    }

    pub fn takeWhile(pred: *const fn (T) bool): Chain<TakeWhileIter<Iter, T>, T> {
        return Chain<TakeWhileIter<Iter, T>, T>.init(TakeWhileIter<Iter, T> { source: _.source, pred: pred });
    }

    pub fn dropWhile(pred: *const fn (T) bool): Chain<DropWhileIter<Iter, T>, T> {
        return Chain<DropWhileIter<Iter, T>, T>.init(DropWhileIter<Iter, T> { source: _.source, pred: pred });
    }

    pub fn slice(start: usize, end: usize): Chain<SliceOpIter<Iter, T>, T> {
        return Chain<SliceOpIter<Iter, T>, T>.init(SliceOpIter<Iter, T> { source: _.source, start: start, end: end });
    }

    pub fn concat(items: []const T): Chain<ConcatIter<Iter, SliceIter<T>, T>, T> {
        return Chain<ConcatIter<Iter, SliceIter<T>, T>, T>.init(ConcatIter<Iter, SliceIter<T>, T> { first: _.source, second: SliceIter<T>.init(items) });
    }

    pub fn zip(comptime Other: type, comptime U: type, other: Other): Chain<ZipIter<Iter, Other, T, U>, ZipPair<T, U> > {
        return Chain<ZipIter<Iter, Other, T, U>, ZipPair<T, U> >.init(ZipIter<Iter, Other, T, U> { a: _.source, b: other });
    }

    pub fn enumerate(): Chain<EnumerateIter<Iter, T>, EnumEntry<T> > {
        return Chain<EnumerateIter<Iter, T>, EnumEntry<T> >.init(EnumerateIter<Iter, T> { source: _.source });
    }

    pub fn stepBy(step: usize): Chain<StepByIter<Iter, T>, T> {
        return Chain<StepByIter<Iter, T>, T>.init(StepByIter<Iter, T> { source: _.source, step: step });
    }

    pub fn reduce(*_, comptime Acc: type, initial: Acc, reducer: *const fn (Acc, T) Acc): Acc {
        let acc = initial;
        while (item := _.source.next()) {
            acc = reducer(acc, item);
        }
        return acc;
    }

    pub fn reduceFirst(*_, reducer: *const fn (T, T) T): !T {
        let acc = _.source.next() orelse return error.EmptyIterator;
        while (item := _.source.next()) {
            acc = reducer(acc, item);
        }
        return acc;
    }

    pub fn find(*_, pred: *const fn (T) bool): T? {
        while (item := _.source.next()) {
            if (pred(item)) return item;
        }
        return null;
    }

    pub fn includes(*_, target: T): bool {
        while (item := _.source.next()) {
            if (item == target) return true;
        }
        return false;
    }

    pub fn some(*_, pred: *const fn (T) bool): bool {
        while (item := _.source.next()) {
            if (pred(item)) return true;
        }
        return false;
    }

    pub fn every(*_, pred: *const fn (T) bool): bool {
        while (item := _.source.next()) {
            if (!pred(item)) return false;
        }
        return true;
    }

    pub fn forEach(*_, visitor: *const fn (T) void) {
        while (item := _.source.next()) {
            visitor(item);
        }
    }

    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.source.next() != null) {
            n += 1;
        }
        return n;
    }

    pub fn nth(*_, index: usize): T? {
        let i: usize = 0;
        while (item := _.source.next()) {
            if (i == index) return item;
            i += 1;
        }
        return null;
    }

    pub fn last(*_): T? {
        let res: T? = null;
        while (item := _.source.next()) {
            res = item;
        }
        return res;
    }

    pub fn toArray(*_, allocator: std.mem.Allocator): ![]T {
        let list = std.ArrayList(T).empty;
        errdefer list.deinit(allocator);
        while (item := _.source.next()) {
            try list.append(allocator, item);
        }
        return list.toOwnedSlice(allocator);
    }

    pub fn join(*_, allocator: std.mem.Allocator, sep: []const u8): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let first = true;
        while (item := _.source.next()) {
            if (!first) try out.appendSlice(allocator, sep);
            first = false;
            try out.appendSlice(allocator, item);
        }
        return out.toOwnedSlice(allocator);
    }
}

pub fn iterate(comptime T: type, items: []const T): Chain<SliceIter<T>, T> {
    return Chain<SliceIter<T>, T>.init(SliceIter<T>.init(items));
}

pub fn fromIter(comptime Iter: type, comptime T: type, source: Iter): Chain<Iter, T> {
    return Chain<Iter, T>.init(source);
}

pub fn range(start: i64, end: i64, step: i64): Chain<RangeIter, i64> {
    return Chain<RangeIter, i64>.init(RangeIter.init(start, end, step));
}

pub fn repeat(comptime T: type, value: T, times: usize): Chain<RepeatIter<T>, T> {
    return Chain<RepeatIter<T>, T>.init(RepeatIter<T>.init(value, times));
}

pub fn zip(comptime A: type, comptime B: type, a: []const A, b: []const B): Chain<ZipIter<SliceIter<A>, SliceIter<B>, A, B>, ZipPair<A, B> > {
    return Chain<ZipIter<SliceIter<A>, SliceIter<B>, A, B>, ZipPair<A, B> >.init(
        ZipIter<SliceIter<A>, SliceIter<B>, A, B> { a: SliceIter<A>.init(a), b: SliceIter<B>.init(b) },
    );
}

pub fn flattenSlices(comptime T: type, nested: []const []const T): Chain<FlattenIter<SliceIter<[]const T>, T>, T> {
    return Chain<FlattenIter<SliceIter<[]const T>, T>, T>.init(
        FlattenIter<SliceIter<[]const T>, T> { outer: SliceIter<[]const T>.init(nested) },
    );
}
