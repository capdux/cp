// Type definitions for CP

export class AxisScale {
    domain0: f64,
    domain1: f64,
    range0: f64,
    range1: f64,
    band_width: f64,
    round_enabled: bool,
    fn linear(d0: f64, d1: f64, r0: f64, r1: f64): AxisScale;
    fn band(d0: f64, d1: f64, r0: f64, r1: f64, bw: f64, rounded: bool): AxisScale;
    fn apply(x: f64): f64;
    fn copy(): AxisScale;
    fn ticks(allocator: std.mem.Allocator, count: usize): ![]f64;
}

export fn tickStep(start: f64, stop: f64, count: usize): f64;
export fn translateX(allocator: std.mem.Allocator, x: f64): ![]u8;
export fn translateY(allocator: std.mem.Allocator, y: f64): ![]u8;
export fn centerOffset(sc: AxisScale, off: f64): f64;
export class TickLayout {
    value: f64,
    position: f64,
    transform: []u8,
    label: []u8,
    line_coord: f64,
    text_coord: f64,
    dy: string,
}

export class AxisLayout {
    orient: u8,
    domain_path: []u8,
    ticks: []TickLayout,
    coord_axis: string,
    text_anchor: string,
    fill: string,
    font_size: u32,
    font_family: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Axis {
    orient: u8,
    scale_val: AxisScale,
    tick_count: usize,
    tick_values_slice: (&[]f64)?,
    tick_size_inner: f64,
    tick_size_outer: f64,
    tick_padding: f64,
    offset_val: f64,
    fn init(orient: u8, sc: AxisScale): Axis;
    fn setScale(_: auto, sc: AxisScale): &mut Axis;
    fn getScale(): AxisScale;
    fn ticks(_: auto, count: usize): &mut Axis;
    fn tickValues(_: auto, vals: (&[]f64)?): &mut Axis;
    fn tickSize(_: auto, sz: f64): &mut Axis;
    fn tickSizeInner(_: auto, sz: f64): &mut Axis;
    fn tickSizeOuter(_: auto, sz: f64): &mut Axis;
    fn tickPadding(_: auto, pad: f64): &mut Axis;
    fn offset(_: auto, off: f64): &mut Axis;
    fn domainPath(allocator: std.mem.Allocator): ![]u8;
    fn render(allocator: std.mem.Allocator): !AxisLayout;
}

export fn axisTop(sc: AxisScale): Axis;
export fn axisRight(sc: AxisScale): Axis;
export fn axisBottom(sc: AxisScale): Axis;
export fn axisLeft(sc: AxisScale): Axis;
