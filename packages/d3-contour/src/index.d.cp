// Type definitions for CP

export class Point {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): Point;
}

export class Segment {
    p0: Point,
    p1: Point,
    fn init(x0: f64, y0: f64, x1: f64, y1: f64): Segment;
}

export class Ring {
    points: std.ArrayListUnmanaged(Point),
    fn init(): Ring;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Polygon {
    rings: std.ArrayListUnmanaged(Ring),
    fn init(): Polygon;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ContourMultiPolygon {
    geometry_type: &[]u8,
    value: f64,
    coordinates: std.ArrayListUnmanaged(Polygon),
    fn init(val: f64): ContourMultiPolygon;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DataPoint {
    x: f64,
    y: f64,
    weight: f64,
    fn init(x: f64, y: f64): DataPoint;
    fn initWeighted(x: f64, y: f64, weight: f64): DataPoint;
}

export fn area(ring: &[]Point): f64;
export fn within(p: f64, q: f64, r: f64): bool;
export fn collinear(a: Point, b: Point, c: Point): bool;
export fn segmentContains(a: Point, b: Point, c: Point): bool;
export fn ringContains(ring: &[]Point, point: Point): i32;
export fn contains(ring: &[]Point, hole: &[]Point): i32;
export fn finite(x: f64): f64;
export fn above(x: f64, value: f64): bool;
export fn valid(v: f64): f64;
export fn mathSign(x: f64): f64;
export fn smooth1(x: f64, v0: f64, v1: f64, value: f64): f64;
export fn thresholdSturges(n: usize): usize;
export fn extentFinite(values: &[]f64): [2]f64;
export fn maxValue(values: &[]f64): f64;
export fn tickIncrement(start: f64, stop: f64, count: usize): f64;
export fn niceInterval(start: f64, stop: f64, count: usize): [2]f64;
export fn ticks(allocator: std.mem.Allocator, start: f64, stop: f64, count: usize): std.ArrayListUnmanaged(f64) ! ContourError;
export fn blur1D(src: &[]f64, dst: []f64, start: usize, stop: usize, step: usize, radius: f64);
export fn blur2(allocator: std.mem.Allocator, data: []f64, width: usize, height: usize, radius: f64): void ! ContourError;
export fn getMarchingCase(caseIdx: u4, outBuf: &mut [2]Segment): usize;
export class Fragment {
    start: i64,
    end: i64,
    ring: std.ArrayListUnmanaged(Point),
}

export fn pointIndex(point: Point, dx: usize): i64;
export fn smoothLinear(ring: &mut Ring, values: &[]f64, dx: usize, dy: usize, value: f64);
export fn stitchSegment(allocator: std.mem.Allocator, fragmentByStart: &mut std.AutoHashMapUnmanaged(i64, *Fragment), fragmentByEnd: &mut std.AutoHashMapUnmanaged(i64, *Fragment), completedRings: &mut std.ArrayListUnmanaged(Ring), seg: Segment, cx: i64, cy: i64, dx: usize): void ! ContourError;
export fn stitchCase(allocator: std.mem.Allocator, fragmentByStart: &mut std.AutoHashMapUnmanaged(i64, *Fragment), fragmentByEnd: &mut std.AutoHashMapUnmanaged(i64, *Fragment), completedRings: &mut std.ArrayListUnmanaged(Ring), caseIdx: u4, cx: i64, cy: i64, dx: usize): void ! ContourError;
export fn bit(flag: bool): u4;
export fn isorings(allocator: std.mem.Allocator, values: &[]f64, dx: usize, dy: usize, value: f64, completedRings: &mut std.ArrayListUnmanaged(Ring)): void ! ContourError;
export class Contours {
    dx: usize,
    dy: usize,
    smooth_enabled: bool,
    threshold_spec: ThresholdSpec,
    fn init(): Contours;
    fn size(_: auto, width: usize, height: usize): &mut Contours;
    fn getSize(): [2]usize;
    fn smooth(_: auto, enabled: bool): &mut Contours;
    fn getSmooth(): bool;
    fn thresholdsCount(_: auto, count: usize): &mut Contours;
    fn thresholdsValues(_: auto, values: &[]f64): &mut Contours;
    fn thresholdsSturges(_: auto): &mut Contours;
    fn contour(allocator: std.mem.Allocator, values: &[]f64, value: f64): ContourMultiPolygon ! ContourError;
    fn compute(allocator: std.mem.Allocator, values: &[]f64): std.ArrayListUnmanaged(ContourMultiPolygon) ! ContourError;
}

export fn transformGeometry(geometry: &mut ContourMultiPolygon, k: u5, offset: f64);
export class DensityContours {
    values: []f64,
    n: usize,
    m: usize,
    k: u5,
    offset: f64,
    pow4k: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn maxDensity(): f64;
    fn contour(allocator: std.mem.Allocator, value: f64): ContourMultiPolygon ! ContourError;
}

export class ContourDensity {
    dx: f64,
    dy: f64,
    r: f64,
    k: u5,
    o: f64,
    n: usize,
    m: usize,
    threshold_spec: ThresholdSpec,
    fn init(): ContourDensity;
    fn recomputeGridDims(_: auto);
    fn size(_: auto, width: f64, height: f64): &mut ContourDensity ! ContourError;
    fn getSize(): [2]f64;
    fn cellSize(_: auto, cell: f64): &mut ContourDensity ! ContourError;
    fn getCellSize(): usize;
    fn bandwidth(_: auto, bw: f64): &mut ContourDensity ! ContourError;
    fn getBandwidth(): f64;
    fn thresholdsCount(_: auto, count: usize): &mut ContourDensity;
    fn thresholdsValues(_: auto, values: &[]f64): &mut ContourDensity;
    fn grid(allocator: std.mem.Allocator, data: &[]DataPoint): []f64 ! ContourError;
    fn contoursFor(allocator: std.mem.Allocator, data: &[]DataPoint): DensityContours ! ContourError;
    fn compute(allocator: std.mem.Allocator, data: &[]DataPoint): std.ArrayListUnmanaged(ContourMultiPolygon) ! ContourError;
}

export fn contours(): Contours;
export fn contourDensity(): ContourDensity;
