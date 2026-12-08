// Core primitives for embla-carousel@8.6.0: math helpers, Vector1D, Limit, Counter,
// PercentOfView, Alignment, Axis, NodeRect, Options, and EventHandler.

const std = @import("std");

pub const VERSION: []const u8 = "8.6.0";

pub fn mathAbs(n: f64): f64 {
    return @abs(n);
}

pub fn mathSign(n: f64): f64 {
    if (n > 0.0) return 1.0;
    if (n < 0.0) return -1.0;
    return 0.0;
}

pub fn deltaAbs(value_b: f64, value_a: f64): f64 {
    return mathAbs(value_b - value_a);
}

pub fn factorAbs(value_b: f64, value_a: f64): f64 {
    if (value_b == 0.0 || value_a == 0.0) return 0.0;
    if (mathAbs(value_b) <= mathAbs(value_a)) return 0.0;
    const diff = deltaAbs(mathAbs(value_b), mathAbs(value_a));
    return mathAbs(diff / value_b);
}

pub fn roundToTwoDecimals(num: f64): f64 {
    return @round(num * 100.0) / 100.0;
}

/// 1D mutable scalar vector used for location, target, and offset tracking.
pub struct Vector1D {
    pub value: f64 = 0.0;

    pub static fn init(initial_value: f64): Vector1D {
        return Vector1D{ value: initial_value };
    }

    pub fn get(): f64 {
        return _.value;
    }

    pub fn set(*_, v: f64) {
        _.value = v;
    }

    pub fn add(*_, v: f64) {
        _.value += v;
    }

    pub fn subtract(*_, v: f64) {
        _.value -= v;
    }
}

/// Closed numeric interval `[min, max]` with clamping, boundary queries, and offset removal.
pub struct Limit {
    pub min: f64 = 0.0;
    pub max: f64 = 0.0;
    pub length: f64 = 0.0;

    pub static fn init(min_val: f64, max_val: f64): Limit {
        return Limit{
            min: min_val,
            max: max_val,
            length: mathAbs(min_val - max_val),
        };
    }

    pub fn reachedMin(n: f64): bool {
        return n < _.min;
    }

    pub fn reachedMax(n: f64): bool {
        return n > _.max;
    }

    pub fn reachedAny(n: f64): bool {
        return _.reachedMin(n) || _.reachedMax(n);
    }

    pub fn constrain(n: f64): f64 {
        if (!_.reachedAny(n)) return n;
        return if (_.reachedMin(n)) _.min else _.max;
    }

    pub fn removeOffset(n: f64): f64 {
        if (_.length == 0.0) return n;
        return n - _.length * @ceil((n - _.max) / _.length);
    }
}

/// Bounded or looping integer index counter (used for selected/previous scroll snap indices).
pub struct Counter {
    pub max: i64 = 0;
    pub start: i64 = 0;
    pub loop: bool = false;
    pub counter: i64 = 0;

    pub static fn init(max_idx: i64, start_idx: i64, loop_mode: bool): Counter {
        let c = Counter{
            max: if (max_idx < 0) 0 else max_idx,
            start: start_idx,
            loop: loop_mode,
            counter: 0,
        };
        c.counter = c.withinLimit(start_idx);
        return c;
    }

    pub fn withinLimit(n: i64): i64 {
        if (_.max <= 0) return 0;
        if (!_.loop) {
            if (n < 0) return 0;
            if (n > _.max) return _.max;
            return n;
        }
        const range = _.max + 1;
        const m = @rem(n, range);
        return if (m < 0) m + range else m;
    }

    pub fn get(): i64 {
        return _.counter;
    }

    pub fn set(*_, n: i64) {
        _.counter = _.withinLimit(n);
    }

    pub fn add(*_, n: i64) {
        _.set(_.counter + n);
    }

    pub fn clone(): Counter {
        return Counter.init(_.max, _.counter, _.loop);
    }
}

pub struct PercentOfView {
    pub view_size: f64 = 0.0;

    pub static fn init(view_size: f64): PercentOfView {
        return PercentOfView{ view_size: view_size };
    }

    pub fn measure(n: f64): f64 {
        return _.view_size * (n / 100.0);
    }
}

pub enum AlignmentMode {
    Start = 0,
    Center = 1,
    End = 2,
}

pub struct Alignment {
    pub mode: AlignmentMode = AlignmentMode.Center;
    pub view_size: f64 = 0.0;

    pub static fn init(mode: AlignmentMode, view_size: f64): Alignment {
        return Alignment{ mode: mode, view_size: view_size };
    }

    pub fn measure(slide_size: f64): f64 {
        return switch (_.mode) {
            AlignmentMode.Start => 0.0,
            AlignmentMode.Center => (_.view_size - slide_size) / 2.0,
            AlignmentMode.End => _.view_size - slide_size,
        };
    }
}

