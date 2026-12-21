// Source: npm/d3-axis@3.0.1 (https://github.com/d3/d3-axis, ISC) | Upstream LOC: 179 -> CP LOC: 204 (114.0%)
const std = @import("std");

pub const TOP: u8 = 1;
pub const RIGHT: u8 = 2;
pub const BOTTOM: u8 = 3;
pub const LEFT: u8 = 4;
pub const EPSILON: f64 = 1e-6;

/// Continuous or band scale adapter accepted by D3 axes.
pub struct AxisScale {
    pub domain0: f64,
    pub domain1: f64,
    pub range0: f64,
    pub range1: f64,
    pub band_width: f64 = 0.0,
    pub round_enabled: bool = false,

    pub static fn linear(d0: f64, d1: f64, r0: f64, r1: f64): AxisScale {
        return AxisScale { domain0: d0, domain1: d1, range0: r0, range1: r1 };
    }

    pub static fn band(d0: f64, d1: f64, r0: f64, r1: f64, bw: f64, rounded: bool): AxisScale {
        return AxisScale { domain0: d0, domain1: d1, range0: r0, range1: r1, band_width: bw, round_enabled: rounded };
    }

    pub fn apply(x: f64): f64 {
        const span = _.domain1 - _.domain0;
        const t = if (span == 0.0) 0.5 else (x - _.domain0) / span;
        const v = _.range0 + t * (_.range1 - _.range0);
        return if (_.round_enabled) @round(v) else v;
    }

    pub fn copy(): AxisScale { return _; }

    pub fn ticks(allocator: std.mem.Allocator, count: usize): ![]f64 {
        let out: std.ArrayList(f64) = .empty;
        errdefer out.deinit(allocator);
        if (count == 0 || _.domain0 == _.domain1) {
            try out.append(allocator, _.domain0);
            return out.toOwnedSlice(allocator);
        }
        const reverse = _.domain1 < _.domain0;
        const start = if (reverse) _.domain1 else _.domain0;
        const stop = if (reverse) _.domain0 else _.domain1;
        const step = tickStep(start, stop, count);
        if (step <= 0.0 || !std.math.isFinite(step)) {
            try out.append(allocator, _.domain0);
            return out.toOwnedSlice(allocator);
        }
        const idx0: i64 = @intFromFloat(@ceil(start / step));
        const idx1: i64 = @intFromFloat(@floor(stop / step));
        if (idx1 >= idx0) {
            let idx = idx0;
            while (idx <= idx1) {
                const v = @as(f64, @floatFromInt(idx)) * step;
                try out.append(allocator, if (v == 0.0) 0.0 else v);
                idx += 1;
            }
            if (reverse) std.mem.reverse(f64, out.items);
        }
        return out.toOwnedSlice(allocator);
    }
}

fn tickStep(start: f64, stop: f64, count: usize): f64 {
    const raw = (stop - start) / @max(1.0, @as(f64, @floatFromInt(count)));
    const power = @floor(@log10(raw));
    const p10 = std.math.pow(f64, 10.0, power);
    const err = raw / p10;
    const factor: f64 = if (err >= std.math.sqrt(50.0)) 10.0 else if (err >= std.math.sqrt(10.0)) 5.0 else if (err >= std.math.sqrt(2.0)) 2.0 else 1.0;
    return factor * p10;
}

pub fn translateX(allocator: std.mem.Allocator, x: f64): ![]u8 {
    return std.fmt.allocPrint(allocator, "translate({d},0)", .{x});
}

pub fn translateY(allocator: std.mem.Allocator, y: f64): ![]u8 {
    return std.fmt.allocPrint(allocator, "translate(0,{d})", .{y});
}

pub fn centerOffset(sc: AxisScale, off: f64): f64 {
    let o = @max(0.0, sc.band_width - off * 2.0) / 2.0;
    if (sc.round_enabled) o = @round(o);
    return o;
}

/// Rendered geometry and SVG attributes for a single axis tick.
pub struct TickLayout {
    pub value: f64,
    pub position: f64,
    pub transform: []u8,
    pub label: []u8,
    pub line_coord: f64,
    pub text_coord: f64,
    pub dy: string,
}

/// Complete rendered axis layout (domain SVG path, ticks, and typography attributes).
pub struct AxisLayout {
    pub orient: u8,
    pub domain_path: []u8,
    pub ticks: []TickLayout,
    pub coord_axis: string,
    pub text_anchor: string,
    pub fill: string,
    pub font_size: u32,
    pub font_family: string,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.domain_path); }
        for (i of 0.._.ticks.len) {
            unsafe { allocator.free(_.ticks[i].transform); }
            unsafe { allocator.free(_.ticks[i].label); }
        }
        unsafe { allocator.free(_.ticks); }
    }
}

