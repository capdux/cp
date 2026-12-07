# iterare@1.2.1 (Agent Quickref)

> Lazy composable iterator adapters (map, filter, take, drop, takeWhile, dropWhile, slice, zip, enumerate, flatten, reduce, find, some, every, toArray) | License: ISC
> Import: `import { ... } from "iterare";` | Full types: `src/index.d.cp`

## Functions
- `export fn iterate(comptime T: type, items: &[]T): Chain<SliceIter<T>, T>;`
- `export fn fromIter(comptime Iter: type, comptime T: type, source: Iter): Chain<Iter, T>;`
- `export fn range(start: i64, end: i64, step: i64): Chain<RangeIter, i64>;`
- `export fn repeat(comptime T: type, value: T, times: usize): Chain<RepeatIter<T>, T>;`
- `export fn zip(comptime A: type, comptime B: type, a: &[]A, b: &[]B): Chain<ZipIter<SliceIter<A>, SliceIter<B>, A, B>, ZipPair<A, B>>;`
- `export fn flattenSlices(comptime T: type, nested: &[]&[]T): Chain<FlattenIter<SliceIter<[]const T>, T>, T>;`
