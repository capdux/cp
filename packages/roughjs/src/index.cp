// Source: npm/roughjs@4.6.6 (https://github.com/pshihn/rough, MIT) | Upstream LOC: 1311 -> CP LOC: 1155 (88.1%)
import { strEq } from "cap:ascii";
import {
    Point,
    LineSeg,
    OpKind,
    Op,
    OpSetType,
    OpSet,
    FillStyle,
    Random,
    Options,
    Drawable,
    PathInfo,
    lineLength,
    rotatePoint,
    rotatePoints,
    rotateLines,
    polygonHachureLines,
    parseSvgPathData,
} from "./core.cp";
import {
    EllipseParams,
    EllipseResult,
    randOffset,
    randOffsetWithRange,
    renderLine,
    renderLinearPath,
    renderPolygon,
    renderRectangle,
    renderCurve,
    generateEllipseParams,
    renderEllipseWithParams,
    renderEllipse,
    renderArc,
    renderSvgPath,
    solidFillPolygon,
    patternFillPolygons,
} from "./renderer.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const RoughPoint = Point;
pub const RoughLineSeg = LineSeg;
pub const RoughOpKind = OpKind;
pub const RoughOp = Op;
pub const RoughOpSetType = OpSetType;
pub const RoughOpSet = OpSet;
pub const RoughFillStyle = FillStyle;
pub const RoughRandom = Random;
pub const RoughOptions = Options;
pub const RoughDrawable = Drawable;
pub const RoughPathInfo = PathInfo;

pub fn opsToPath(alloc: std.mem.Allocator, drawing: OpSet, fixed_decimals: i32): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (item of drawing.ops) {
        const d = item.data;
        switch (item.op) {
            .move => {
                if (fixed_decimals >= 0) {
                    const s = try std.fmt.allocPrint(alloc, "M{d:.2} {d:.2} ", .{ d[0], d[1] });
                    defer { unsafe { alloc.free(s); } }
                    try out.appendSlice(s);
                } else {
                    const s = try std.fmt.allocPrint(alloc, "M{d:.3} {d:.3} ", .{ d[0], d[1] });
                    defer { unsafe { alloc.free(s); } }
                    try out.appendSlice(s);
                }
            },
            .lineTo => {
                const s = try std.fmt.allocPrint(alloc, "L{d:.3} {d:.3} ", .{ d[0], d[1] });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(s);
            },
            .bcurveTo => {
                const s = try std.fmt.allocPrint(
                    alloc,
                    "C{d:.3} {d:.3}, {d:.3} {d:.3}, {d:.3} {d:.3} ",
                    .{ d[0], d[1], d[2], d[3], d[4], d[5] },
                );
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(s);
            },
        }
    }
    return out.toOwnedSlice();
}

pub struct RoughGenerator {
    pub default_options: Options,

    pub static fn init(opts: Options): RoughGenerator {
        return RoughGenerator{ .default_options = Options.copyWithSeed(opts, opts.seed) };
    }

    pub static fn newSeed(): i64 {
        return 48271;
    }

    fn resolveOptions(opts: Options?): Options {
        const base = opts orelse _.default_options;
        return Options.copyWithSeed(base, base.seed);
    }

    pub fn line(alloc: std.mem.Allocator, x1: f64, y1: f64, x2: f64, y2: f64, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets = try unsafe { alloc.alloc(OpSet, 1) };
        sets[0] = try renderLine(alloc, x1, y1, x2, y2, &o);
        return Drawable{ .shape = "line", .sets = sets, .options = o };
    }

    pub fn rectangle(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets: std.ArrayList(OpSet) = .empty;
        const outline = try renderRectangle(alloc, x, y, width, height, &o);
        if (o.fill.len > 0 and !strEq(o.fill, "none")) {
            const pts: [4]Point = .{
                Point.init(x, y),
                Point.init(x + width, y),
                Point.init(x + width, y + height),
                Point.init(x, y + height),
            };
            const polys: [1][]const Point = .{ &pts };
            try sets.append(alloc, try patternFillPolygons(alloc, &polys, &o));
        }
        if (!strEq(o.stroke, "none")) {
            try sets.append(alloc, outline);
        } else {
            unsafe { alloc.free(outline.ops); }
        }
        return Drawable{ .shape = "rectangle", .sets = try sets.toOwnedSlice(alloc), .options = o };
    }

    pub fn ellipse(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets: std.ArrayList(OpSet) = .empty;
        const params = generateEllipseParams(width, height, &o);
        const res = try renderEllipseWithParams(alloc, x, y, &o, params);
        defer { unsafe { alloc.free(res.estimated_points); } }
        if (o.fill.len > 0 and !strEq(o.fill, "none")) {
            const polys: [1][]const Point = .{ res.estimated_points };
            try sets.append(alloc, try patternFillPolygons(alloc, &polys, &o));
        }
        if (!strEq(o.stroke, "none")) {
            try sets.append(alloc, res.opset);
        } else {
            unsafe { alloc.free(res.opset.ops); }
        }
        return Drawable{ .shape = "ellipse", .sets = try sets.toOwnedSlice(alloc), .options = o };
    }

    pub fn circle(alloc: std.mem.Allocator, x: f64, y: f64, diameter: f64, opts: Options?): !Drawable {
        let d = try _.ellipse(alloc, x, y, diameter, diameter, opts);
        d.shape = "circle";
        return d;
    }

