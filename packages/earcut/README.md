[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# earcut

> Version: `3.2.4` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast polygon triangulation library with holes, z-order hashing, block-bbox hole bridging, and Delaunay refinement

## Install & Import

```bash
cap add earcut
```

```cp
import { calcSlope } from "earcut";
```

## Core Exported API

- `export class Node`
- `export class FlattenResult`
- `export class EarcutCtx`
- `export fn calcSlope(dx: f64, dy: f64): f64;`
- `export fn radixPass(n: usize, src: &[]u32, src_z: &[]u32, dst: []u32, dst_z: []u32, shift: u5);`
- `export fn zOrder(x_in: f64, y_in: f64, min_x: f64, min_y: f64, inv_size: f64): u32;`
- `export fn pointInTriangle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool;`
- `export fn signedArea(data: &[]f64, start: usize, end: usize, dim: usize): f64;`
- `export fn earcut(alloc: std.mem.Allocator, data: &[]f64, hole_indices: (&[]usize)?, dim_in: usize): ![]usize;`
- `export fn deviation(data: &[]f64, hole_indices: (&[]usize)?, dim_in: usize, triangles: &[]usize): f64;`
- `export fn flatten(alloc: std.mem.Allocator, data: &[]&[]&[]f64): !FlattenResult;`
- `export fn orient(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64;`
- `export fn inCircle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool;`
- `export fn nextHE(e: usize): usize;`
- `export fn refine(alloc: std.mem.Allocator, triangles: []usize, coords: &[]f64, dim_in: usize): !void;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`earcut@3.2.4`) (https://github.com/mapbox/earcut), License: ISC
