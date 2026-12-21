// SVG `transform` Attribute Parser, 2D Affine Matrix Engine & `convertTransform`/`applyTransforms`
// Ported from svgo@4.1.0 plugins/_transforms.js, plugins/convertTransform.js & plugins/applyTransforms.js

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace, isAlpha, isDigit } from "cap:ascii";
import { roundFloat, formatCompactFloat, PathData, PathItem, parsePathData, stringifyPathData, convertPathToAbsolute, StringifyPathOptions } from "./path_parser.cp";
import { XastDoc, NO_NODE } from "./xast.cp";

pub enum TransformKind {
    Matrix,
    Translate,
    Scale,
    Rotate,
    SkewX,
    SkewY,
}

pub struct TransformItem {
    pub kind: TransformKind,
    pub data: [6]f64 = [ 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 ],
    pub len: u8 = 0,

    pub fn name(): []const u8 {
        switch (_.kind) {
            .Matrix => return "matrix",
            .Translate => return "translate",
            .Scale => return "scale",
            .Rotate => return "rotate",
            .SkewX => return "skewX",
            .SkewY => return "skewY",
        }
    }
}

pub struct Matrix2D {
    pub a: f64 = 1.0,
    pub b: f64 = 0.0,
    pub c: f64 = 0.0,
    pub d: f64 = 1.0,
    pub e: f64 = 0.0,
    pub f: f64 = 0.0,

    pub static fn identity(): Matrix2D {
        return Matrix2D{ a: 1.0, b: 0.0, c: 0.0, d: 1.0, e: 0.0, f: 0.0 };
    }

    pub static fn fromArray(m: [6]f64): Matrix2D {
        return Matrix2D{ a: m[0], b: m[1], c: m[2], d: m[3], e: m[4], f: m[5] };
    }

    pub fn toArray(): [6]f64 {
        const arr: [6]f64 = [ _.a, _.b, _.c, _.d, _.e, _.f ];
        return arr;
    }

    pub fn multiply(other: Matrix2D): Matrix2D {
        return Matrix2D{
            a: _.a * other.a + _.c * other.b,
            b: _.b * other.a + _.d * other.b,
            c: _.a * other.c + _.c * other.d,
            d: _.b * other.c + _.d * other.d,
            e: _.a * other.e + _.c * other.f + _.e,
            f: _.b * other.e + _.d * other.f + _.f,
        };
    }

    pub fn determinant(): f64 {
        return _.a * _.d - _.b * _.c;
    }

    pub fn isIdentity(eps: f64): bool {
        return @abs(_.a - 1.0) <= eps &&
            @abs(_.b) <= eps &&
            @abs(_.c) <= eps &&
            @abs(_.d - 1.0) <= eps &&
            @abs(_.e) <= eps &&
            @abs(_.f) <= eps;
    }

    pub fn transformX(x: f64, y: f64): f64 {
        return _.a * x + _.c * y + _.e;
    }

    pub fn transformY(x: f64, y: f64): f64 {
        return _.b * x + _.d * y + _.f;
    }

    pub fn scaleFactor(): f64 {
        const det = @abs(_.determinant());
        if (det == 0.0) return 0.0;
        return @sqrt(det);
    }
}

pub struct ConvertTransformParams {
    pub convert_to_shorts: bool = true,
    pub deg_precision: i32 = 3,
    pub float_precision: i32 = 3,
    pub transform_precision: i32 = 5,
    pub matrix_to_transform: bool = true,
    pub short_translate: bool = true,
    pub short_scale: bool = true,
    pub short_rotate: bool = true,
    pub remove_useless: bool = true,
    pub collapse_into_one: bool = true,
    pub leading_zero: bool = true,
    pub negative_extra_space: bool = false,
}

fn degToRad(deg: f64): f64 {
    return deg * std.math.pi / 180.0;
}

fn radToDeg(rad: f64): f64 {
    return rad * 180.0 / std.math.pi;
}

