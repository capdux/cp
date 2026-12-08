import { isSpace, isDigit, strEq } from "cap:ascii";
const std = @import("std");

pub struct Point {
    pub x: f64,
    pub y: f64,

    pub static fn init(x: f64, y: f64): Point {
        return Point{ .x = x, .y = y };
    }
}

pub struct LineSeg {
    pub p1: Point,
    pub p2: Point,

    pub static fn init(p1: Point, p2: Point): LineSeg {
        return LineSeg{ .p1 = p1, .p2 = p2 };
    }
}

pub enum OpKind {
    move,
    bcurveTo,
    lineTo,
}

pub struct Op {
    pub op: OpKind,
    pub data: [6]f64 = .{ 0, 0, 0, 0, 0, 0 },
    pub len: u8 = 0,

    pub static fn move(x: f64, y: f64): Op {
        return Op{ .op = OpKind.move, .data = .{ x, y, 0, 0, 0, 0 }, .len = 2 };
    }
    pub static fn lineTo(x: f64, y: f64): Op {
        return Op{ .op = OpKind.lineTo, .data = .{ x, y, 0, 0, 0, 0 }, .len = 2 };
    }
    pub static fn bcurveTo(cp1x: f64, cp1y: f64, cp2x: f64, cp2y: f64, x: f64, y: f64): Op {
        return Op{ .op = OpKind.bcurveTo, .data = .{ cp1x, cp1y, cp2x, cp2y, x, y }, .len = 6 };
    }
}

pub enum OpSetType {
    path,
    fillPath,
    fillSketch,
}

pub struct OpSet {
    pub kind: OpSetType,
    pub ops: []Op,
    pub size: Point? = null,
    pub path: []const u8 = "",
}

pub enum FillStyle {
    hachure,
    solid,
    zigzag,
    cross_hatch,
    dots,
    dashed,
    zigzag_line,

    pub static fn fromString(s: []const u8): FillStyle {
        if (strEq(s, "solid")) return FillStyle.solid;
        if (strEq(s, "zigzag")) return FillStyle.zigzag;
        if (strEq(s, "cross-hatch")) return FillStyle.cross_hatch;
        if (strEq(s, "dots")) return FillStyle.dots;
        if (strEq(s, "dashed")) return FillStyle.dashed;
        if (strEq(s, "zigzag-line")) return FillStyle.zigzag_line;
        return FillStyle.hachure;
    }
}

pub struct Random {
    pub seed: i64,

    pub static fn init(seed: i64): Random {
        return Random{ .seed = if (seed == 0) 1337 else seed };
    }

    pub fn next(*_): f64 {
        const mod_v: i64 = 2147483647;
        const next_s = @mod(_.seed *% 48271, mod_v);
        _.seed = if (next_s <= 0) next_s + mod_v else next_s;
        return @as(f64, @floatFromInt(_.seed)) / 2147483648.0;
    }
}

pub struct Options {
    pub max_randomness_offset: f64 = 2.0,
    pub roughness: f64 = 1.0,
    pub bowing: f64 = 1.0,
    pub stroke: []const u8 = "#000",
    pub stroke_width: f64 = 1.0,
    pub curve_tightness: f64 = 0.0,
    pub curve_fitting: f64 = 0.95,
    pub curve_step_count: usize = 9,
    pub fill: []const u8 = "",
    pub fill_style: FillStyle = FillStyle.hachure,
    pub fill_weight: f64 = -1.0,
    pub hachure_angle: f64 = -41.0,
    pub hachure_gap: f64 = -1.0,
    pub dash_offset: f64 = -1.0,
    pub dash_gap: f64 = -1.0,
    pub zigzag_offset: f64 = -1.0,
    pub seed: i64 = 1,
    pub disable_multi_stroke: bool = false,
    pub disable_multi_stroke_fill: bool = false,
    pub preserve_vertices: bool = false,
    pub fill_shape_roughness_gain: f64 = 0.8,
    pub fixed_decimal_place_digits: i32 = -1,
    pub prng: Random = Random{ .seed = 1 },

    pub static fn copyWithSeed(src: Options, new_seed: i64): Options {
        return Options{
            .max_randomness_offset = src.max_randomness_offset,
            .roughness = src.roughness,
            .bowing = src.bowing,
            .stroke = src.stroke,
            .stroke_width = src.stroke_width,
            .curve_tightness = src.curve_tightness,
            .curve_fitting = src.curve_fitting,
            .curve_step_count = src.curve_step_count,
            .fill = src.fill,
            .fill_style = src.fill_style,
            .fill_weight = src.fill_weight,
            .hachure_angle = src.hachure_angle,
            .hachure_gap = src.hachure_gap,
            .dash_offset = src.dash_offset,
            .dash_gap = src.dash_gap,
            .zigzag_offset = src.zigzag_offset,
            .seed = new_seed,
            .disable_multi_stroke = src.disable_multi_stroke,
            .disable_multi_stroke_fill = src.disable_multi_stroke_fill,
            .preserve_vertices = src.preserve_vertices,
            .fill_shape_roughness_gain = src.fill_shape_roughness_gain,
            .fixed_decimal_place_digits = src.fixed_decimal_place_digits,
            .prng = Random.init(new_seed),
        };
    }

