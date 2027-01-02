// CSS Image & Gradient types (port of css/types/image.ts & css/types/functions/*gradient*.ts)
const std = @import("std");
import { ManagedVec } from "cap:col";
import { CSSValue, isFunctionValue, isUrlToken, isStringToken, isIdentToken, isIdentWithValue, parseFunctionArgs, freeFunctionArgs } from "../syntax/parser.cp";
import { asciiEqualsIgnoreCase } from "../syntax/tokenizer.cp";
import { Color, COLOR_TRANSPARENT, parseColorValue, isColorValue } from "./color.cp";
import { PI, deg, isAngle, parseAngle, parseAngleOrNamedSide } from "./angle.cp";
import { LengthPercentage, ZERO_LENGTH, FIFTY_PERCENT, HUNDRED_PERCENT, isLengthPercentage, parseLengthPercentage, getAbsoluteValue } from "./length.cp";

pub enum CSSImageType {
    None,
    Url,
    LinearGradient,
    RadialGradient,
}

pub enum RadialGradientShape {
    Circle,
    Ellipse,
}

pub enum RadialGradientExtent {
    ClosestSide,
    ClosestCorner,
    FarthestSide,
    FarthestCorner,
}

pub struct UnprocessedColorStop {
    pub color: Color,
    pub stop: LengthPercentage?,
}

pub struct ColorStop {
    pub color: Color,
    pub stop: f64,
}

pub struct CSSImageValue {
    pub kind: CSSImageType,
    pub url: []const u8 = "",
    pub owned_url: bool = false,
    pub angle: f64 = PI,
    pub shape: RadialGradientShape = RadialGradientShape.Ellipse,
    pub extent: RadialGradientExtent = RadialGradientExtent.FarthestCorner,
    pub position_x: LengthPercentage = FIFTY_PERCENT,
    pub position_y: LengthPercentage = FIFTY_PERCENT,
    pub has_explicit_size: bool = false,
    pub size_x: LengthPercentage = ZERO_LENGTH,
    pub size_y: LengthPercentage = ZERO_LENGTH,
    pub repeating: bool = false,
    pub stops: ManagedVec<UnprocessedColorStop> = ManagedVec<UnprocessedColorStop>.init(std.heap.page_allocator),

    pub static fn none(): CSSImageValue {
        return CSSImageValue { kind: CSSImageType.None };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_url && _.url.len > 0) {
            unsafe { alloc.free(_.url); }
            _.url = "";
            _.owned_url = false;
        }
        _.stops.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !CSSImageValue {
        let out = CSSImageValue {
            kind: _.kind,
            url: _.url,
            owned_url: false,
            angle: _.angle,
            shape: _.shape,
            extent: _.extent,
            position_x: _.position_x,
            position_y: _.position_y,
            has_explicit_size: _.has_explicit_size,
            size_x: _.size_x,
            size_y: _.size_y,
            repeating: _.repeating,
            stops: ManagedVec<UnprocessedColorStop>.init(alloc),
        };
        out.owned_url = false;
        if (_.url.len > 0) {
            out.url = try unsafe { alloc.dupe(u8, _.url) };
            out.owned_url = true;
        }
        errdefer out.deinit(alloc);
        try out.stops.appendSlice(_.stops.items);
        return out;
    }
}

pub fn parseColorStop(tokens: []const CSSValue): UnprocessedColorStop? {
    if (tokens.len == 0) return null;
    if (!isColorValue(tokens[0])) return null;
    const col = parseColorValue(tokens[0]);
    let stop: LengthPercentage? = null;
    if (tokens.len > 1 && isLengthPercentage(tokens[1])) {
        stop = parseLengthPercentage(tokens[1]);
    }
    return UnprocessedColorStop { color: col, stop: stop };
}