/// Converts a single `TransformItem` to its equivalent `Matrix2D`.
pub fn transformToMatrix(item: TransformItem): Matrix2D {
    switch (item.kind) {
        .Matrix => {
            if (item.len >= 6) {
                return Matrix2D.fromArray(item.data);
            }
            return Matrix2D.identity();
        },
        .Translate => {
            const tx = if (item.len >= 1) item.data[0] else 0.0;
            const ty = if (item.len >= 2) item.data[1] else 0.0;
            return Matrix2D{ a: 1.0, b: 0.0, c: 0.0, d: 1.0, e: tx, f: ty };
        },
        .Scale => {
            const sx = if (item.len >= 1) item.data[0] else 1.0;
            const sy = if (item.len >= 2) item.data[1] else sx;
            return Matrix2D{ a: sx, b: 0.0, c: 0.0, d: sy, e: 0.0, f: 0.0 };
        },
        .Rotate => {
            const deg = if (item.len >= 1) item.data[0] else 0.0;
            const rad = degToRad(deg);
            const cos_a = @cos(rad);
            const sin_a = @sin(rad);
            if (item.len >= 3) {
                const cx = item.data[1];
                const cy = item.data[2];
                const t1 = Matrix2D{ a: 1.0, b: 0.0, c: 0.0, d: 1.0, e: cx, f: cy };
                const r = Matrix2D{ a: cos_a, b: sin_a, c: -sin_a, d: cos_a, e: 0.0, f: 0.0 };
                const t2 = Matrix2D{ a: 1.0, b: 0.0, c: 0.0, d: 1.0, e: -cx, f: -cy };
                return t1.multiply(r).multiply(t2);
            }
            return Matrix2D{ a: cos_a, b: sin_a, c: -sin_a, d: cos_a, e: 0.0, f: 0.0 };
        },
        .SkewX => {
            const deg = if (item.len >= 1) item.data[0] else 0.0;
            return Matrix2D{ a: 1.0, b: 0.0, c: @tan(degToRad(deg)), d: 1.0, e: 0.0, f: 0.0 };
        },
        .SkewY => {
            const deg = if (item.len >= 1) item.data[0] else 0.0;
            return Matrix2D{ a: 1.0, b: @tan(degToRad(deg)), c: 0.0, d: 1.0, e: 0.0, f: 0.0 };
        },
    }
}

/// Multiplies a list of SVG transforms left-to-right into a single `Matrix2D`.
pub fn transformsMultiply(items: []const TransformItem): Matrix2D {
    let m = Matrix2D.identity();
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        m = m.multiply(transformToMatrix(items[i]));
    }
    return m;
}

/// Parses an SVG `transform` attribute string into a list of `TransformItem`s.
pub fn transform2js(alloc: std.mem.Allocator, input: []const u8): std.ArrayListUnmanaged(TransformItem)! {
    let out: std.ArrayListUnmanaged(TransformItem) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        while (i < input.len && (isSpace(input[i]) || input[i] == ',')) : (i += 1) {}
        if (i >= input.len) break;

        // Read transform function name
        const name_start = i;
        while (i < input.len && isAlpha(input[i])) : (i += 1) {}
        const fn_name = input[name_start..i];
        if (fn_name.len == 0) break;

        while (i < input.len && isSpace(input[i])) : (i += 1) {}
        if (i >= input.len || input[i] != '(') break;
        i += 1; // skip '('

        const args_start = i;
        while (i < input.len && input[i] != ')') : (i += 1) {}
        const args_str = input[args_start..i];
        if (i < input.len && input[i] == ')') i += 1;

        let kind: TransformKind = .Matrix;
        if (std.mem.eql(u8, fn_name, "matrix")) {
            kind = .Matrix;
        } else if (std.mem.eql(u8, fn_name, "translate")) {
            kind = .Translate;
        } else if (std.mem.eql(u8, fn_name, "scale")) {
            kind = .Scale;
        } else if (std.mem.eql(u8, fn_name, "rotate")) {
            kind = .Rotate;
        } else if (std.mem.eql(u8, fn_name, "skewX")) {
            kind = .SkewX;
        } else if (std.mem.eql(u8, fn_name, "skewY")) {
            kind = .SkewY;
        } else {
            continue;
        }

        let item = TransformItem{ kind: kind, len: 0 };
        let p: usize = 0;
        while (p < args_str.len && item.len < 6) {
            while (p < args_str.len && (isSpace(args_str[p]) || args_str[p] == ',')) : (p += 1) {}
            if (p >= args_str.len) break;
            const num_start = p;
            if (args_str[p] == '+' || args_str[p] == '-') p += 1;
            while (p < args_str.len && (isDigit(args_str[p]) || args_str[p] == '.')) : (p += 1) {}
            if (p < args_str.len && (args_str[p] == 'e' || args_str[p] == 'E')) {
                p += 1;
                if (p < args_str.len && (args_str[p] == '+' || args_str[p] == '-')) p += 1;
                while (p < args_str.len && isDigit(args_str[p])) : (p += 1) {}
            }
            if (p == num_start) break;
            const val = std.fmt.parseFloat(f64, args_str[num_start..p]) catch break;
            item.data[item.len] = val;
            item.len += 1;
        }

        if (item.len > 0) {
            try out.append(alloc, item);
        }
    }

    return out;
}

