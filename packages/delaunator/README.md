[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# delaunator

> Version: `5.1.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

An incredibly fast and robust library for Delaunay triangulation of 2D points (Mapbox delaunator 1:1 port in pure CP)

## Install & Import

```bash
cap add delaunator
```

```cp
import { fabs } from "delaunator";
```

## Core Exported API

- `export class Point2D`
- `export class Delaunator`
- `export fn fabs(x: f64): f64;`
- `export fn pseudoAngle(dx: f64, dy: f64): f64;`
- `export fn dist(ax: f64, ay: f64, bx: f64, by: f64): f64;`
- `export fn inCircle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool;`
- `export fn circumradius(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64;`
- `export fn circumcenter(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): Point2D;`
- `export fn quicksort(ids: []u32, dists: &[]f64, left: i64, right: i64);`
- `export fn swap(arr: []u32, i: usize, j: usize);`
- `export fn defaultGetX(p: [2]f64): f64;`
- `export fn defaultGetY(p: [2]f64): f64;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`delaunator@5.1.0`) (https://github.com/mapbox/delaunator), License: ISC
