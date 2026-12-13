// Type definitions for CP

export fn mathAbs(n: f64): f64;
export fn mathSign(n: f64): f64;
export fn deltaAbs(value_b: f64, value_a: f64): f64;
export fn factorAbs(value_b: f64, value_a: f64): f64;
export fn roundToTwoDecimals(num: f64): f64;
export class Vector1D {
    value: f64,
    fn init(initial_value: f64): Vector1D;
    fn get(): f64;
    fn set(_: auto, v: f64);
    fn add(_: auto, v: f64);
    fn subtract(_: auto, v: f64);
}

export class Limit {
    min: f64,
    max: f64,
    length: f64,
    fn init(min_val: f64, max_val: f64): Limit;
    fn reachedMin(n: f64): bool;
    fn reachedMax(n: f64): bool;
    fn reachedAny(n: f64): bool;
    fn constrain(n: f64): f64;
    fn removeOffset(n: f64): f64;
}

export class Counter {
    max: i64,
    start: i64,
    loop: bool,
    counter: i64,
    fn init(max_idx: i64, start_idx: i64, loop_mode: bool): Counter;
    fn withinLimit(n: i64): i64;
    fn get(): i64;
    fn set(_: auto, n: i64);
    fn add(_: auto, n: i64);
    fn clone(): Counter;
}

export class PercentOfView {
    view_size: f64,
    fn init(view_size: f64): PercentOfView;
    fn measure(n: f64): f64;
}

export enum AlignmentMode {
    Start = 0,
    Center = 1,
    End = 2
}

export class Alignment {
    mode: AlignmentMode,
    view_size: f64,
    fn init(mode: AlignmentMode, view_size: f64): Alignment;
    fn measure(slide_size: f64): f64;
}

export enum AxisOption {
    X = 0,
    Y = 1
}

export enum AxisDirection {
    LTR = 0,
    RTL = 1
}

export class NodeRect {
    top: f64,
    right: f64,
    bottom: f64,
    left: f64,
    width: f64,
    height: f64,
    fn fromBox(x: f64, y: f64, w: f64, h: f64): NodeRect;
}

export class Axis {
    scroll: AxisOption,
    cross: AxisOption,
    direction_sign: f64,
    is_rtl: bool,
    fn init(axis: AxisOption, dir: AxisDirection): Axis;
    fn measureSize(rect: NodeRect): f64;
    fn startEdge(rect: NodeRect): f64;
    fn endEdge(rect: NodeRect): f64;
    fn direction(n: f64): f64;
}

export enum ScrollContainMode {
    None = 0,
    TrimSnaps = 1,
    KeepSnaps = 2
}

export enum SlidesToScrollMode {
    Fixed = 0,
    Auto = 1
}

export class EmblaOptions {
    active: bool,
    align_mode: AlignmentMode,
    axis: AxisOption,
    contain_scroll: ScrollContainMode,
    direction: AxisDirection,
    slides_to_scroll_mode: SlidesToScrollMode,
    slides_to_scroll: usize,
    drag_free: bool,
    drag_threshold: f64,
    in_view_threshold: f64,
    loop: bool,
    skip_snaps: bool,
    duration: f64,
    start_index: i64,
    watch_drag: bool,
    watch_resize: bool,
    watch_slides: bool,
    watch_focus: bool,
}

export enum EmblaEventType {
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
    PointerUp = 10
}

export class EventLogEntry {
    event: EmblaEventType,
    selected_snap: usize,
}

export class EventHandler {
    history: std.ArrayList(EventLogEntry),
    listener_counts: [11]usize,
    fn init(): EventHandler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn on(_: auto, evt: EmblaEventType);
    fn off(_: auto, evt: EmblaEventType);
    fn emit(_: auto, allocator: std.mem.Allocator, evt: EmblaEventType, selected_snap: usize): !void;
    fn countEvents(evt: EmblaEventType): usize;
}