/// Decomposes a `Matrix2D` into a compact sequence of SVG transform primitives (translate/rotate/scale/skewX/skewY).
pub fn matrixToTransform(
    alloc: std.mem.Allocator,
    m: Matrix2D,
    params: ConvertTransformParams,
): std.ArrayListUnmanaged(TransformItem)! {
    let out: std.ArrayListUnmanaged(TransformItem) = .empty;
    errdefer out.deinit(alloc);

    const eps: f64 = std.math.pow(f64, 10.0, -@as(f64, @floatFromInt(params.transform_precision)));
    if (m.isIdentity(eps)) {
        return out;
    }

    // Pure translation
    if (@abs(m.a - 1.0) <= eps && @abs(m.b) <= eps && @abs(m.c) <= eps && @abs(m.d - 1.0) <= eps) {
        let t = TransformItem{ kind: .Translate, len: 2 };
        t.data[0] = m.e;
        t.data[1] = m.f;
        try out.append(alloc, t);
        return out;
    }

    // Pure scale (with optional translation)
    if (@abs(m.b) <= eps && @abs(m.c) <= eps) {
        if (@abs(m.e) > eps || @abs(m.f) > eps) {
            let t = TransformItem{ kind: .Translate, len: 2 };
            t.data[0] = m.e;
            t.data[1] = m.f;
            try out.append(alloc, t);
        }
        let s = TransformItem{ kind: .Scale, len: 2 };
        s.data[0] = m.a;
        s.data[1] = m.d;
        try out.append(alloc, s);
        return out;
    }

    // QR decomposition: T * R * S * SkewX
    const det = m.determinant();
    if (@abs(det) <= 1e-12) {
        let mi = TransformItem{ kind: .Matrix, data: m.toArray(), len: 6 };
        try out.append(alloc, mi);
        return out;
    }

    // Translation
    if (@abs(m.e) > eps || @abs(m.f) > eps) {
        let t = TransformItem{ kind: .Translate, len: 2 };
        t.data[0] = m.e;
        t.data[1] = m.f;
        try out.append(alloc, t);
    }

    const r1 = @sqrt(m.a * m.a + m.b * m.b);
    if (r1 > eps) {
        const angle = radToDeg(std.math.atan2(m.b, m.a));
        if (@abs(angle) > eps) {
            let rot = TransformItem{ kind: .Rotate, len: 1 };
            rot.data[0] = angle;
            try out.append(alloc, rot);
        }
        const sx = r1;
        const sy = det / r1;
        const shear = (m.a * m.c + m.b * m.d) / det;
        if (@abs(shear) > eps) {
            let sk = TransformItem{ kind: .SkewX, len: 1 };
            sk.data[0] = radToDeg(std.math.atan(shear));
            try out.append(alloc, sk);
        }
        if (@abs(sx - 1.0) > eps || @abs(sy - 1.0) > eps) {
            let sc = TransformItem{ kind: .Scale, len: 2 };
            sc.data[0] = sx;
            sc.data[1] = sy;
            try out.append(alloc, sc);
        }
    } else {
        let mi = TransformItem{ kind: .Matrix, data: m.toArray(), len: 6 };
        try out.append(alloc, mi);
    }

    return out;
}

