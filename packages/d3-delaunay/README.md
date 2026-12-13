[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# d3-delaunay

> Version: `6.0.6` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compute the Voronoi diagram and Delaunay triangulation of 2D points (d3-delaunay 1:1 port in pure CP)

## Install & Import

```bash
cap add d3-delaunay
```

```cp
import { isCollinear } from "d3-delaunay";
```

## Core Exported API

- `export class Bounds`
- `export class Path`
- `export class Polygon`
- `export class Delaunay`
- `export class Voronoi`
- `export fn isCollinear(d: Delaunator): bool;`
- `export fn sortCollinearIndices(indices: []i32, points: &[]f64);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`d3-delaunay@6.0.6`) (https://github.com/d3/d3-delaunay), License: ISC