export class SlideSizesInfo {
    slide_sizes: []f64,
    slide_sizes_with_gaps: []f64,
    start_gap: f64,
    end_gap: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeSlideSizes(allocator: std.mem.Allocator, axis: Axis, container_rect: NodeRect, slide_rects: &[]NodeRect, loop_mode: bool): !SlideSizesInfo;
export class SlideGroup {
    indices: []usize,
}

export fn groupSlides(allocator: std.mem.Allocator, mode: SlidesToScrollMode, step: usize, slide_sizes_with_gaps: &[]f64, view_size: f64, start_gap: f64, end_gap: f64, loop_mode: bool): ![]SlideGroup;
export class ScrollSnapsInfo {
    snaps: []f64,
    snaps_aligned: []f64,
    content_size: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeScrollSnaps(allocator: std.mem.Allocator, axis: Axis, alignment: Alignment, container_rect: NodeRect, slide_rects: &[]NodeRect, sizes_info: SlideSizesInfo, groups: &[]SlideGroup, view_size: f64, contain_mode: ScrollContainMode, loop_mode: bool): !ScrollSnapsInfo;
export fn computeScrollLimit(content_size: f64, snaps_aligned: &[]f64, loop_mode: bool): Limit;
export class ScrollProgress {
    limit: Limit,
    fn init(limit: Limit): ScrollProgress;
    fn get(location: f64): f64;
}

export fn computeSlidesInView(allocator: std.mem.Allocator, axis: Axis, container_rect: NodeRect, slide_rects: &[]NodeRect, location: f64, view_size: f64, threshold: f64): ![]usize;
export class LoopPoint {
    index: usize,
    loop_point: f64,
    target_offset: f64,
}

export class SlideLooper {
    can_loop: bool,
    loop_points: []LoopPoint,
    fn init(allocator: std.mem.Allocator, view_size: f64, content_size: f64, slide_sizes_with_gaps: &[]f64, snaps: &[]f64): !SlideLooper;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ScrollBody {
    base_duration: f64,
    duration: f64,
    base_friction: f64,
    friction: f64,
    velocity: f64,
    direction: f64,
    raw_location: f64,
    raw_location_previous: f64,
    fn init(start_location: f64, duration: f64): ScrollBody;
    fn useBaseDuration(_: auto);
    fn useDuration(_: auto, d: f64);
    fn useBaseFriction(_: auto);
    fn useFriction(_: auto, f: f64);
    fn seek(_: auto, location: &mut Vector1D, offset_location: &mut Vector1D, target: Vector1D);
    fn settled(location: Vector1D, target: Vector1D): bool;
}

export class ScrollBounds {
    limit: Limit,
    disabled: bool,
    fn init(limit: Limit): ScrollBounds;
    fn shouldConstrain(target: Vector1D): bool;
    fn constrain(_: auto, pointer_down: bool, location: Vector1D, target: &mut Vector1D, body: &mut ScrollBody);
    fn toggleActive(_: auto, active: bool);
}

export class ScrollLooper {
    content_size: f64,
    limit: Limit,
    fn init(content_size: f64, limit: Limit): ScrollLooper;
    fn shouldLoop(direction: f64, location: Vector1D): bool;
    fn loop(direction: f64, location: &mut Vector1D, offset_location: &mut Vector1D, target: &mut Vector1D);
}

export class TargetSnap {
    index: usize,
    distance: f64,
}

export class ScrollTarget {
    loop_mode: bool,
    content_size: f64,
    snaps: &[]f64,
    limit: Limit,
    fn init(loop_mode: bool, content_size: f64, snaps: &[]f64, limit: Limit): ScrollTarget;
    fn shortcut(target_diff: f64, direction: f64): f64;
    fn byIndex(index: usize, current_target: f64, direction: f64): TargetSnap;
    fn byDistance(current_target: f64, distance: f64, snap_to_nearest: bool): TargetSnap;
}

export class Translate {
    axis: Axis,
    previous_location: f64,
    disabled: bool,
    fn init(axis: Axis): Translate;
    fn to(_: auto, location: f64): f64;
    fn toggleActive(_: auto, active: bool);
    fn clear(_: auto);
}

export class DragTracker {
    axis: Axis,
    start_x: f64,
    start_y: f64,
    last_x: f64,
    last_y: f64,
    last_time_ms: f64,
    tracked_diff: f64,
    tracked_time_ms: f64,
    fn init(axis: Axis): DragTracker;
    fn readPoint(x: f64, y: f64, is_cross: bool): f64;
    fn pointerDown(_: auto, x: f64, y: f64, time_ms: f64);
    fn pointerMove(_: auto, x: f64, y: f64, time_ms: f64): f64;
    fn pointerUp(_: auto, time_ms: f64): f64;
}

export class DragReleaseResult {
    force: f64,
    speed: f64,
    was_dragging: bool,
}

export class DragHandler {
    tracker: DragTracker,
    drag_free: bool,
    drag_threshold: f64,
    skip_snaps: bool,
    base_duration: f64,
    pointer_is_down: bool,
    prevent_click: bool,
    total_drag_abs: f64,
    fn init(axis: Axis, drag_free: bool, drag_threshold: f64, skip_snaps: bool, duration: f64): DragHandler;
    fn down(_: auto, x: f64, y: f64, time_ms: f64);
    fn move(_: auto, x: f64, y: f64, time_ms: f64, out_of_bounds: bool): f64;
    fn up(_: auto, time_ms: f64, view_size: f64): DragReleaseResult;
    fn isPointerDown(): bool;
}

export class Animations {
    fixed_time_step_ms: f64,
    accumulated_ms: f64,
    running: bool,
    ticks_executed: usize,
    fn init(): Animations;
    fn start(_: auto);
    fn stop(_: auto);
    fn consumeTime(_: auto, dt_ms: f64): usize;
}

export class Engine {
    options: EmblaOptions,
    container_rect: NodeRect,
    slide_rects: []NodeRect,
    axis: Axis,
    view_size: f64,
    percent_of_view: PercentOfView,
    alignment: Alignment,
    sizes_info: SlideSizesInfo,
    slide_groups: []SlideGroup,
    snaps_info: ScrollSnapsInfo,
    limit: Limit,
    index: Counter,
    index_previous: Counter,
    location: Vector1D,
    offset_location: Vector1D,
    target: Vector1D,
    scroll_body: ScrollBody,
    scroll_bounds: ScrollBounds,
    scroll_looper: ScrollLooper,
    scroll_target: ScrollTarget,
    scroll_progress: ScrollProgress,
    slide_looper: SlideLooper,
    translate: Translate,
    drag_handler: DragHandler,
    animations: Animations,
    effective_loop: bool,
    fn init(allocator: std.mem.Allocator, container_rect: NodeRect, slide_rects_in: &[]NodeRect, options: EmblaOptions): !Engine;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn step(_: auto): bool;
}

export class EmblaCarousel {
    allocator: std.mem.Allocator,
    engine: Engine,
    events: EventHandler,
    destroyed: bool,
    fn init(allocator: std.mem.Allocator, container_rect: NodeRect, slide_rects: &[]NodeRect, options: EmblaOptions): !EmblaCarousel;
    fn destroy(_: auto);
    fn reInit(_: auto, container_rect: NodeRect, slide_rects: &[]NodeRect, options: EmblaOptions): !void;
    fn selectedScrollSnap(): usize;
    fn previousScrollSnap(): usize;
    fn scrollSnapList(): &[]f64;
    fn scrollProgress(): f64;
    fn canScrollNext(): bool;
    fn canScrollPrev(): bool;
    fn scrollTo(_: auto, target_index: i64, jump: bool): !void;
    fn scrollNext(_: auto, jump: bool): !void;
    fn scrollPrev(_: auto, jump: bool): !void;
    fn tick(_: auto, dt_ms: f64): !bool;
    fn stepUntilSettled(_: auto, max_frames: usize): !usize;
    fn pointerDown(_: auto, x: f64, y: f64, time_ms: f64): !void;
    fn pointerMove(_: auto, x: f64, y: f64, time_ms: f64): !void;
    fn pointerUp(_: auto, time_ms: f64): !void;
    fn slidesInView(allocator: std.mem.Allocator): ![]usize;
    fn slidesNotInView(allocator: std.mem.Allocator): ![]usize;
    fn on(_: auto, evt: EmblaEventType);
    fn off(_: auto, evt: EmblaEventType);
}

