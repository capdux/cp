[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# d3-axis

> Version: `3.0.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Displays human-readable reference marks for scales (axisTop, axisRight, axisBottom, axisLeft)

## Install & Import

```bash
cap add d3-axis
```

```cp
import { tickStep } from "d3-axis";
```

## Core Exported API

- `export class AxisScale`
- `export class TickLayout`
- `export class AxisLayout`
- `export class Axis`
- `export fn tickStep(start: f64, stop: f64, count: usize): f64;`
- `export fn translateX(allocator: std.mem.Allocator, x: f64): ![]u8;`
- `export fn translateY(allocator: std.mem.Allocator, y: f64): ![]u8;`
- `export fn centerOffset(sc: AxisScale, off: f64): f64;`
- `export fn axisTop(sc: AxisScale): Axis;`
- `export fn axisRight(sc: AxisScale): Axis;`
- `export fn axisBottom(sc: AxisScale): Axis;`
- `export fn axisLeft(sc: AxisScale): Axis;`
