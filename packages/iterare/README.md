[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# iterare

> Version: `1.2.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lazy composable iterator adapters (map, filter, take, drop, takeWhile, dropWhile, slice, zip, enumerate, flatten, reduce, find, some, every, toArray)

## Install & Import

```bash
cap add iterare
```

```cp
import { iterate } from "iterare";
```

## Core Exported API

- `export class ZipPair`
- `export class EnumEntry`
- `export class SliceIter`
- `export class RangeIter`
- `export class RepeatIter`
- `export class MapIter`
- `export class FilterIter`
- `export class TakeIter`
- `export class DropIter`
- `export class TakeWhileIter`
- `export class DropWhileIter`
- `export class SliceOpIter`
- `export class ConcatIter`
- `export class ZipIter`
- `export class EnumerateIter`
- `export class FlattenIter`
- `export class StepByIter`
- `export class Chain`
- `export fn iterate(comptime T: type, items: &[]T): Chain<SliceIter<T>, T>;`
- `export fn fromIter(comptime Iter: type, comptime T: type, source: Iter): Chain<Iter, T>;`
- `export fn range(start: i64, end: i64, step: i64): Chain<RangeIter, i64>;`
- `export fn repeat(comptime T: type, value: T, times: usize): Chain<RepeatIter<T>, T>;`
- `export fn zip(comptime A: type, comptime B: type, a: &[]A, b: &[]B): Chain<ZipIter<SliceIter<A>, SliceIter<B>, A, B>, ZipPair<A, B>>;`
- `export fn flattenSlices(comptime T: type, nested: &[]&[]T): Chain<FlattenIter<SliceIter<[]const T>, T>, T>;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`iterare@1.2.1`) (https://github.com/felixfbecker/iterare), License: ISC
