[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# d3-polygon

> 版本：`3.0.2` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Geometric operations for two-dimensional polygons. (npm d3-polygon 1:1 port in pure CP)

## 安装与导入

```bash
cap add d3-polygon
```

```cp
import { polygonArea } from "d3-polygon";
```

## 核心导出 API

- `export fn polygonArea(polygon: &[]Point): f64;`
- `export fn polygonCentroid(polygon: &[]Point): Point;`
- `export fn cross(a: Point, b: Point, c: Point): f64;`
- `export fn lexicographicOrder(a: Point, b: Point): f64;`
- `export fn indexedLessThan(_ctx: u8, a: IndexedPoint, b: IndexedPoint): bool;`
- `export fn computeUpperHullIndexes(allocator: std.mem.Allocator, points: &[]Point): ![]usize;`
- `export fn polygonHull(allocator: std.mem.Allocator, points: &[]Point): !([]Point)?;`
- `export fn polygonContains(polygon: &[]Point, point: Point): bool;`
- `export fn polygonLength(polygon: &[]Point): f64;`
