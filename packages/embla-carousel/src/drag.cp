// Pointer drag tracking, DragHandler (threshold, dragFree momentum, resistance),
// and fixed-timestep Animations accumulator for embla-carousel@8.6.0.

const std = @import("std");
import { mathAbs, mathSign, Axis, Vector1D } from "./utils.cp";

pub const TRACKING_WINDOW_MS: f64 = 100.0;

pub struct DragTracker {
    pub axis: Axis = Axis{},
    pub start_x: f64 = 0.0;
    pub start_y: f64 = 0.0;
    pub last_x: f64 = 0.0;
    pub last_y: f64 = 0.0;
    pub last_time_ms: f64 = 0.0;
    pub tracked_diff: f64 = 0.0;
    pub tracked_time_ms: f64 = 0.0;

    pub static fn init(axis: Axis): DragTracker {
        return DragTracker{ axis: axis };
    }

    pub fn readPoint(x: f64, y: f64, is_cross: bool): f64 {
        const use_x = (_.axis.scroll == .X && !is_cross) || (_.axis.scroll == .Y && is_cross);
        return if (use_x) x else y;
    }

    pub fn pointerDown(*_, x: f64, y: f64, time_ms: f64) {
        _.start_x = x;
        _.start_y = y;
        _.last_x = x;
        _.last_y = y;
        _.last_time_ms = time_ms;
        _.tracked_diff = 0.0;
        _.tracked_time_ms = time_ms;
    }

    pub fn pointerMove(*_, x: f64, y: f64, time_ms: f64): f64 {
        const cur = _.readPoint(x, y, false);
        const prev = _.readPoint(_.last_x, _.last_y, false);
        const diff = cur - prev;
        if (time_ms - _.tracked_time_ms > TRACKING_WINDOW_MS) {
            _.tracked_diff = diff;
            _.tracked_time_ms = time_ms;
        } else {
            _.tracked_diff += diff;
        }
        _.last_x = x;
        _.last_y = y;
        _.last_time_ms = time_ms;
        return _.axis.direction(diff);
    }

    pub fn pointerUp(*_, time_ms: f64): f64 {
        const elapsed = time_ms - _.tracked_time_ms;
        if (elapsed > TRACKING_WINDOW_MS) return 0.0;
        const factor = if (elapsed > 0.0) @min(1.0, TRACKING_WINDOW_MS / @max(elapsed, 16.0)) else 1.0;
        return _.axis.direction(_.tracked_diff * factor);
    }
}

pub struct DragReleaseResult {
    pub force: f64 = 0.0;
    pub speed: f64 = 25.0;
    pub was_dragging: bool = false;
}

pub struct DragHandler {
    pub tracker: DragTracker = DragTracker{},
    pub drag_free: bool = false;
    pub drag_threshold: f64 = 10.0;
    pub skip_snaps: bool = false;
    pub base_duration: f64 = 25.0;
    pub pointer_is_down: bool = false;
    pub prevent_click: bool = false;
    pub total_drag_abs: f64 = 0.0;

    pub static fn init(axis: Axis, drag_free: bool, drag_threshold: f64, skip_snaps: bool, duration: f64): DragHandler {
        return DragHandler{
            tracker: DragTracker.init(axis),
            drag_free: drag_free,
            drag_threshold: drag_threshold,
            skip_snaps: skip_snaps,
            base_duration: duration,
        };
    }

    pub fn down(*_, x: f64, y: f64, time_ms: f64) {
        _.pointer_is_down = true;
        _.prevent_click = false;
        _.total_drag_abs = 0.0;
        _.tracker.pointerDown(x, y, time_ms);
    }

    pub fn move(*_, x: f64, y: f64, time_ms: f64, out_of_bounds: bool): f64 {
        if (!_.pointer_is_down) return 0.0;
        const raw_diff = _.tracker.pointerMove(x, y, time_ms);
        _.total_drag_abs += mathAbs(raw_diff);
        if (_.total_drag_abs > _.drag_threshold) {
            _.prevent_click = true;
        }
        return if (out_of_bounds) raw_diff * 0.35 else raw_diff;
    }

    pub fn up(*_, time_ms: f64, view_size: f64): DragReleaseResult {
        if (!_.pointer_is_down) return DragReleaseResult{};
        _.pointer_is_down = false;
        const raw_force = _.tracker.pointerUp(time_ms);
        const boost: f64 = if (_.drag_free) 4.0 else 1.2;
        const max_force = if (_.skip_snaps || _.drag_free) view_size * 4.0 else view_size * 0.9;
        const scaled = raw_force * boost;
        const clamped = if (mathAbs(scaled) > max_force) mathSign(scaled) * max_force else scaled;
        const speed = if (_.drag_free) _.base_duration * 1.4 else @max(10.0, _.base_duration * 0.8);
        return DragReleaseResult{
            force: clamped,
            speed: speed,
            was_dragging: _.prevent_click,
        };
    }

    pub fn isPointerDown(): bool {
        return _.pointer_is_down;
    }
}

/// Fixed 60Hz animation loop accumulator matching upstream `Animations`.
pub struct Animations {
    pub fixed_time_step_ms: f64 = 1000.0 / 60.0;
    pub accumulated_ms: f64 = 0.0;
    pub running: bool = false;
    pub ticks_executed: usize = 0;

    pub static fn init(): Animations {
        return Animations{};
    }

    pub fn start(*_) {
        _.running = true;
    }

    pub fn stop(*_) {
        _.running = false;
        _.accumulated_ms = 0.0;
    }

    /// Consume `dt_ms` and return how many fixed physics steps should execute.
    pub fn consumeTime(*_, dt_ms: f64): usize {
        if (!_.running || dt_ms <= 0.0) return 0;
        _.accumulated_ms += @min(dt_ms, 250.0);
        let steps: usize = 0;
        while (_.accumulated_ms >= _.fixed_time_step_ms) {
            _.accumulated_ms -= _.fixed_time_step_ms;
            steps += 1;
            _.ticks_executed += 1;
        }
        return steps;
    }
}