/// Simplifies individual transform items (e.g. `translate(10, 0)` -> `translate(10)`, `scale(2, 2)` -> `scale(2)`, removes identity).
pub fn simplifyTransforms(
    alloc: std.mem.Allocator,
    items: []const TransformItem,
    params: ConvertTransformParams,
): std.ArrayListUnmanaged(TransformItem)! {
    let out: std.ArrayListUnmanaged(TransformItem) = .empty;
    errdefer out.deinit(alloc);

    const eps: f64 = std.math.pow(f64, 10.0, -@as(f64, @floatFromInt(params.float_precision)));

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        let it = items[i];
        switch (it.kind) {
            .Translate => {
                const tx = roundFloat(it.data[0], params.float_precision);
                const ty = if (it.len >= 2) roundFloat(it.data[1], params.float_precision) else 0.0;
                if (params.remove_useless && @abs(tx) <= eps && @abs(ty) <= eps) continue;
                it.data[0] = tx;
                if (params.short_translate && @abs(ty) <= eps) {
                    it.len = 1;
                } else {
                    it.data[1] = ty;
                    it.len = 2;
                }
            },
            .Scale => {
                const sx = roundFloat(it.data[0], params.transform_precision);
                const sy = if (it.len >= 2) roundFloat(it.data[1], params.transform_precision) else sx;
                if (params.remove_useless && @abs(sx - 1.0) <= eps && @abs(sy - 1.0) <= eps) continue;
                it.data[0] = sx;
                if (params.short_scale && @abs(sx - sy) <= eps) {
                    it.len = 1;
                } else {
                    it.data[1] = sy;
                    it.len = 2;
                }
            },
            .Rotate => {
                let deg = roundFloat(it.data[0], params.deg_precision);
                while (deg > 180.0) deg -= 360.0;
                while (deg <= -180.0) deg += 360.0;
                if (params.remove_useless && @abs(deg) <= eps) continue;
                it.data[0] = deg;
                if (params.short_rotate && it.len >= 3 &&
                    @abs(it.data[1]) <= eps && @abs(it.data[2]) <= eps)
                {
                    it.len = 1;
                }
            },
            .SkewX, .SkewY => {
                const deg = roundFloat(it.data[0], params.deg_precision);
                if (params.remove_useless && @abs(deg) <= eps) continue;
                it.data[0] = deg;
                it.len = 1;
            },
            .Matrix => {
                const m = Matrix2D.fromArray(it.data);
                if (params.remove_useless && m.isIdentity(eps)) continue;
            },
        }
        try out.append(alloc, it);
    }
    return out;
}

/// Stringifies a list of `TransformItem`s back to a compact SVG `transform` attribute value.
pub fn js2transform(
    alloc: std.mem.Allocator,
    items: []const TransformItem,
    params: ConvertTransformParams,
): []u8! {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0) try out.appendByte(' ');
        const it = items[i];
        try out.appendSlice(it.name());
        try out.appendByte('(');

        let k: u8 = 0;
        while (k < it.len) : (k += 1) {
            const prec = switch (it.kind) {
                .Rotate, .SkewX, .SkewY => if (k == 0) params.deg_precision else params.float_precision,
                .Scale => params.transform_precision,
                .Matrix => if (k < 4) params.transform_precision else params.float_precision,
                .Translate => params.float_precision,
            };
            const num_s = try formatCompactFloat(alloc, it.data[k], prec, params.leading_zero);
            defer { unsafe { alloc.free(num_s); } }
            if (k > 0) {
                if (!(params.negative_extra_space && num_s.len > 0 && num_s[0] == '-')) {
                    try out.appendByte(' ');
                }
            }
            try out.appendSlice(num_s);
        }

        try out.appendByte(')');
    }
    return out.toOwnedSlice();
}

