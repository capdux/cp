# delaunator@5.1.0 (Agent Quickref)

> An incredibly fast and robust library for Delaunay triangulation of 2D points (Mapbox delaunator 1:1 port in pure CP) | License: ISC
> Import: `import { ... } from "delaunator";` | Full types: `src/index.d.cp`

## Functions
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
