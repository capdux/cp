[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# d3-contour

> Version: `4.0.3` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compute contour polygons using marching squares. (npm d3-contour 1:1 port in pure CP)

## Install & Import

```bash
cap add d3-contour
```

```cp
import { area } from "d3-contour";
```

## Core Exported API

- `export class Point`
- `export class Segment`
- `export class Ring`
- `export class Polygon`
- `export class ContourMultiPolygon`
- `export class DataPoint`
- `export class Fragment`
- `export class Contours`
- `export class DensityContours`
- `export class ContourDensity`
- `export fn area(ring: &[]Point): f64;`
- `export fn within(p: f64, q: f64, r: f64): bool;`
- `export fn collinear(a: Point, b: Point, c: Point): bool;`
- `export fn segmentContains(a: Point, b: Point, c: Point): bool;`
- `export fn ringContains(ring: &[]Point, point: Point): i32;`
- `export fn contains(ring: &[]Point, hole: &[]Point): i32;`
- `export fn finite(x: f64): f64;`
- `export fn above(x: f64, value: f64): bool;`
- `export fn valid(v: f64): f64;`
- `export fn mathSign(x: f64): f64;`
- `export fn smooth1(x: f64, v0: f64, v1: f64, value: f64): f64;`
- `export fn thresholdSturges(n: usize): usize;`
- `export fn extentFinite(values: &[]f64): [2]f64;`
- `export fn maxValue(values: &[]f64): f64;`
- `export fn tickIncrement(start: f64, stop: f64, count: usize): f64;`
- `export fn niceInterval(start: f64, stop: f64, count: usize): [2]f64;`
- `export fn ticks(allocator: std.mem.Allocator, start: f64, stop: f64, count: usize): std.ArrayListUnmanaged(f64) ! ContourError;`
- `export fn blur1D(src: &[]f64, dst: []f64, start: usize, stop: usize, step: usize, radius: f64);`
- `export fn blur2(allocator: std.mem.Allocator, data: []f64, width: usize, height: usize, radius: f64): void ! ContourError;`
- `export fn getMarchingCase(caseIdx: u4, outBuf: &mut [2]Segment): usize;`
- `export fn pointIndex(point: Point, dx: usize): i64;`
- `export fn smoothLinear(ring: &mut Ring, values: &[]f64, dx: usize, dy: usize, value: f64);`
- `export fn stitchSegment(allocator: std.mem.Allocator, fragmentByStart: &mut std.AutoHashMapUnmanaged(i64, *Fragment), fragmentByEnd: &mut std.AutoHashMapUnmanaged(i64, *Fragment), completedRings: &mut std.ArrayListUnmanaged(Ring), seg: Segment, cx: i64, cy: i64, dx: usize): void ! ContourError;`
- `export fn stitchCase(allocator: std.mem.Allocator, fragmentByStart: &mut std.AutoHashMapUnmanaged(i64, *Fragment), fragmentByEnd: &mut std.AutoHashMapUnmanaged(i64, *Fragment), completedRings: &mut std.ArrayListUnmanaged(Ring), caseIdx: u4, cx: i64, cy: i64, dx: usize): void ! ContourError;`
- `export fn bit(flag: bool): u4;`
- `export fn isorings(allocator: std.mem.Allocator, values: &[]f64, dx: usize, dy: usize, value: f64, completedRings: &mut std.ArrayListUnmanaged(Ring)): void ! ContourError;`
- `export fn transformGeometry(geometry: &mut ContourMultiPolygon, k: u5, offset: f64);`
- `export fn contours(): Contours;`
- `export fn contourDensity(): ContourDensity;`