/// Optimizes an SVG `transform` attribute string and returns the shortest representation.
pub fn optimizeTransformString(
    alloc: std.mem.Allocator,
    transform_str: []const u8,
    params: ConvertTransformParams,
): []u8! {
    let parsed = try transform2js(alloc, transform_str);
    defer parsed.deinit(alloc);
    if (parsed.items.len == 0) return try unsafe { alloc.dupe(u8, "") };

    // Candidate 1: simplified original list
    let simp1 = try simplifyTransforms(alloc, parsed.items, params);
    defer simp1.deinit(alloc);
    const str1 = try js2transform(alloc, simp1.items, params);
    errdefer { unsafe { alloc.free(str1); } }

    if (!params.collapse_into_one && !params.matrix_to_transform) {
        return str1;
    }

    // Candidate 2: collapsed matrix decomposed back to transforms
    const combined = transformsMultiply(parsed.items);
    let decomp = try matrixToTransform(alloc, combined, params);
    defer decomp.deinit(alloc);
    let simp2 = try simplifyTransforms(alloc, decomp.items, params);
    defer simp2.deinit(alloc);
    const str2 = try js2transform(alloc, simp2.items, params);
    defer { unsafe { alloc.free(str2); } }

    // Candidate 3: single matrix(...)
    let mat_arr: [1]TransformItem = [
        TransformItem{ kind: .Matrix, data: combined.toArray(), len: 6 },
    ];
    let simp3 = try simplifyTransforms(alloc, mat_arr[0..1], params);
    defer simp3.deinit(alloc);
    const str3 = try js2transform(alloc, simp3.items, params);
    defer { unsafe { alloc.free(str3); } }

    // Pick shortest among str1, str2, str3
    let best: []const u8 = str1;
    let best_is_str1 = true;
    if (str2.len < best.len) {
        best = str2;
        best_is_str1 = false;
    }
    if (str3.len < best.len) {
        best = str3;
        best_is_str1 = false;
    }

    if (best_is_str1) {
        return str1;
    }
    const result = try unsafe { alloc.dupe(u8, best) };
    unsafe { alloc.free(str1); }
    return result;
}

/// Runs the `convertTransform` plugin across all elements in `doc`.
pub fn runConvertTransform(alloc: std.mem.Allocator, doc: *XastDoc, params: ConvertTransformParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    const transform_attrs_arr: [3][]const u8 = [ "transform", "gradientTransform", "patternTransform" ];
    const transform_attrs: []const []const u8 = &transform_attrs_arr;

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        let a: usize = 0;
        while (a < transform_attrs.len) : (a += 1) {
            const aname = transform_attrs[a];
            if (tval := doc.getAttr(nid, aname)) {
                const optimized = try optimizeTransformString(alloc, tval, params);
                defer { unsafe { alloc.free(optimized); } }
                if (optimized.len == 0) {
                    * = doc.removeAttr(nid, aname);
                } else {
                    try doc.setAttr(nid, aname, optimized);
                }
            }
        }
    }
}

