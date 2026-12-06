# dary-heap@0.3.9 (Agent Quickref)

> A d-ary heap (DaryHeap, BinaryHeap..OctonaryHeap, PeekMut, Drain, DrainSorted, IntoIterSorted) — 1:1 port of crates.io/dary_heap | License: MIT OR Apache-2.0
> Import: `import { ... } from "dary-heap";` | Full types: `src/index.d.cp`

## Functions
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
