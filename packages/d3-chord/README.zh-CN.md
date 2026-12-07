[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# d3-chord

> 版本：`3.0.2` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Visualize relationships or network flow with circular chord diagrams and SVG ribbon paths

## 安装与导入

```bash
cap add d3-chord
```

```cp
import { ascending } from "d3-chord";
```

## 核心导出 API

- `export fn ascending(a: f64, b: f64): i8;`
- `export fn descending(a: f64, b: f64): i8;`
- `export fn sortIndexByValue(indices: []usize, values: &[]f64, cmp: Comparator);`
- `export fn sortDirectedSubgroups(indices: []isize, row: usize, n: usize, m: &[]f64, cmp: Comparator);`
- `export fn sortChordsBySum(items: []Chord, cmp: Comparator);`
- `export fn chord(): ChordLayout;`
- `export fn chordTranspose(): ChordLayout;`
- `export fn chordDirected(): ChordLayout;`
- `export fn appendFmt(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), comptime fmt: string, args: auto): !void;`
- `export fn appendArc(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), r: f64, a0: f64, a1: f64): !void;`
- `export fn ribbon(): RibbonGenerator;`
- `export fn ribbonArrow(): RibbonGenerator;`
