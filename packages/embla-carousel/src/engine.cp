// Engine and EmblaCarousel public API for embla-carousel@8.6.0.
// Wires Axis, Alignment, SlideSizes, ScrollSnaps, ScrollLimit, ScrollProgress, SlideLooper,
// ScrollBody, ScrollBounds, ScrollLooper, ScrollTarget, DragHandler, Animations, and EventHandler.

const std = @import("std");
import {
    mathAbs,
    Vector1D,
    Limit,
    Counter,
    PercentOfView,
    Alignment,
    Axis,
    NodeRect,
    EmblaOptions,
    EmblaEventType,
    EventHandler,
} from "./utils.cp";
import {
    SlideSizesInfo,
    SlideGroup,
    ScrollSnapsInfo,
    SlideLooper,
    ScrollProgress,
    computeSlideSizes,
    groupSlides,
    computeScrollSnaps,
    computeScrollLimit,
    computeSlidesInView,
} from "./slides.cp";
import {
    ScrollBody,
    ScrollBounds,
    ScrollLooper,
    ScrollTarget,
    Translate,
} from "./scroll.cp";
import { DragHandler, Animations } from "./drag.cp";

pub struct Engine {
    pub options: EmblaOptions = EmblaOptions{},
    pub container_rect: NodeRect = NodeRect{},
    pub slide_rects: []NodeRect = &.{},
    pub axis: Axis = Axis{},
    pub view_size: f64 = 0.0;
    pub percent_of_view: PercentOfView = PercentOfView{},
    pub alignment: Alignment = Alignment{},
    pub sizes_info: SlideSizesInfo = SlideSizesInfo{},
    pub slide_groups: []SlideGroup = &.{},
    pub snaps_info: ScrollSnapsInfo = ScrollSnapsInfo{},
    pub limit: Limit = Limit{},
    pub index: Counter = Counter{},
    pub index_previous: Counter = Counter{},
    pub location: Vector1D = Vector1D{},
    pub offset_location: Vector1D = Vector1D{},
    pub target: Vector1D = Vector1D{},
    pub scroll_body: ScrollBody = ScrollBody{},
    pub scroll_bounds: ScrollBounds = ScrollBounds{},
    pub scroll_looper: ScrollLooper = ScrollLooper{},
    pub scroll_target: ScrollTarget = ScrollTarget{},
    pub scroll_progress: ScrollProgress = ScrollProgress{},
    pub slide_looper: SlideLooper = SlideLooper{},
    pub translate: Translate = Translate{},
    pub drag_handler: DragHandler = DragHandler{},
    pub animations: Animations = Animations{},
    pub effective_loop: bool = false;

    pub static fn init(
        allocator: std.mem.Allocator,
        container_rect: NodeRect,
        slide_rects_in: []const NodeRect,
        options: EmblaOptions,
    ): Engine! {
        let slide_rects = try unsafe { allocator.dupe(NodeRect, slide_rects_in) };
        const axis = Axis.init(options.axis, options.direction);
        const view_size = axis.measureSize(container_rect);
        const percent = PercentOfView.init(view_size);
        const alignment = Alignment.init(options.align_mode, view_size);
        const sizes_info = try computeSlideSizes(allocator, axis, container_rect, slide_rects, options.loop);
        const slide_groups = try groupSlides(
            allocator,
            options.slides_to_scroll_mode,
            options.slides_to_scroll,
            sizes_info.slide_sizes_with_gaps,
            view_size,
            sizes_info.start_gap,
            sizes_info.end_gap,
            options.loop,
        );
        const snaps_info = try computeScrollSnaps(
            allocator,
            axis,
            alignment,
            container_rect,
            slide_rects,
            sizes_info,
            slide_groups,
            view_size,
            options.contain_scroll,
            options.loop,
        );
        const slide_looper = try SlideLooper.init(
            allocator,
            view_size,
            snaps_info.content_size,
            sizes_info.slide_sizes_with_gaps,
            snaps_info.snaps,
        );
        const effective_loop = options.loop && slide_looper.can_loop;
        const limit = computeScrollLimit(snaps_info.content_size, snaps_info.snaps_aligned, effective_loop);
        const max_idx: i64 = if (snaps_info.snaps_aligned.len > 0) @intCast(snaps_info.snaps_aligned.len - 1) else 0;
        const index = Counter.init(max_idx, options.start_index, effective_loop);
        const index_previous = index.clone();
        const start_idx: usize = @intCast(index.get());
        const start_snap = if (snaps_info.snaps_aligned.len > 0) snaps_info.snaps_aligned[start_idx] else 0.0;

        let translate = Translate.init(axis);
        * = translate.to(start_snap);

        return Engine{
            options: options,
            container_rect: container_rect,
            slide_rects: slide_rects,
            axis: axis,
            view_size: view_size,
            percent_of_view: percent,
            alignment: alignment,
            sizes_info: sizes_info,
            slide_groups: slide_groups,
            snaps_info: snaps_info,
            limit: limit,
            index: index,
            index_previous: index_previous,
            location: Vector1D.init(start_snap),
            offset_location: Vector1D.init(start_snap),
            target: Vector1D.init(start_snap),
            scroll_body: ScrollBody.init(start_snap, options.duration),
            scroll_bounds: ScrollBounds.init(limit),
            scroll_looper: ScrollLooper.init(snaps_info.content_size, limit),
            scroll_target: ScrollTarget.init(effective_loop, snaps_info.content_size, snaps_info.snaps_aligned, limit),
            scroll_progress: ScrollProgress.init(limit),
            slide_looper: slide_looper,
            translate: translate,
            drag_handler: DragHandler.init(axis, options.drag_free, options.drag_threshold, options.skip_snaps, options.duration),
            animations: Animations.init(),
            effective_loop: effective_loop,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.slide_rects.len > 0) unsafe { allocator.free(_.slide_rects); }
        _.sizes_info.deinit(allocator);
        for (g of _.slide_groups) unsafe { allocator.free(g.indices); }
        if (_.slide_groups.len > 0) unsafe { allocator.free(_.slide_groups); }
        _.snaps_info.deinit(allocator);
        _.slide_looper.deinit(allocator);
    }