/// D3 Axis generator supporting top, right, bottom, and left orientations.
pub struct Axis {
    pub orient: u8,
    pub scale_val: AxisScale,
    pub tick_count: usize = 10,
    pub tick_values_slice: ([]const f64)? = null,
    pub tick_size_inner: f64 = 6.0,
    pub tick_size_outer: f64 = 6.0,
    pub tick_padding: f64 = 3.0,
    pub offset_val: f64 = 0.5,

    pub static fn init(orient: u8, sc: AxisScale): Axis {
        return Axis { orient: orient, scale_val: sc };
    }

    pub fn setScale(*_, sc: AxisScale): *Axis { _.scale_val = sc; return _; }
    pub fn getScale(): AxisScale { return _.scale_val; }
    pub fn ticks(*_, count: usize): *Axis { _.tick_count = count; return _; }
    pub fn tickValues(*_, vals: ([]const f64)?): *Axis { _.tick_values_slice = vals; return _; }
    pub fn tickSize(*_, sz: f64): *Axis { _.tick_size_inner = sz; _.tick_size_outer = sz; return _; }
    pub fn tickSizeInner(*_, sz: f64): *Axis { _.tick_size_inner = sz; return _; }
    pub fn tickSizeOuter(*_, sz: f64): *Axis { _.tick_size_outer = sz; return _; }
    pub fn tickPadding(*_, pad: f64): *Axis { _.tick_padding = pad; return _; }
    pub fn offset(*_, off: f64): *Axis { _.offset_val = off; return _; }

    pub fn domainPath(allocator: std.mem.Allocator): ![]u8 {
        const k: f64 = if (_.orient == TOP || _.orient == LEFT) -1.0 else 1.0;
        const r0 = _.scale_val.range0 + _.offset_val;
        const r1 = _.scale_val.range1 + _.offset_val;
        if (_.orient == LEFT || _.orient == RIGHT) {
            if (_.tick_size_outer != 0.0) {
                return std.fmt.allocPrint(allocator, "M{d},{d}H{d}V{d}H{d}", .{ k * _.tick_size_outer, r0, _.offset_val, r1, k * _.tick_size_outer });
            }
            return std.fmt.allocPrint(allocator, "M{d},{d}V{d}", .{ _.offset_val, r0, r1 });
        }
        if (_.tick_size_outer != 0.0) {
            return std.fmt.allocPrint(allocator, "M{d},{d}V{d}H{d}V{d}", .{ r0, k * _.tick_size_outer, _.offset_val, r1, k * _.tick_size_outer });
        }
        return std.fmt.allocPrint(allocator, "M{d},{d}H{d}", .{ r0, _.offset_val, r1 });
    }

    pub fn render(allocator: std.mem.Allocator): !AxisLayout {
        const k: f64 = if (_.orient == TOP || _.orient == LEFT) -1.0 else 1.0;
        const is_vert = _.orient == LEFT || _.orient == RIGHT;
        const spacing = @max(_.tick_size_inner, 0.0) + _.tick_padding;
        const dy: string = if (_.orient == TOP) "0em" else if (_.orient == BOTTOM) "0.71em" else "0.32em";
        const anchor: string = if (_.orient == RIGHT) "start" else if (_.orient == LEFT) "end" else "middle";
        const band_off = if (_.scale_val.band_width > 0.0) centerOffset(_.scale_val, _.offset_val) else 0.0;

        let owned_vals: ([]f64)? = null;
        defer if (ov := owned_vals) unsafe { allocator.free(ov); }
        let vals: []const f64 = undefined;
        if (tv := _.tick_values_slice) {
            vals = tv;
        } else {
            const gen = try _.scale_val.ticks(allocator, _.tick_count);
            owned_vals = gen;
            vals = gen;
        }

        const dpath = try _.domainPath(allocator);
        errdefer { unsafe { allocator.free(dpath); } }
        let items = try unsafe { allocator.alloc(TickLayout, vals.len) };
        for (i of 0..vals.len) {
            const pos = _.scale_val.apply(vals[i]) + band_off + _.offset_val;
            const tr = if (is_vert) try translateY(allocator, pos) else try translateX(allocator, pos);
            const lbl = try std.fmt.allocPrint(allocator, "{d}", .{vals[i]});
            items[i] = TickLayout {
                value: vals[i], position: pos, transform: tr, label: lbl,
                line_coord: k * _.tick_size_inner, text_coord: k * spacing, dy: dy,
            };
        }
        return AxisLayout {
            orient: _.orient, domain_path: dpath, ticks: items,
            coord_axis: if (is_vert) "x" else "y", text_anchor: anchor,
            fill: "none", font_size: 10, font_family: "sans-serif",
        };
    }
}

pub fn axisTop(sc: AxisScale): Axis { return Axis.init(TOP, sc); }
pub fn axisRight(sc: AxisScale): Axis { return Axis.init(RIGHT, sc); }
pub fn axisBottom(sc: AxisScale): Axis { return Axis.init(BOTTOM, sc); }
pub fn axisLeft(sc: AxisScale): Axis { return Axis.init(LEFT, sc); }
