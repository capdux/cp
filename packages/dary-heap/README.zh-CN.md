[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# dary-heap

> 版本：`0.3.9` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A d-ary heap (DaryHeap, BinaryHeap..OctonaryHeap, PeekMut, Drain, DrainSorted, IntoIterSorted) — 1:1 port of crates.io/dary_heap

## 安装与导入

```bash
cap add dary-heap
```

```cp
import { BinaryHeap } from "dary-heap";
```

## 核心导出 API

- `export fn BinaryHeap(comptime T: type): type;`
- `export fn TernaryHeap(comptime T: type): type;`
- `export fn QuaternaryHeap(comptime T: type): type;`
- `export fn QuinaryHeap(comptime T: type): type;`
- `export fn SenaryHeap(comptime T: type): type;`
- `export fn SeptenaryHeap(comptime T: type): type;`
- `export fn OctonaryHeap(comptime T: type): type;`
- `export fn BinaryHeapWith(comptime T: type, comptime cmp: (T, T) => Ordering): type;`
- `export fn TernaryHeapWith(comptime T: type, comptime cmp: (T, T) => Ordering): type;`
- `export fn QuaternaryHeapWith(comptime T: type, comptime cmp: (T, T) => Ordering): type;`
- `export fn QuinaryHeapWith(comptime T: type, comptime cmp: (T, T) => Ordering): type;`
- `export fn SenaryHeapWith(comptime T: type, comptime cmp: (T, T) => Ordering): type;`
- `export fn SeptenaryHeapWith(comptime T: type, comptime cmp: (T, T) => Ordering): type;`
- `export fn OctonaryHeapWith(comptime T: type, comptime cmp: (T, T) => Ordering): type;`
- `export fn reverseCompare(comptime T: type): (T, T) => Ordering;`
- `export fn DaryMinHeap(comptime T: type, comptime D: usize): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`dary_heap@0.3.9`)，许可证：MIT OR Apache-2.0