    /// Execute one fixed simulation tick and update translate position. Returns true if settled.
    pub fn step(*_): bool {
        if (!_.effective_loop) {
            _.scroll_bounds.constrain(_.drag_handler.isPointerDown(), _.location, &_.target, &_.scroll_body);
        }
        _.scroll_body.seek(&_.location, &_.offset_location, _.target);
        if (_.effective_loop) {
            _.scroll_looper.loop(_.scroll_body.direction, &_.location, &_.offset_location, &_.target);
        }
        * = _.translate.to(_.offset_location.get());
        const is_settled = _.scroll_body.settled(_.location, _.target) && !_.drag_handler.isPointerDown();
        if (is_settled) {
            _.location.set(_.target.get());
            _.offset_location.set(_.target.get());
            _.scroll_body.useBaseDuration();
            _.scroll_body.useBaseFriction();
            _.animations.stop();
        }
        return is_settled;
    }
}

pub struct EmblaCarousel {
    pub allocator: std.mem.Allocator = undefined;
    pub engine: Engine = Engine{},
    pub events: EventHandler = EventHandler{},
    pub destroyed: bool = false;

    pub static fn init(
        allocator: std.mem.Allocator,
        container_rect: NodeRect,
        slide_rects: []const NodeRect,
        options: EmblaOptions,
    ): EmblaCarousel! {
        let carousel = EmblaCarousel{
            allocator: allocator,
            engine: try Engine.init(allocator, container_rect, slide_rects, options),
            events: EventHandler.init(),
            destroyed: false,
        };
        try carousel.events.emit(allocator, EmblaEventType.Init, carousel.selectedScrollSnap());
        return carousel;
    }

    pub fn destroy(*_) {
        if (_.destroyed) return;
        _.events.emit(_.allocator, EmblaEventType.Destroy, _.selectedScrollSnap()) catch {};
        _.engine.deinit(_.allocator);
        _.events.deinit(_.allocator);
        _.destroyed = true;
    }

    pub fn reInit(*_, container_rect: NodeRect, slide_rects: []const NodeRect, options: EmblaOptions)! {
        _.engine.deinit(_.allocator);
        _.engine = try Engine.init(_.allocator, container_rect, slide_rects, options);
        try _.events.emit(_.allocator, EmblaEventType.ReInit, _.selectedScrollSnap());
    }

    pub fn selectedScrollSnap(): usize {
        return @intCast(_.engine.index.get());
    }

    pub fn previousScrollSnap(): usize {
        return @intCast(_.engine.index_previous.get());
    }

    pub fn scrollSnapList(): []const f64 {
        return _.engine.snaps_info.snaps_aligned;
    }

    pub fn scrollProgress(): f64 {
        return _.engine.scroll_progress.get(_.engine.location.get());
    }

    pub fn canScrollNext(): bool {
        if (_.engine.snaps_info.snaps_aligned.len <= 1) return false;
        if (_.engine.effective_loop) return true;
        let next = _.engine.index.clone();
        next.add(1);
        return next.get() != _.engine.index.get();
    }

    pub fn canScrollPrev(): bool {
        if (_.engine.snaps_info.snaps_aligned.len <= 1) return false;
        if (_.engine.effective_loop) return true;
        let prev = _.engine.index.clone();
        prev.add(-1);
        return prev.get() != _.engine.index.get();
    }