/// Applies a 2D affine matrix to an SVG `PathData` sequence (returns new absolute `PathData`).
pub fn applyMatrixToPathData(alloc: std.mem.Allocator, items: []const PathItem, m: Matrix2D): PathData! {
    let abs_data = try convertPathToAbsolute(alloc, items);
    defer abs_data.deinit(alloc);

    let out = PathData.init();
    errdefer out.deinit(alloc);

    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;

    let i: usize = 0;
    while (i < abs_data.items.items.len) : (i += 1) {
        const it = abs_data.items.items[i];
        const cmd = it.command;
        if (cmd == 'M') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            start_x = cur_x;
            start_y = cur_y;
            try out.append(alloc, PathItem.init2('M', m.transformX(cur_x, cur_y), m.transformY(cur_x, cur_y)));
        } else if (cmd == 'L') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            try out.append(alloc, PathItem.init2('L', m.transformX(cur_x, cur_y), m.transformY(cur_x, cur_y)));
        } else if (cmd == 'H') {
            cur_x = it.args[0];
            try out.append(alloc, PathItem.init2('L', m.transformX(cur_x, cur_y), m.transformY(cur_x, cur_y)));
        } else if (cmd == 'V') {
            cur_y = it.args[0];
            try out.append(alloc, PathItem.init2('L', m.transformX(cur_x, cur_y), m.transformY(cur_x, cur_y)));
        } else if (cmd == 'C') {
            const x1 = m.transformX(it.args[0], it.args[1]);
            const y1 = m.transformY(it.args[0], it.args[1]);
            const x2 = m.transformX(it.args[2], it.args[3]);
            const y2 = m.transformY(it.args[2], it.args[3]);
            cur_x = it.args[4];
            cur_y = it.args[5];
            const ex = m.transformX(cur_x, cur_y);
            const ey = m.transformY(cur_x, cur_y);
            try out.append(alloc, PathItem.init6('C', x1, y1, x2, y2, ex, ey));
        } else if (cmd == 'S') {
            const x2 = m.transformX(it.args[0], it.args[1]);
            const y2 = m.transformY(it.args[0], it.args[1]);
            cur_x = it.args[2];
            cur_y = it.args[3];
            const ex = m.transformX(cur_x, cur_y);
            const ey = m.transformY(cur_x, cur_y);
            try out.append(alloc, PathItem.init4('S', x2, y2, ex, ey));
        } else if (cmd == 'Q') {
            const x1 = m.transformX(it.args[0], it.args[1]);
            const y1 = m.transformY(it.args[0], it.args[1]);
            cur_x = it.args[2];
            cur_y = it.args[3];
            const ex = m.transformX(cur_x, cur_y);
            const ey = m.transformY(cur_x, cur_y);
            try out.append(alloc, PathItem.init4('Q', x1, y1, ex, ey));
        } else if (cmd == 'T') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            try out.append(alloc, PathItem.init2('T', m.transformX(cur_x, cur_y), m.transformY(cur_x, cur_y)));
        } else if (cmd == 'A') {
            // Transform ellipse radii & rotation via linear part of matrix
            const rx = it.args[0];
            const ry = it.args[1];
            const rot_rad = degToRad(it.args[2]);
            const cos_r = @cos(rot_rad);
            const sin_r = @sin(rot_rad);

            // Ellipse axes transformed by linear part
            const ax = m.a * (rx * cos_r) + m.c * (rx * sin_r);
            const ay = m.b * (rx * cos_r) + m.d * (rx * sin_r);
            const bx = m.a * (-ry * sin_r) + m.c * (ry * cos_r);
            const by = m.b * (-ry * sin_r) + m.d * (ry * cos_r);

            const new_rx = @sqrt(ax * ax + ay * ay);
            const new_ry = @sqrt(bx * bx + by * by);
            const new_rot = radToDeg(std.math.atan2(ay, ax));
            const det = m.determinant();
            const new_sweep: f64 = if (det < 0.0) (if (it.args[4] != 0.0) 0.0 else 1.0) else it.args[4];

            cur_x = it.args[5];
            cur_y = it.args[6];
            const ex = m.transformX(cur_x, cur_y);
            const ey = m.transformY(cur_x, cur_y);
            try out.append(alloc, PathItem.init7('A', new_rx, new_ry, new_rot, it.args[3], new_sweep, ex, ey));
        } else if (cmd == 'Z') {
            cur_x = start_x;
            cur_y = start_y;
            try out.append(alloc, PathItem.init0('Z'));
        }
    }

    return out;
}

/// Applies `transform` attribute directly into `d` on `<path>` elements when safe.
pub fn runApplyTransforms(alloc: std.mem.Allocator, doc: *XastDoc, float_precision: i32): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "path")) continue;

        const d_val = node.getAttr("d") orelse continue;
        const t_val = node.getAttr("transform") orelse continue;
        if (node.hasAttr("id") || node.hasAttr("clip-path") || node.hasAttr("mask") || node.hasAttr("filter")) {
            continue;
        }
        // Skip if fill/stroke references url(#...)
        if (fill := node.getAttr("fill")) {
            if (std.mem.indexOf(u8, fill, "url(") != null) continue;
        }
        if (stroke := node.getAttr("stroke")) {
            if (std.mem.indexOf(u8, stroke, "url(") != null) continue;
        }

        let t_items = try transform2js(alloc, t_val);
        defer t_items.deinit(alloc);
        if (t_items.items.len == 0) continue;

        const m = transformsMultiply(t_items.items);
        let parsed = try parsePathData(alloc, d_val);
        defer parsed.deinit(alloc);
        if (parsed.len() == 0) continue;

        let transformed = try applyMatrixToPathData(alloc, parsed.items.items, m);
        defer transformed.deinit(alloc);

        const str_opts = StringifyPathOptions{ float_precision: float_precision };
        const new_d = try stringifyPathData(alloc, transformed.items.items, str_opts);
        defer { unsafe { alloc.free(new_d); } }

        try doc.setAttr(nid, "d", new_d);
        * = doc.removeAttr(nid, "transform");
    }
}

