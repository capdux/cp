[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# d3-axis

> 版本：`3.0.1` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Displays human-readable reference marks for scales (axisTop, axisRight, axisBottom, axisLeft)

## 安装与导入

```bash
cap add d3-axis
```

```cp
import { tickStep } from "d3-axis";
```

## 核心导出 API

- `export fn tickStep(start: f64, stop: f64, count: usize): f64;`
- `export fn translateX(allocator: std.mem.Allocator, x: f64): ![]u8;`
- `export fn translateY(allocator: std.mem.Allocator, y: f64): ![]u8;`
- `export fn centerOffset(sc: AxisScale, off: f64): f64;`
- `export fn axisTop(sc: AxisScale): Axis;`
- `export fn axisRight(sc: AxisScale): Axis;`
- `export fn axisBottom(sc: AxisScale): Axis;`
- `export fn axisLeft(sc: AxisScale): Axis;`