    pub fn scrollTo(*_, target_index: i64, jump: bool)! {
        if (!_.engine.options.active || _.engine.snaps_info.snaps_aligned.len == 0) return;
        let next = _.engine.index.clone();
        next.set(target_index);
        const dest_idx: usize = @intCast(next.get());
        const prev_idx = _.engine.index.get();
        const dir: f64 = if (next.get() > prev_idx) -1.0 else if (next.get() < prev_idx) 1.0 else 0.0;
        const snap_target = _.engine.scroll_target.byIndex(dest_idx, _.engine.target.get(), dir);

        _.engine.index_previous.set(prev_idx);
        _.engine.index.set(next.get());
        _.engine.target.add(snap_target.distance);

        if (jump) {
            _.engine.scroll_body.useDuration(0.0);
        } else {
            _.engine.scroll_body.useBaseDuration();
        }
        _.engine.animations.start();
        if (dest_idx != @as(usize, @intCast(prev_idx))) {
            try _.events.emit(_.allocator, EmblaEventType.Select, dest_idx);
        }
        if (jump) {
            * = _.engine.step();
            try _.events.emit(_.allocator, EmblaEventType.Scroll, dest_idx);
            try _.events.emit(_.allocator, EmblaEventType.Settle, dest_idx);
        }
    }

    pub fn scrollNext(*_, jump: bool)! {
        const next_idx = _.engine.index.get() + 1;
        try _.scrollTo(next_idx, jump);
    }

    pub fn scrollPrev(*_, jump: bool)! {
        const prev_idx = _.engine.index.get() - 1;
        try _.scrollTo(prev_idx, jump);
    }

    pub fn tick(*_, dt_ms: f64): bool! {
        const steps = _.engine.animations.consumeTime(dt_ms);
        let settled = false;
        let s: usize = 0;
        while (s < steps) : (s += 1) {
            settled = _.engine.step();
            try _.events.emit(_.allocator, EmblaEventType.Scroll, _.selectedScrollSnap());
            if (settled) {
                try _.events.emit(_.allocator, EmblaEventType.Settle, _.selectedScrollSnap());
                break;
            }
        }
        return settled;
    }

    pub fn stepUntilSettled(*_, max_frames: usize): usize! {
        let frames: usize = 0;
        while (frames < max_frames) : (frames += 1) {
            if (_.engine.step()) {
                try _.events.emit(_.allocator, EmblaEventType.Settle, _.selectedScrollSnap());
                return frames + 1;
            }
        }
        return frames;
    }

    pub fn pointerDown(*_, x: f64, y: f64, time_ms: f64)! {
        if (!_.engine.options.watch_drag) return;
        _.engine.drag_handler.down(x, y, time_ms);
        _.engine.target.set(_.engine.location.get());
        try _.events.emit(_.allocator, EmblaEventType.PointerDown, _.selectedScrollSnap());
    }

    pub fn pointerMove(*_, x: f64, y: f64, time_ms: f64)! {
        if (!_.engine.drag_handler.isPointerDown()) return;
        const oob = !_.engine.effective_loop && _.engine.limit.reachedAny(_.engine.location.get());
        const diff = _.engine.drag_handler.move(x, y, time_ms, oob);
        _.engine.target.add(diff);
        _.engine.scroll_body.useDuration(0.0);
        * = _.engine.step();
        try _.events.emit(_.allocator, EmblaEventType.Scroll, _.selectedScrollSnap());
    }

    pub fn pointerUp(*_, time_ms: f64)! {
        if (!_.engine.drag_handler.isPointerDown()) return;
        const rel = _.engine.drag_handler.up(time_ms, _.engine.view_size);
        const snap_target = _.engine.scroll_target.byDistance(
            _.engine.target.get(),
            rel.force,
            !_.engine.options.drag_free,
        );
        const prev_idx = _.engine.index.get();
        _.engine.index_previous.set(prev_idx);
        _.engine.index.set(@intCast(snap_target.index));
        _.engine.target.add(snap_target.distance);
        _.engine.scroll_body.useDuration(rel.speed);
        _.engine.animations.start();
        try _.events.emit(_.allocator, EmblaEventType.PointerUp, _.selectedScrollSnap());
        if (snap_target.index != @as(usize, @intCast(prev_idx))) {
            try _.events.emit(_.allocator, EmblaEventType.Select, snap_target.index);
        }
    }

    pub fn slidesInView(allocator: std.mem.Allocator): ([]usize)! {
        return computeSlidesInView(
            allocator,
            _.engine.axis,
            _.engine.container_rect,
            _.engine.slide_rects,
            _.engine.location.get(),
            _.engine.view_size,
            _.engine.options.in_view_threshold,
        );
    }

    pub fn slidesNotInView(allocator: std.mem.Allocator): ([]usize)! {
        const in_view = try _.slidesInView(allocator);
        defer { unsafe { allocator.free(in_view); } }
        let out = std.ArrayList(usize).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.engine.slide_rects.len) : (i += 1) {
            let found = false;
            for (v of in_view) {
                if (v == i) { found = true; break; }
            }
            if (!found) try out.append(allocator, i);
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn on(*_, evt: EmblaEventType) {
        _.events.on(evt);
    }

    pub fn off(*_, evt: EmblaEventType) {
        _.events.off(evt);
    }
}