    pub fn cloneAlterSeed(): Options {
        return Options.copyWithSeed(_.*, _.seed + 1);
    }

    pub fn nextRand(*_): f64 {
        return _.prng.next();
    }
}

pub struct Drawable {
    pub shape: []const u8,
    pub sets: []OpSet,
    pub options: Options,
}

pub struct PathInfo {
    pub d: []const u8,
    pub stroke: []const u8,
    pub stroke_width: f64,
    pub fill: []const u8,
}

pub fn lineLength(seg: LineSeg): f64 {
    const dx = seg.p1.x - seg.p2.x;
    const dy = seg.p1.y - seg.p2.y;
    return @sqrt(dx * dx + dy * dy);
}

pub fn rotatePoint(p: Point, center: Point, degrees: f64): Point {
    const rad = (std.math.pi / 180.0) * degrees;
    const cos_a = @cos(rad);
    const sin_a = @sin(rad);
    const dx = p.x - center.x;
    const dy = p.y - center.y;
    return Point{
        .x = dx * cos_a - dy * sin_a + center.x,
        .y = dx * sin_a + dy * cos_a + center.y,
    };
}

pub fn rotatePoints(alloc: std.mem.Allocator, pts: []const Point, center: Point, degrees: f64): ![]Point {
    let out = try alloc.alloc(Point, pts.len);
    for (i of 0..pts.len) {
        out[i] = rotatePoint(pts[i], center, degrees);
    }
    return out;
}

pub fn rotateLines(alloc: std.mem.Allocator, lines: []const LineSeg, center: Point, degrees: f64): ![]LineSeg {
    let out = try alloc.alloc(LineSeg, lines.len);
    for (i of 0..lines.len) {
        out[i] = LineSeg{
            .p1 = rotatePoint(lines[i].p1, center, degrees),
            .p2 = rotatePoint(lines[i].p2, center, degrees),
        };
    }
    return out;
}

struct EdgeEntry {
    ymin: f64,
    ymax: f64,
    x: f64,
    islope: f64,
}

fn edgeLess(_: void, a: EdgeEntry, b: EdgeEntry): bool {
    if (a.ymin < b.ymin) return true;
    if (a.ymin > b.ymin) return false;
    if (a.x < b.x) return true;
    if (a.x > b.x) return false;
    return a.ymax < b.ymax;
}

fn activeLess(_: void, a: EdgeEntry, b: EdgeEntry): bool {
    return a.x < b.x;
}

pub fn polygonHachureLines(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: Options): ![]LineSeg {
    const angle = o.hachure_angle + 90.0;
    let gap = o.hachure_gap;
    if (gap < 0.0) gap = o.stroke_width * 4.0;
    gap = @max(gap, 0.5);

    const origin = Point.init(0.0, 0.0);
    let edges: std.ArrayList(EdgeEntry) = .empty;
    defer edges.deinit(alloc);

    for (poly of polygon_list) {
        if (poly.len < 3) continue;
        const rot = try rotatePoints(alloc, poly, origin, angle);
        defer alloc.free(rot);
        for (i of 0..rot.len) {
            const ui: usize = @intCast(i);
            const p1 = rot[ui];
            const p2 = rot[if (ui + 1 < rot.len) ui + 1 else 0];
            if (@abs(p1.y - p2.y) < 1e-6) continue;
            const ymin = @min(p1.y, p2.y);
            const ymax = @max(p1.y, p2.y);
            const x_at_min = if (p1.y < p2.y) p1.x else p2.x;
            const islope = (p2.x - p1.x) / (p2.y - p1.y);
            try edges.append(alloc, EdgeEntry{ .ymin = ymin, .ymax = ymax, .x = x_at_min, .islope = islope });
        }
    }

    if (edges.items.len == 0) return &.{};
    std.mem.sort(EdgeEntry, edges.items, {}, edgeLess);

    let y = edges.items[0].ymin;
    let max_y = edges.items[0].ymax;
    for (e of edges.items) {
        if (e.ymax > max_y) max_y = e.ymax;
    }

    let raw_lines: std.ArrayList(LineSeg) = .empty;
    defer raw_lines.deinit(alloc);
    let active: std.ArrayList(EdgeEntry) = .empty;
    defer active.deinit(alloc);

    let edge_idx: usize = 0;
    while (y <= max_y + 1e-6) {
        while (edge_idx < edges.items.len and edges.items[edge_idx].ymin <= y) {
            let e = edges.items[edge_idx];
            e.x = e.x + (y - e.ymin) * e.islope;
            try active.append(alloc, e);
            edge_idx += 1;
        }
        let write_i: usize = 0;
        for (i of 0..active.items.len) {
            if (active.items[i].ymax > y) {
                active.items[write_i] = active.items[i];
                write_i += 1;
            }
        }
        active.items.len = write_i;

        if (active.items.len >= 2) {
            std.mem.sort(EdgeEntry, active.items, {}, activeLess);
            let k: usize = 0;
            while (k + 1 < active.items.len) {
                const x1 = active.items[k].x;
                const x2 = active.items[k + 1].x;
                if (@abs(x2 - x1) > 1e-4) {
                    try raw_lines.append(alloc, LineSeg.init(Point.init(x1, y), Point.init(x2, y)));
                }
                k += 2;
            }
        }
        y += gap;
        for (i of 0..active.items.len) {
            active.items[i].x += gap * active.items[i].islope;
        }
    }

    return rotateLines(alloc, raw_lines.items, origin, -angle);
}

