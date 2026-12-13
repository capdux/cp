// Type definitions for CP

export trait FloatExt {
    fn floor(): f32;
    fn ceil(): f32;
    fn sqrt(): f32;
    fn abs(): f32;
}

export fn floorF32(v: f32): f32;
export fn ceilF32(v: f32): f32;
export fn sqrtF32(v: f32): f32;
export fn absF32(v: f32): f32;
export class Point {
    x: f32,
    y: f32,
    fn default(): Point;
    fn new(x: f32, y: f32): Point;
    fn fromArray(arr: [2]f32): Point;
    fn fromU8Array(arr: [2]u8): Point;
    fn fromInt(ix: i32, iy: i32): Point;
    fn distanceTo(other: Point): f32;
    fn sub(rhs: Point): Point;
    fn add(rhs: Point): Point;
    fn addAssign(_: auto, other: Point);
    fn subAssign(_: auto, other: Point);
    fn eql(other: Point): bool;
    fn partialCmp(other: Point): i8?;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
}

export fn point(x: f32, y: f32): Point;
export fn lerp(t: f32, p0: Point, p1: Point): Point;
export class Dimensions {
    width: usize,
    height: usize,
    fn eql(other: Dimensions): bool;
}

export class Rasterizer {
    alloc: std.mem.Allocator,
    width: usize,
    height: usize,
    a: std.ArrayList(f32),
    draw_line_fn: DrawLineFn,
    fn new(alloc: std.mem.Allocator, width: usize, height: usize): !Rasterizer;
    fn deinit(_: auto);
    fn reset(_: auto, width: usize, height: usize): !void;
    fn clear(_: auto);
    fn dimensions(): Dimensions;
    fn addAssignA(_: auto, idx_signed: i64, rhs: f32): bool;
    fn drawLine(_: auto, p0: Point, p1: Point);
    fn drawLineScalar(_: auto, raw_p0: Point, raw_p1: Point);
    fn drawQuad(_: auto, p0: Point, p1: Point, p2: Point);
    fn drawCubic(_: auto, p0: Point, p1: Point, p2: Point, p3: Point);
    fn tessellateCubic(_: auto, p0: Point, p1: Point, p2: Point, p3: Point, n: u8);
    fn forEachPixel(comptime Ctx: type, ctx: Ctx, px_fn: (Ctx, usize, f32) => void);
    fn forEachPixel2d(comptime Ctx: type, ctx: Ctx, px_fn: (Ctx, u32, u32, f32) => void);
    fn toAlphaSlice(alloc: std.mem.Allocator): ![]f32;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
}

export fn optimalDrawLineFn(): DrawLineFn;
