[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# points-on-curve

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Estimate points on a bezier curve or a set of connected bezier curves

## Install & Import

```bash
cap add points-on-curve
```

```cp
import { distance } from "points-on-curve";
```

## Core Exported API

- `export class Point`
- `export fn distance(p1: Point, p2: Point): f64;`
- `export fn distanceSq(p1: Point, p2: Point): f64;`
- `export fn distanceToSegmentSq(p: Point, v: Point, w: Point): f64;`
- `export fn lerp(a: Point, b: Point, t: f64): Point;`
- `export fn flatness(points: &[]Point, offset: usize): f64;`
- `export fn getPointsOnBezierCurveWithSplitting(alloc: std.mem.Allocator, points: &[]Point, offset: usize, tolerance: f64, out_points: &mut std.ArrayList(Point)): !void;`
- `export fn simplifyPointsInto(alloc: std.mem.Allocator, points: &[]Point, start: usize, end: usize, epsilon: f64, out_points: &mut std.ArrayList(Point)): !void;`
- `export fn simplifyPoints(alloc: std.mem.Allocator, points: &[]Point, start: usize, end: usize, epsilon: f64): ![]Point;`
- `export fn simplify(alloc: std.mem.Allocator, points: &[]Point, dist: f64): ![]Point;`
- `export fn pointsOnBezierCurves(alloc: std.mem.Allocator, points: &[]Point, tolerance: f64?, dist: f64?): ![]Point;`
- `export fn curveToBezier(alloc: std.mem.Allocator, points_in: &[]Point, curve_tightness: f64?): ![]Point;`
