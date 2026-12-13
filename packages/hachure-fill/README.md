[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hachure-fill

> Version: `0.5.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fill a polygon with lines

## Install & Import

```bash
cap add hachure-fill
```

```cp
import { rotatePoints } from "hachure-fill";
```

## Core Exported API

- `export class Point`
- `export class Line`
- `export class EdgeEntry`
- `export class ActiveEdgeEntry`
- `export fn rotatePoints(points: []Point, center: Point, degrees: f64);`
- `export fn rotateLines(lines: []Line, center: Point, degrees: f64);`
- `export fn areSamePoints(p1: Point, p2: Point): bool;`
- `export fn edgeLessThan(_ctx: {  }, e1: EdgeEntry, e2: EdgeEntry): bool;`
- `export fn activeEdgeLessThan(_ctx: {  }, ae1: ActiveEdgeEntry, ae2: ActiveEdgeEntry): bool;`
- `export fn straightHachureLines(allocator: std.mem.Allocator, polygons: &[]&[]Point, gap_in: f64, hachure_step_offset: f64): ![]Line;`
- `export fn hachureLines(allocator: std.mem.Allocator, polygons: &[]&[]Point, hachure_gap: f64, hachure_angle: f64, hachure_step_offset: f64): ![]Line;`
- `export fn hachureLinesSingle(allocator: std.mem.Allocator, polygon: &[]Point, hachure_gap: f64, hachure_angle: f64, hachure_step_offset: f64): ![]Line;`