pub fn parseLinearGradient(alloc: std.mem.Allocator, values: []const CSSValue, repeating: bool): !CSSImageValue {
    let args = try parseFunctionArgs(alloc, values);
    defer freeFunctionArgs(alloc, &args);

    let img = CSSImageValue {
        kind: CSSImageType.LinearGradient,
        angle: deg(180.0),
        repeating: repeating,
        stops: ManagedVec<UnprocessedColorStop>.init(alloc),
    };
    errdefer img.deinit(alloc);

    let start_idx: usize = 0;
    if (args.items.len > 0) {
        if (ang := parseAngleOrNamedSide(args.items[0].items.items)) {
            img.angle = ang;
            start_idx = 1;
        }
    }

    let i: usize = start_idx;
    while (i < args.items.len) {
        if (stop := parseColorStop(args.items[i].items.items)) {
            try img.stops.push(stop);
        }
        i += 1;
    }
    return img;
}

pub fn parsePrefixLinearGradient(alloc: std.mem.Allocator, values: []const CSSValue, repeating: bool): !CSSImageValue {
    let args = try parseFunctionArgs(alloc, values);
    defer freeFunctionArgs(alloc, &args);

    let img = CSSImageValue {
        kind: CSSImageType.LinearGradient,
        angle: deg(180.0),
        repeating: repeating,
        stops: ManagedVec<UnprocessedColorStop>.init(alloc),
    };
    errdefer img.deinit(alloc);

    let start_idx: usize = 0;
    if (args.items.len > 0) {
        const first = args.items[0].items.items;
        if (first.len == 1 && isAngle(first[0])) {
            img.angle = deg(90.0) - parseAngle(first[0]);
            start_idx = 1;
        } else if (first.len > 0 && isIdentToken(first[0]) && !isColorValue(first[0])) {
            let horiz: i32 = 0;
            let vert: i32 = 0;
            for (t of first) {
                if (isIdentWithValue(t, "top")) vert = 1;
                if (isIdentWithValue(t, "bottom")) vert = -1;
                if (isIdentWithValue(t, "left")) horiz = -1;
                if (isIdentWithValue(t, "right")) horiz = 1;
            }
            if (horiz == 0 && vert == 1) img.angle = deg(180.0);
            else if (horiz == 0 && vert == -1) img.angle = deg(0.0);
            else if (horiz == -1 && vert == 0) img.angle = deg(90.0);
            else if (horiz == 1 && vert == 0) img.angle = deg(270.0);
            else if (horiz == -1 && vert == 1) img.angle = deg(135.0);
            else if (horiz == 1 && vert == 1) img.angle = deg(225.0);
            else if (horiz == -1 && vert == -1) img.angle = deg(45.0);
            else if (horiz == 1 && vert == -1) img.angle = deg(315.0);
            start_idx = 1;
        }
    }

    let i: usize = start_idx;
    while (i < args.items.len) {
        if (stop := parseColorStop(args.items[i].items.items)) {
            try img.stops.push(stop);
        }
        i += 1;
    }
    return img;
}

