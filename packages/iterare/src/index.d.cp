// Type definitions for CP

export class ZipPair {
    first: A,
    second: B,
}

export class EnumEntry {
    index: usize,
    value: T,
}

export class SliceIter {
    items: &[]T,
    index: usize,
    fn init(items: &[]T): SliceIter<T>;
    fn next(_: auto): T?;
}

export class RangeIter {
    current: i64,
    end: i64,
    step: i64,
    fn init(start: i64, end: i64, step: i64): RangeIter;
    fn next(_: auto): i64?;
}

export class RepeatIter {
    value: T,
    remaining: usize,
    fn init(value: T, times: usize): RepeatIter<T>;
    fn next(_: auto): T?;
}

export class MapIter {
    source: Iter,
    mapper: &(T) => U,
    fn next(_: auto): U?;
}

export class FilterIter {
    source: Iter,
    pred: &(T) => bool,
    fn next(_: auto): T?;
}

export class TakeIter {
    source: Iter,
    remaining: usize,
    fn next(_: auto): T?;
}

export class DropIter {
    source: Iter,
    toDrop: usize,
    dropped: bool,
    fn next(_: auto): T?;
}

export class TakeWhileIter {
    source: Iter,
    pred: &(T) => bool,
    done: bool,
    fn next(_: auto): T?;
}

export class DropWhileIter {
    source: Iter,
    pred: &(T) => bool,
    dropping: bool,
    fn next(_: auto): T?;
}

export class SliceOpIter {
    source: Iter,
    start: usize,
    end: usize,
    pos: usize,
    fn next(_: auto): T?;
}

export class ConcatIter {
    first: IterA,
    second: IterB,
    inSecond: bool,
    fn next(_: auto): T?;
}

export class ZipIter {
    a: IterA,
    b: IterB,
    fn next(_: auto): ZipPair<A, B>?;
}

export class EnumerateIter {
    source: Iter,
    index: usize,
    fn next(_: auto): EnumEntry<T>?;
}

export class FlattenIter {
    outer: Outer,
    inner: &[]T,
    innerIdx: usize,
    fn next(_: auto): T?;
}

export class StepByIter {
    source: Iter,
    step: usize,
    first: bool,
    fn next(_: auto): T?;
}

export class Chain {
    source: Iter,
    fn init(source: Iter): Chain<Iter, T>;
    fn next(_: auto): T?;
    fn map(comptime U: type, mapper: &(T) => U): Chain<MapIter<Iter, T, U>, U>;
    fn filter(pred: &(T) => bool): Chain<FilterIter<Iter, T>, T>;
    fn take(limit: usize): Chain<TakeIter<Iter, T>, T>;
    fn drop(n: usize): Chain<DropIter<Iter, T>, T>;
    fn takeWhile(pred: &(T) => bool): Chain<TakeWhileIter<Iter, T>, T>;
    fn dropWhile(pred: &(T) => bool): Chain<DropWhileIter<Iter, T>, T>;
    fn slice(start: usize, end: usize): Chain<SliceOpIter<Iter, T>, T>;
    fn concat(items: &[]T): Chain<ConcatIter<Iter, SliceIter<T>, T>, T>;
    fn zip(comptime Other: type, comptime U: type, other: Other): Chain<ZipIter<Iter, Other, T, U>, ZipPair<T, U>>;
    fn enumerate(): Chain<EnumerateIter<Iter, T>, EnumEntry<T>>;
    fn stepBy(step: usize): Chain<StepByIter<Iter, T>, T>;
    fn reduce(_: auto, comptime Acc: type, initial: Acc, reducer: &(Acc, T) => Acc): Acc;
    fn reduceFirst(_: auto, reducer: &(T, T) => T): !T;
    fn find(_: auto, pred: &(T) => bool): T?;
    fn includes(_: auto, target: T): bool;
    fn some(_: auto, pred: &(T) => bool): bool;
    fn every(_: auto, pred: &(T) => bool): bool;
    fn forEach(_: auto, visitor: &(T) => void);
    fn count(_: auto): usize;
    fn nth(_: auto, index: usize): T?;
    fn last(_: auto): T?;
    fn toArray(_: auto, allocator: std.mem.Allocator): ![]T;
    fn join(_: auto, allocator: std.mem.Allocator, sep: &[]u8): ![]u8;
}

export fn iterate(comptime T: type, items: &[]T): Chain<SliceIter<T>, T>;
export fn fromIter(comptime Iter: type, comptime T: type, source: Iter): Chain<Iter, T>;
export fn range(start: i64, end: i64, step: i64): Chain<RangeIter, i64>;
export fn repeat(comptime T: type, value: T, times: usize): Chain<RepeatIter<T>, T>;
export fn zip(comptime A: type, comptime B: type, a: &[]A, b: &[]B): Chain<ZipIter<SliceIter<A>, SliceIter<B>, A, B>, ZipPair<A, B>>;
export fn flattenSlices(comptime T: type, nested: &[]&[]T): Chain<FlattenIter<SliceIter<[]const T>, T>, T>;