    pub fn linearPath(alloc: std.mem.Allocator, points: []const Point, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets = try unsafe { alloc.alloc(OpSet, 1) };
        sets[0] = try renderLinearPath(alloc, points, false, &o);
        return Drawable{ .shape = "linearPath", .sets = sets, .options = o };
    }

    pub fn polygon(alloc: std.mem.Allocator, points: []const Point, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets: std.ArrayList(OpSet) = .empty;
        const outline = try renderPolygon(alloc, points, &o);
        if (o.fill.len > 0 and !strEq(o.fill, "none")) {
            const polys: [1][]const Point = .{ points };
            try sets.append(alloc, try patternFillPolygons(alloc, &polys, &o));
        }
        if (!strEq(o.stroke, "none")) {
            try sets.append(alloc, outline);
        } else {
            unsafe { alloc.free(outline.ops); }
        }
        return Drawable{ .shape = "polygon", .sets = try sets.toOwnedSlice(alloc), .options = o };
    }

    pub fn arc(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, start: f64, stop: f64, closed: bool, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets = try unsafe { alloc.alloc(OpSet, 1) };
        sets[0] = try renderArc(alloc, x, y, width, height, start, stop, closed, true, &o);
        return Drawable{ .shape = "arc", .sets = sets, .options = o };
    }

    pub fn curve(alloc: std.mem.Allocator, points: []const Point, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets = try unsafe { alloc.alloc(OpSet, 1) };
        sets[0] = try renderCurve(alloc, points, &o);
        return Drawable{ .shape = "curve", .sets = sets, .options = o };
    }

    pub fn path(alloc: std.mem.Allocator, d: []const u8, opts: Options?): !Drawable {
        let o = _.resolveOptions(opts);
        let sets = try unsafe { alloc.alloc(OpSet, 1) };
        sets[0] = try renderSvgPath(alloc, d, &o);
        return Drawable{ .shape = "path", .sets = sets, .options = o };
    }

    pub fn toPaths(alloc: std.mem.Allocator, drawable: Drawable): ![]PathInfo {
        let out: std.ArrayList(PathInfo) = .empty;
        const o = drawable.options;
        for (set of drawable.sets) {
            const d_str = try opsToPath(alloc, set, o.fixed_decimal_place_digits);
            switch (set.kind) {
                .path => try out.append(alloc, PathInfo{
                    .d = d_str,
                    .stroke = o.stroke,
                    .stroke_width = o.stroke_width,
                    .fill = "none",
                }),
                .fillPath => try out.append(alloc, PathInfo{
                    .d = d_str,
                    .stroke = "none",
                    .stroke_width = 0.0,
                    .fill = o.fill,
                }),
                .fillSketch => {
                    const fw = if (o.fill_weight < 0.0) o.stroke_width / 2.0 else o.fill_weight;
                    try out.append(alloc, PathInfo{
                        .d = d_str,
                        .stroke = o.fill,
                        .stroke_width = fw,
                        .fill = "none",
                    });
                },
            }
        }
        return out.toOwnedSlice(alloc);
    }
}

pub struct RoughSVG {
    pub gen: RoughGenerator,

    pub static fn init(opts: Options): RoughSVG {
        return RoughSVG{ .gen = RoughGenerator.init(opts) };
    }

    pub fn draw(alloc: std.mem.Allocator, drawable: Drawable): ![]u8 {
        const paths = try _.gen.toPaths(alloc, drawable);
        defer { unsafe { alloc.free(paths); } }
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("<g>");
        for (p of paths) {
            const elem = try std.fmt.allocPrint(
                alloc,
                "<path d=\"{s}\" fill=\"{s}\" stroke=\"{s}\" stroke-width=\"{d:.2}\" />",
                .{ p.d, p.fill, p.stroke, p.stroke_width },
            );
            defer { unsafe { alloc.free(elem); } }
            try out.appendSlice(elem);
            unsafe { alloc.free(p.d); }
        }
        try out.appendSlice("</g>");
        return out.toOwnedSlice();
    }

    pub fn line(alloc: std.mem.Allocator, x1: f64, y1: f64, x2: f64, y2: f64, opts: Options?): ![]u8 {
        const d = try _.gen.line(alloc, x1, y1, x2, y2, opts);
        return _.draw(alloc, d);
    }

    pub fn rectangle(alloc: std.mem.Allocator, x: f64, y: f64, w: f64, h: f64, opts: Options?): ![]u8 {
        const d = try _.gen.rectangle(alloc, x, y, w, h, opts);
        return _.draw(alloc, d);
    }

    pub fn circle(alloc: std.mem.Allocator, x: f64, y: f64, diameter: f64, opts: Options?): ![]u8 {
        const d = try _.gen.circle(alloc, x, y, diameter, opts);
        return _.draw(alloc, d);
    }

    pub fn polygon(alloc: std.mem.Allocator, points: []const Point, opts: Options?): ![]u8 {
        const d = try _.gen.polygon(alloc, points, opts);
        return _.draw(alloc, d);
    }

    pub fn path(alloc: std.mem.Allocator, d_str: []const u8, opts: Options?): ![]u8 {
        const d = try _.gen.path(alloc, d_str, opts);
        return _.draw(alloc, d);
    }
}