pub fn parseRadialGradient(alloc: std.mem.Allocator, values: []const CSSValue, repeating: bool): !CSSImageValue {
    let args = try parseFunctionArgs(alloc, values);
    defer freeFunctionArgs(alloc, &args);

    let img = CSSImageValue {
        kind: CSSImageType.RadialGradient,
        shape: RadialGradientShape.Ellipse,
        extent: RadialGradientExtent.FarthestCorner,
        position_x: FIFTY_PERCENT,
        position_y: FIFTY_PERCENT,
        repeating: repeating,
        stops: ManagedVec<UnprocessedColorStop>.init(alloc),
    };
    errdefer img.deinit(alloc);

    let start_idx: usize = 0;
    if (args.items.len > 0) {
        const first = args.items[0].items.items;
        if (first.len > 0 && !isColorValue(first[0])) {
            start_idx = 1;
            let in_position = false;
            let pos_count: usize = 0;
            let size_count: usize = 0;
            for (tok of first) {
                if (isIdentWithValue(tok, "at")) {
                    in_position = true;
                    continue;
                }
                if (in_position) {
                    const lp = parsePositionToken(tok);
                    if (pos_count == 0) {
                        img.position_x = lp;
                        img.position_y = FIFTY_PERCENT;
                    } else if (pos_count == 1) {
                        img.position_y = lp;
                    }
                    pos_count += 1;
                    continue;
                }
                if (isIdentWithValue(tok, "circle")) {
                    img.shape = RadialGradientShape.Circle;
                } else if (isIdentWithValue(tok, "ellipse")) {
                    img.shape = RadialGradientShape.Ellipse;
                } else if (isIdentWithValue(tok, "closest-side")) {
                    img.extent = RadialGradientExtent.ClosestSide;
                } else if (isIdentWithValue(tok, "closest-corner")) {
                    img.extent = RadialGradientExtent.ClosestCorner;
                } else if (isIdentWithValue(tok, "farthest-side")) {
                    img.extent = RadialGradientExtent.FarthestSide;
                } else if (isIdentWithValue(tok, "farthest-corner")) {
                    img.extent = RadialGradientExtent.FarthestCorner;
                } else if (isLengthPercentage(tok)) {
                    img.has_explicit_size = true;
                    const lp = parseLengthPercentage(tok);
                    if (size_count == 0) {
                        img.size_x = lp;
                        img.size_y = lp;
                    } else if (size_count == 1) {
                        img.size_y = lp;
                    }
                    size_count += 1;
                }
            }
        }
    }

    let i: usize = start_idx;
    while (i < args.items.len) {
        if (stop := parseColorStop(args.items[i].items.items)) {
            try img.stops.push(stop);
        }
        i += 1;
    }
    return img;
}

fn parsePositionToken(tok: CSSValue): LengthPercentage {
    if (isIdentWithValue(tok, "left") || isIdentWithValue(tok, "top")) return ZERO_LENGTH;
    if (isIdentWithValue(tok, "center")) return FIFTY_PERCENT;
    if (isIdentWithValue(tok, "right") || isIdentWithValue(tok, "bottom")) return HUNDRED_PERCENT;
    if (isLengthPercentage(tok)) return parseLengthPercentage(tok);
    return FIFTY_PERCENT;
}

pub fn parseWebkitGradient(alloc: std.mem.Allocator, values: []const CSSValue): !CSSImageValue {
    let args = try parseFunctionArgs(alloc, values);
    defer freeFunctionArgs(alloc, &args);

    let img = CSSImageValue {
        kind: CSSImageType.LinearGradient,
        angle: deg(180.0),
        stops: ManagedVec<UnprocessedColorStop>.init(alloc),
    };
    errdefer img.deinit(alloc);

    if (args.items.len > 0 && args.items[0].items.items.len > 0) {
        if (isIdentWithValue(args.items[0].items.items[0], "radial")) {
            img.kind = CSSImageType.RadialGradient;
        }
    }

    for (arg of args.items) {
        if (arg.items.items.len == 0) continue;
        const tok = arg.items.items[0];
        if (!isFunctionValue(tok)) continue;
        if (asciiEqualsIgnoreCase(tok.name, "from")) {
            if (tok.values.items.len > 0) {
                try img.stops.push(UnprocessedColorStop {
                    color: parseColorValue(tok.values.items[0]),
                    stop: ZERO_LENGTH,
                });
            }
        } else if (asciiEqualsIgnoreCase(tok.name, "to")) {
            if (tok.values.items.len > 0) {
                try img.stops.push(UnprocessedColorStop {
                    color: parseColorValue(tok.values.items[0]),
                    stop: HUNDRED_PERCENT,
                });
            }
        } else if (asciiEqualsIgnoreCase(tok.name, "color-stop")) {
            let sub = try parseFunctionArgs(alloc, tok.values.items);
            defer freeFunctionArgs(alloc, &sub);
            if (sub.items.len >= 2 && sub.items[0].items.items.len > 0 && sub.items[1].items.items.len > 0) {
                const pos_tok = sub.items[0].items.items[0];
                const col_tok = sub.items[1].items.items[0];
                let pct = ZERO_LENGTH;
                if (isLengthPercentage(pos_tok)) {
                    const lp = parseLengthPercentage(pos_tok);
                    pct = if (lp.isPercentage()) lp else LengthPercentage.percent(lp.number * 100.0);
                }
                try img.stops.push(UnprocessedColorStop {
                    color: parseColorValue(col_tok),
                    stop: pct,
                });
            }
        }
    }
    return img;
}

