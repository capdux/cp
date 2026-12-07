[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# iterare

> 版本：`1.2.1` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lazy composable iterator adapters (map, filter, take, drop, takeWhile, dropWhile, slice, zip, enumerate, flatten, reduce, find, some, every, toArray)

## 安装与导入

```bash
cap add iterare
```

```cp
import { iterate } from "iterare";
```

## 核心导出 API

- `export fn iterate(comptime T: type, items: &[]T): Chain<SliceIter<T>, T>;`
- `export fn fromIter(comptime Iter: type, comptime T: type, source: Iter): Chain<Iter, T>;`
- `export fn range(start: i64, end: i64, step: i64): Chain<RangeIter, i64>;`
- `export fn repeat(comptime T: type, value: T, times: usize): Chain<RepeatIter<T>, T>;`
- `export fn zip(comptime A: type, comptime B: type, a: &[]A, b: &[]B): Chain<ZipIter<SliceIter<A>, SliceIter<B>, A, B>, ZipPair<A, B>>;`
- `export fn flattenSlices(comptime T: type, nested: &[]&[]T): Chain<FlattenIter<SliceIter<[]const T>, T>, T>;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`iterare@1.2.1`)，许可证：ISC
