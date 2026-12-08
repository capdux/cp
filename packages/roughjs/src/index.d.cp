// Type definitions for CP

import { strEq } from "cap:ascii";
import { Point, LineSeg, OpKind, Op, OpSetType, OpSet, FillStyle, Random, Options, Drawable, PathInfo, lineLength, rotatePoint, rotatePoints, rotateLines, polygonHachureLines, parseSvgPathData } from "./core.cp";
import { EllipseParams, EllipseResult, randOffset, randOffsetWithRange, renderLine, renderLinearPath, renderPolygon, renderRectangle, renderCurve, generateEllipseParams, renderEllipseWithParams, renderEllipse, renderArc, renderSvgPath, solidFillPolygon, patternFillPolygons } from "./renderer.cp";
export fn opsToPath(alloc: std.mem.Allocator, drawing: OpSet, fixed_decimals: i32): ![]u8;
export class RoughGenerator {
    default_options: Options,
    fn init(opts: Options): RoughGenerator;
    fn newSeed(): i64;
    fn resolveOptions(opts: Options?): Options;
    fn line(alloc: std.mem.Allocator, x1: f64, y1: f64, x2: f64, y2: f64, opts: Options?): !Drawable;
    fn rectangle(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, opts: Options?): !Drawable;
    fn ellipse(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, opts: Options?): !Drawable;
    fn circle(alloc: std.mem.Allocator, x: f64, y: f64, diameter: f64, opts: Options?): !Drawable;
    fn linearPath(alloc: std.mem.Allocator, points: &[]Point, opts: Options?): !Drawable;
    fn polygon(alloc: std.mem.Allocator, points: &[]Point, opts: Options?): !Drawable;
    fn arc(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, start: f64, stop: f64, closed: bool, opts: Options?): !Drawable;
    fn curve(alloc: std.mem.Allocator, points: &[]Point, opts: Options?): !Drawable;
    fn path(alloc: std.mem.Allocator, d: &[]u8, opts: Options?): !Drawable;
    fn toPaths(alloc: std.mem.Allocator, drawable: Drawable): ![]PathInfo;
}

export class RoughSVG {
    gen: RoughGenerator,
    fn init(opts: Options): RoughSVG;
    fn draw(alloc: std.mem.Allocator, drawable: Drawable): ![]u8;
    fn line(alloc: std.mem.Allocator, x1: f64, y1: f64, x2: f64, y2: f64, opts: Options?): ![]u8;
    fn rectangle(alloc: std.mem.Allocator, x: f64, y: f64, w: f64, h: f64, opts: Options?): ![]u8;
    fn circle(alloc: std.mem.Allocator, x: f64, y: f64, diameter: f64, opts: Options?): ![]u8;
    fn polygon(alloc: std.mem.Allocator, points: &[]Point, opts: Options?): ![]u8;
    fn path(alloc: std.mem.Allocator, d_str: &[]u8, opts: Options?): ![]u8;
}