pub fn parseImage(alloc: std.mem.Allocator, val: CSSValue): !CSSImageValue {
    if (isUrlToken(val)) {
        const copy = try unsafe { alloc.dupe(u8, val.token.value) };
        return CSSImageValue {
            kind: CSSImageType.Url,
            url: copy,
            owned_url: true,
        };
    }
    if (isFunctionValue(val)) {
        if (asciiEqualsIgnoreCase(val.name, "url")) {
            for (v of val.values.items) {
                if (isStringToken(v) || isUrlToken(v)) {
                    const copy = try unsafe { alloc.dupe(u8, v.token.value) };
                    return CSSImageValue {
                        kind: CSSImageType.Url,
                        url: copy,
                        owned_url: true,
                    };
                }
            }
            return CSSImageValue.none();
        }
        if (asciiEqualsIgnoreCase(val.name, "linear-gradient")) {
            return try parseLinearGradient(alloc, val.values.items, false);
        }
        if (asciiEqualsIgnoreCase(val.name, "repeating-linear-gradient")) {
            return try parseLinearGradient(alloc, val.values.items, true);
        }
        if (asciiEqualsIgnoreCase(val.name, "-webkit-linear-gradient") || asciiEqualsIgnoreCase(val.name, "-moz-linear-gradient")) {
            return try parsePrefixLinearGradient(alloc, val.values.items, false);
        }
        if (asciiEqualsIgnoreCase(val.name, "-webkit-repeating-linear-gradient")) {
            return try parsePrefixLinearGradient(alloc, val.values.items, true);
        }
        if (asciiEqualsIgnoreCase(val.name, "radial-gradient")) {
            return try parseRadialGradient(alloc, val.values.items, false);
        }
        if (asciiEqualsIgnoreCase(val.name, "repeating-radial-gradient")) {
            return try parseRadialGradient(alloc, val.values.items, true);
        }
        if (asciiEqualsIgnoreCase(val.name, "-webkit-radial-gradient") || asciiEqualsIgnoreCase(val.name, "-moz-radial-gradient")) {
            return try parseRadialGradient(alloc, val.values.items, false);
        }
        if (asciiEqualsIgnoreCase(val.name, "-webkit-gradient")) {
            return try parseWebkitGradient(alloc, val.values.items);
        }
    }
    return CSSImageValue.none();
}

pub fn processColorStops(alloc: std.mem.Allocator, stops: []const UnprocessedColorStop, line_length: f64): !ManagedVec<ColorStop> {
    let out = ManagedVec<ColorStop>.init(alloc);
    errdefer out.deinit();
    if (stops.len == 0) return out;

    let resolved = try unsafe { alloc.alloc(f64?, stops.len) };
    defer { unsafe { alloc.free(resolved); } }

    let i: usize = 0;
    while (i < stops.len) {
        if (st := stops[i].stop) {
            if (st.isPercentage()) {
                resolved[i] = st.number / 100.0;
            } else if (line_length > 0.0) {
                resolved[i] = getAbsoluteValue(st, line_length) / line_length;
            } else {
                resolved[i] = 0.0;
            }
        } else {
            resolved[i] = null;
        }
        i += 1;
    }

    if (resolved[0] == null) resolved[0] = 0.0;
    if (resolved[stops.len - 1] == null) resolved[stops.len - 1] = 1.0;

    // Fill intermediate null stops by linear interpolation
    let idx: usize = 0;
    while (idx < stops.len) {
        if (resolved[idx] == null) {
            const prev_idx = idx - 1;
            const prev_val = resolved[prev_idx] orelse 0.0;
            let next_idx = idx + 1;
            while (next_idx < stops.len && resolved[next_idx] == null) {
                next_idx += 1;
            }
            const next_val = resolved[next_idx] orelse 1.0;
            const span: f64 = (next_idx - prev_idx) as f64;
            let k = idx;
            while (k < next_idx) {
                const step: f64 = (k - prev_idx) as f64;
                resolved[k] = prev_val + (next_val - prev_val) * (step / span);
                k += 1;
            }
            idx = next_idx;
        } else {
            idx += 1;
        }
    }

    let j: usize = 0;
    while (j < stops.len) {
        let pos = resolved[j] orelse 0.0;
        if (pos < 0.0) pos = 0.0;
        if (pos > 1.0) pos = 1.0;
        try out.push(ColorStop { color: stops[j].color, stop: pos });
        j += 1;
    }
    return out;
}