pub struct SvgPathCmd {
    pub cmd: u8,
    pub args: [6]f64 = .{ 0, 0, 0, 0, 0, 0 },
    pub count: u8 = 0,
}

fn isPathCmdChar(c: u8): bool {
    return switch (c) {
        'M', 'm', 'L', 'l', 'H', 'h', 'V', 'v', 'C', 'c', 'Q', 'q', 'Z', 'z' => true,
        else => false,
    };
}

fn parseNextFloat(src: []const u8, pos: *usize): f64? {
    while (pos.* < src.len and (isSpace(src[pos.*]) or src[pos.*] == ',')) pos.* += 1;
    if (pos.* >= src.len) return null;
    if (isPathCmdChar(src[pos.*])) return null;
    const start = pos.*;
    if (src[pos.*] == '+' or src[pos.*] == '-') pos.* += 1;
    let has_digit = false;
    while (pos.* < src.len and isDigit(src[pos.*])) { pos.* += 1; has_digit = true; }
    if (pos.* < src.len and src[pos.*] == '.') {
        pos.* += 1;
        while (pos.* < src.len and isDigit(src[pos.*])) { pos.* += 1; has_digit = true; }
    }
    if (!has_digit) { pos.* = start; return null; }
    if (pos.* < src.len and (src[pos.*] == 'e' or src[pos.*] == 'E')) {
        pos.* += 1;
        if (pos.* < src.len and (src[pos.*] == '+' or src[pos.*] == '-')) pos.* += 1;
        while (pos.* < src.len and isDigit(src[pos.*])) pos.* += 1;
    }
    return std.fmt.parseFloat(f64, src[start..pos.*]) catch null;
}

pub fn parseSvgPathData(alloc: std.mem.Allocator, d: []const u8): ![]SvgPathCmd {
    let cmds: std.ArrayList(SvgPathCmd) = .empty;
    let pos: usize = 0;
    let cur_cmd: u8 = 0;
    while (pos < d.len) {
        while (pos < d.len and (isSpace(d[pos]) or d[pos] == ',')) pos += 1;
        if (pos >= d.len) break;
        if (isPathCmdChar(d[pos])) {
            cur_cmd = d[pos];
            pos += 1;
            if (cur_cmd == 'Z' or cur_cmd == 'z') {
                try cmds.append(alloc, SvgPathCmd{ .cmd = cur_cmd, .count = 0 });
                continue;
            }
        }
        if (cur_cmd == 0) break;
        const need: u8 = switch (cur_cmd) {
            'H', 'h', 'V', 'v' => 1,
            'M', 'm', 'L', 'l' => 2,
            'Q', 'q' => 4,
            'C', 'c' => 6,
            else => 0,
        };
        if (need == 0) break;
        let entry = SvgPathCmd{ .cmd = cur_cmd, .count = need };
        let ok = true;
        for (k of 0..need) {
            const v = parseNextFloat(d, &pos);
            if (v == null) { ok = false; break; }
            entry.args[k] = v.?;
        }
        if (!ok) break;
        try cmds.append(alloc, entry);
        if (cur_cmd == 'M') cur_cmd = 'L'
        else if (cur_cmd == 'm') cur_cmd = 'l';
    }
    return cmds.toOwnedSlice(alloc);
}
