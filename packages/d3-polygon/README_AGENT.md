# d3-polygon@3.0.2 (Agent Quickref)

> Geometric operations for two-dimensional polygons. (npm d3-polygon 1:1 port in pure CP) | License: ISC
> Import: `import { ... } from "d3-polygon";` | Full types: `src/index.d.cp`

## Functions
- `export fn polygonArea(polygon: &[]Point): f64;`
- `export fn polygonCentroid(polygon: &[]Point): Point;`
- `export fn cross(a: Point, b: Point, c: Point): f64;`
- `export fn lexicographicOrder(a: Point, b: Point): f64;`
- `export fn indexedLessThan(_ctx: u8, a: IndexedPoint, b: IndexedPoint): bool;`
- `export fn computeUpperHullIndexes(allocator: std.mem.Allocator, points: &[]Point): ![]usize;`
- `export fn polygonHull(allocator: std.mem.Allocator, points: &[]Point): !([]Point)?;`
- `export fn polygonContains(polygon: &[]Point, point: Point): bool;`
- `export fn polygonLength(polygon: &[]Point): f64;`