pub struct GradientLine {
    pub line_length: f64,
    pub x0: f64,
    pub x1: f64,
    pub y0: f64,
    pub y1: f64,
}

pub fn calculateGradientDirection(angle: f64, width: f64, height: f64): GradientLine {
    const abs_sin = @abs(@sin(angle));
    const abs_cos = @abs(@cos(angle));
    const line_length = abs_sin * width + abs_cos * height;
    const half_w = width * 0.5;
    const half_h = height * 0.5;
    const dx = @sin(angle) * line_length * 0.5;
    const dy = -@cos(angle) * line_length * 0.5;
    return GradientLine {
        line_length: line_length,
        x0: half_w - dx,
        y0: half_h - dy,
        x1: half_w + dx,
        y1: half_h + dy,
    };
}

pub struct RadialGeometry {
    pub cx: f64,
    pub cy: f64,
    pub rx: f64,
    pub ry: f64,
}

pub fn calculateRadius(img: CSSImageValue, width: f64, height: f64): RadialGeometry {
    const cx = getAbsoluteValue(img.position_x, width);
    const cy = getAbsoluteValue(img.position_y, height);
    if (img.has_explicit_size) {
        const rx = getAbsoluteValue(img.size_x, width);
        const ry = if (img.shape == RadialGradientShape.Circle) rx else getAbsoluteValue(img.size_y, height);
        return RadialGeometry { cx: cx, cy: cy, rx: rx, ry: ry };
    }
    const left_d = cx;
    const right_d = width - cx;
    const top_d = cy;
    const bottom_d = height - cy;
    const min_x = if (left_d < right_d) left_d else right_d;
    const max_x = if (left_d > right_d) left_d else right_d;
    const min_y = if (top_d < bottom_d) top_d else bottom_d;
    const max_y = if (top_d > bottom_d) top_d else bottom_d;

    const sqrt2: f64 = 1.4142135623730951;
    let rx: f64 = 0.0;
    let ry: f64 = 0.0;
    if (img.shape == RadialGradientShape.Circle) {
        const r = switch (img.extent) {
            RadialGradientExtent.ClosestSide => if (min_x < min_y) min_x else min_y,
            RadialGradientExtent.FarthestSide => if (max_x > max_y) max_x else max_y,
            RadialGradientExtent.ClosestCorner => @sqrt(min_x * min_x + min_y * min_y),
            RadialGradientExtent.FarthestCorner => @sqrt(max_x * max_x + max_y * max_y),
        };
        rx = r;
        ry = r;
    } else {
        switch (img.extent) {
            RadialGradientExtent.ClosestSide => {
                rx = min_x;
                ry = min_y;
            },
            RadialGradientExtent.FarthestSide => {
                rx = max_x;
                ry = max_y;
            },
            RadialGradientExtent.ClosestCorner => {
                rx = min_x * sqrt2;
                ry = min_y * sqrt2;
            },
            RadialGradientExtent.FarthestCorner => {
                rx = max_x * sqrt2;
                ry = max_y * sqrt2;
            },
        }
    }
    return RadialGeometry { cx: cx, cy: cy, rx: rx, ry: ry };
}