// ============================================================================
// Extended Matrix Operations, SVD Decomposition & Gradient Transform Application
// ============================================================================

/// Returns the inverse of `m`, or `null` if singular (determinant ~ 0).
pub fn invertMatrix(m: Matrix2D): Matrix2D? {
    const det = m.determinant();
    if (@abs(det) < 1e-12) return null;
    const inv_d = 1.0 / det;
    return Matrix2D{
        a: m.d * inv_d,
        b: -m.b * inv_d,
        c: -m.c * inv_d,
        d: m.a * inv_d,
        e: (m.c * m.f - m.d * m.e) * inv_d,
        f: (m.b * m.e - m.a * m.f) * inv_d,
    };
}

/// Returns true if `m` represents a uniform isotropic scaling + rotation/translation (no shear/anisotropy).
pub fn isUniformScaleMatrix(m: Matrix2D, eps: f64): bool {
    const col1_sq = m.a * m.a + m.b * m.b;
    const col2_sq = m.c * m.c + m.d * m.d;
    const dot = m.a * m.c + m.b * m.d;
    return @abs(col1_sq - col2_sq) <= eps && @abs(dot) <= eps;
}

/// Returns true if `m` is a pure translation (identity linear part).
pub fn isPureTranslation(m: Matrix2D, eps: f64): bool {
    return @abs(m.a - 1.0) <= eps &&
        @abs(m.b) <= eps &&
        @abs(m.c) <= eps &&
        @abs(m.d - 1.0) <= eps;
}

/// Composes a translation matrix `translate(tx, ty)`.
pub fn makeTranslateMatrix(tx: f64, ty: f64): Matrix2D {
    return Matrix2D{ a: 1.0, b: 0.0, c: 0.0, d: 1.0, e: tx, f: ty };
}

/// Composes a scale matrix `scale(sx, sy)`.
pub fn makeScaleMatrix(sx: f64, sy: f64): Matrix2D {
    return Matrix2D{ a: sx, b: 0.0, c: 0.0, d: sy, e: 0.0, f: 0.0 };
}

/// Composes a rotation matrix `rotate(deg)` around the origin.
pub fn makeRotateMatrix(deg: f64): Matrix2D {
    const rad = degToRad(deg);
    const cos_a = @cos(rad);
    const sin_a = @sin(rad);
    return Matrix2D{ a: cos_a, b: sin_a, c: -sin_a, d: cos_a, e: 0.0, f: 0.0 };
}

/// Decomposes a `Matrix2D` via polar/SVD factorization (`translate -> rotate(u) -> scale -> rotate(v)`).
pub fn matrixToTransformSVD(
    alloc: std.mem.Allocator,
    m: Matrix2D,
    params: ConvertTransformParams,
): std.ArrayListUnmanaged(TransformItem)! {
    let out: std.ArrayListUnmanaged(TransformItem) = .empty;
    errdefer out.deinit(alloc);

    const eps: f64 = std.math.pow(f64, 10.0, -@as(f64, @floatFromInt(params.transform_precision)));
    if (m.isIdentity(eps)) return out;

    if (@abs(m.e) > eps || @abs(m.f) > eps) {
        let t = TransformItem{ kind: .Translate, len: 2 };
        t.data[0] = m.e;
        t.data[1] = m.f;
        try out.append(alloc, t);
    }

    const e_val = (m.a + m.d) * 0.5;
    const f_val = (m.a - m.d) * 0.5;
    const g_val = (m.c + m.b) * 0.5;
    const h_val = (m.c - m.b) * 0.5;

    const q = @sqrt(e_val * e_val + h_val * h_val);
    const r = @sqrt(f_val * f_val + g_val * g_val);

    const sx = q + r;
    const sy = q - r;

    const a1 = std.math.atan2(g_val, f_val);
    const a2 = std.math.atan2(h_val, e_val);
    const theta = radToDeg((a2 - a1) * 0.5);
    const phi = radToDeg((a2 + a1) * 0.5);

    if (@abs(phi) > eps) {
        let r1 = TransformItem{ kind: .Rotate, len: 1 };
        r1.data[0] = -phi;
        try out.append(alloc, r1);
    }
    if (@abs(sx - 1.0) > eps || @abs(sy - 1.0) > eps) {
        let sc = TransformItem{ kind: .Scale, len: 2 };
        sc.data[0] = sx;
        sc.data[1] = sy;
        try out.append(alloc, sc);
    }
    if (@abs(theta) > eps) {
        let r2 = TransformItem{ kind: .Rotate, len: 1 };
        r2.data[0] = -theta;
        try out.append(alloc, r2);
    }

    return out;
}