pub enum AxisOption {
    X = 0,
    Y = 1,
}

pub enum AxisDirection {
    LTR = 0,
    RTL = 1,
}

pub struct NodeRect {
    pub top: f64 = 0.0;
    pub right: f64 = 0.0;
    pub bottom: f64 = 0.0;
    pub left: f64 = 0.0;
    pub width: f64 = 0.0;
    pub height: f64 = 0.0;

    pub static fn fromBox(x: f64, y: f64, w: f64, h: f64): NodeRect {
        return NodeRect{
            top: y,
            right: x + w,
            bottom: y + h,
            left: x,
            width: w,
            height: h,
        };
    }
}

pub struct Axis {
    pub scroll: AxisOption = AxisOption.X;
    pub cross: AxisOption = AxisOption.Y;
    pub direction_sign: f64 = 1.0;
    pub is_rtl: bool = false;

    pub static fn init(axis: AxisOption, dir: AxisDirection): Axis {
        const is_y = axis == AxisOption.Y;
        const rtl = !is_y && dir == AxisDirection.RTL;
        return Axis{
            scroll: axis,
            cross: if (is_y) AxisOption.X else AxisOption.Y,
            direction_sign: if (rtl) -1.0 else 1.0,
            is_rtl: rtl,
        };
    }

    pub fn measureSize(rect: NodeRect): f64 {
        return if (_.scroll == AxisOption.X) rect.width else rect.height;
    }

    pub fn startEdge(rect: NodeRect): f64 {
        if (_.scroll == AxisOption.Y) return rect.top;
        return if (_.is_rtl) rect.right else rect.left;
    }

    pub fn endEdge(rect: NodeRect): f64 {
        if (_.scroll == AxisOption.Y) return rect.bottom;
        return if (_.is_rtl) rect.left else rect.right;
    }

    pub fn direction(n: f64): f64 {
        return n * _.direction_sign;
    }
}

pub enum ScrollContainMode {
    None = 0,
    TrimSnaps = 1,
    KeepSnaps = 2,
}

pub enum SlidesToScrollMode {
    Fixed = 0,
    Auto = 1,
}

pub struct EmblaOptions {
    pub active: bool = true;
    pub align_mode: AlignmentMode = AlignmentMode.Center;
    pub axis: AxisOption = AxisOption.X;
    pub contain_scroll: ScrollContainMode = ScrollContainMode.TrimSnaps;
    pub direction: AxisDirection = AxisDirection.LTR;
    pub slides_to_scroll_mode: SlidesToScrollMode = SlidesToScrollMode.Fixed;
    pub slides_to_scroll: usize = 1;
    pub drag_free: bool = false;
    pub drag_threshold: f64 = 10.0;
    pub in_view_threshold: f64 = 0.0;
    pub loop: bool = false;
    pub skip_snaps: bool = false;
    pub duration: f64 = 25.0;
    pub start_index: i64 = 0;
    pub watch_drag: bool = true;
    pub watch_resize: bool = true;
    pub watch_slides: bool = true;
    pub watch_focus: bool = true;
}

pub enum EmblaEventType {
    Init = 0,
    ReInit = 1,
    Destroy = 2,
    Select = 3,
    Scroll = 4,
    Settle = 5,
    Resize = 6,
    SlidesInView = 7,
    SlidesChanged = 8,
    PointerDown = 9,
    PointerUp = 10,
}

pub struct EventLogEntry {
    pub event: EmblaEventType = EmblaEventType.Init;
    pub selected_snap: usize = 0;
}

pub struct EventHandler {
    pub history: std.ArrayList(EventLogEntry) = std.ArrayList(EventLogEntry).empty;
    pub listener_counts: [11]usize = [0; 11];

    pub static fn init(): EventHandler {
        return EventHandler{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.history.deinit(allocator);
    }

    pub fn on(*_, evt: EmblaEventType) {
        const idx: usize = @intFromEnum(evt);
        _.listener_counts[idx] += 1;
    }

    pub fn off(*_, evt: EmblaEventType) {
        const idx: usize = @intFromEnum(evt);
        if (_.listener_counts[idx] > 0) _.listener_counts[idx] -= 1;
    }

    pub fn emit(*_, allocator: std.mem.Allocator, evt: EmblaEventType, selected_snap: usize)! {
        try _.history.append(allocator, EventLogEntry{
            event: evt,
            selected_snap: selected_snap,
        });
    }

    pub fn countEvents(evt: EmblaEventType): usize {
        let c: usize = 0;
        for (entry of _.history.items) {
            if (entry.event == evt) c += 1;
        }
        return c;
    }
}
