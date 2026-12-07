[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# array-timsort

> 版本：`1.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast array sorting implementing Python's Timsort algorithm with original-index permutation tracking.

## 安装与导入

```bash
cap add array-timsort
```

```cp
import { log10 } from "array-timsort";
```

## 核心导出 API

- `export fn log10(x: i64): usize;`
- `export fn alphabeticalCompare(a_in: i64, b_in: i64): i32;`
- `export fn alphabeticalCompareStr(a: &[]u8, b: &[]u8): i32;`
- `export fn numericCompare(a: i64, b: i64): i32;`
- `export fn minRunLength(n_in: usize): usize;`
- `export fn reverseRun(array: []i64, lo_in: usize, hi_in: usize);`
- `export fn reverseRunIndex(results: []usize, lo_in: usize, hi_in: usize);`
- `export fn makeAscendingRun(array: []i64, results: []usize, lo: usize, hi: usize, compare: CompareI64Fn): usize;`
- `export fn binaryInsertionSort(array: []i64, results: []usize, lo: usize, hi: usize, start_in: usize, compare: CompareI64Fn);`
- `export fn gallopLeft(value: i64, array: &[]i64, start: usize, length: usize, hint: usize, compare: CompareI64Fn): usize;`
- `export fn gallopRight(value: i64, array: &[]i64, start: usize, length: usize, hint: usize, compare: CompareI64Fn): usize;`
- `export fn sortRange(alloc: std.mem.Allocator, array: []i64, compare_opt: CompareI64Fn?, lo_opt: usize?, hi_opt: usize?): ![]usize;`
- `export fn sort(alloc: std.mem.Allocator, array: []i64, compare_opt: CompareI64Fn?): ![]usize;`
- `export fn sortStrings(alloc: std.mem.Allocator, array: []&[]u8, compare_opt: CompareStrFn?): ![]usize;`