/// Applies a pure translation matrix directly to a `<rect>`, `<circle>`, or `<line>` element.
pub fn applyTranslationToBasicShape(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    nid: usize,
    tx: f64,
    ty: f64,
    precision: i32,
): bool! {
    const is_rect = std.mem.eql(u8, doc.getNode(nid).name, "rect");
    const is_circ = std.mem.eql(u8, doc.getNode(nid).name, "circle") || std.mem.eql(u8, doc.getNode(nid).name, "ellipse");
    const is_line = std.mem.eql(u8, doc.getNode(nid).name, "line");

    if (is_rect) {
        const x = std.fmt.parseFloat(f64, doc.getAttr(nid, "x") orelse "0") catch return false;
        const y = std.fmt.parseFloat(f64, doc.getAttr(nid, "y") orelse "0") catch return false;
        const nx = try formatCompactFloat(alloc, x + tx, precision, true);
        defer { unsafe { alloc.free(nx); } }
        const ny = try formatCompactFloat(alloc, y + ty, precision, true);
        defer { unsafe { alloc.free(ny); } }
        try doc.setAttr(nid, "x", nx);
        try doc.setAttr(nid, "y", ny);
        return true;
    }
    if (is_circ) {
        const cx = std.fmt.parseFloat(f64, doc.getAttr(nid, "cx") orelse "0") catch return false;
        const cy = std.fmt.parseFloat(f64, doc.getAttr(nid, "cy") orelse "0") catch return false;
        const ncx = try formatCompactFloat(alloc, cx + tx, precision, true);
        defer { unsafe { alloc.free(ncx); } }
        const ncy = try formatCompactFloat(alloc, cy + ty, precision, true);
        defer { unsafe { alloc.free(ncy); } }
        try doc.setAttr(nid, "cx", ncx);
        try doc.setAttr(nid, "cy", ncy);
        return true;
    }
    if (is_line) {
        const x1 = std.fmt.parseFloat(f64, doc.getAttr(nid, "x1") orelse "0") catch return false;
        const y1 = std.fmt.parseFloat(f64, doc.getAttr(nid, "y1") orelse "0") catch return false;
        const x2 = std.fmt.parseFloat(f64, doc.getAttr(nid, "x2") orelse "0") catch return false;
        const y2 = std.fmt.parseFloat(f64, doc.getAttr(nid, "y2") orelse "0") catch return false;
        const nx1 = try formatCompactFloat(alloc, x1 + tx, precision, true);
        defer { unsafe { alloc.free(nx1); } }
        const ny1 = try formatCompactFloat(alloc, y1 + ty, precision, true);
        defer { unsafe { alloc.free(ny1); } }
        const nx2 = try formatCompactFloat(alloc, x2 + tx, precision, true);
        defer { unsafe { alloc.free(nx2); } }
        const ny2 = try formatCompactFloat(alloc, y2 + ty, precision, true);
        defer { unsafe { alloc.free(ny2); } }
        try doc.setAttr(nid, "x1", nx1);
        try doc.setAttr(nid, "y1", ny1);
        try doc.setAttr(nid, "x2", nx2);
        try doc.setAttr(nid, "y2", ny2);
        return true;
    }
    return false;
}

