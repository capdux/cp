// Scroll physics & motion control for embla-carousel@8.6.0:
// ScrollBody (spring-damped integration), ScrollBounds, ScrollLooper, ScrollTarget, ScrollTo, Translate.

const std = @import("std");
import { mathAbs, mathSign, deltaAbs, roundToTwoDecimals, Vector1D, Limit, Counter, Axis } from "./utils.cp";

pub const BASE_FRICTION: f64 = 0.68;

/// Physics body driving `location` toward `target` with configurable duration and friction.
pub struct ScrollBody {
    pub base_duration: f64 = 25.0;
    pub duration: f64 = 25.0;
    pub base_friction: f64 = BASE_FRICTION;
    pub friction: f64 = BASE_FRICTION;
    pub velocity: f64 = 0.0;
    pub direction: f64 = 0.0;
    pub raw_location: f64 = 0.0;
    pub raw_location_previous: f64 = 0.0;

    pub static fn init(start_location: f64, duration: f64): ScrollBody {
        return ScrollBody{
            base_duration: duration,
            duration: duration,
            base_friction: BASE_FRICTION,
            friction: BASE_FRICTION,
            raw_location: start_location,
            raw_location_previous: start_location,
        };
    }

    pub fn useBaseDuration(*_) {
        _.duration = _.base_duration;
    }

    pub fn useDuration(*_, d: f64) {
        _.duration = d;
    }

    pub fn useBaseFriction(*_) {
        _.friction = _.base_friction;
    }

    pub fn useFriction(*_, f: f64) {
        _.friction = f;
    }

    /// Advance one fixed simulation step toward `target`.
    pub fn seek(*_, location: *Vector1D, offset_location: *Vector1D, target: Vector1D) {
        _.raw_location_previous = location.get();
        const diff_to_target = target.get() - location.get();
        const is_instant = _.duration <= 0.0;
        let has_direction: f64 = 0.0;

        if (is_instant) {
            _.velocity = 0.0;
            location.set(target.get());
            offset_location.set(target.get());
            _.raw_location = target.get();
            has_direction = diff_to_target;
        } else {
            _.velocity += diff_to_target / _.duration;
            _.velocity *= _.friction;
            _.raw_location = location.get() + _.velocity;
            location.set(_.raw_location);
            offset_location.set(_.raw_location);
            has_direction = _.raw_location - _.raw_location_previous;
        }
        _.direction = mathSign(has_direction);
    }

    pub fn settled(location: Vector1D, target: Vector1D): bool {
        const diff = target.get() - location.get();
        return mathAbs(diff) < 0.001 && mathAbs(_.velocity) < 0.001;
    }
}

/// Constrains target within scroll limits with soft bounceback when dragged past bounds.
pub struct ScrollBounds {
    pub limit: Limit = Limit{},
    pub disabled: bool = false;

    pub static fn init(limit: Limit): ScrollBounds {
        return ScrollBounds{ limit: limit };
    }

    pub fn shouldConstrain(target: Vector1D): bool {
        if (_.disabled) return false;
        return _.limit.reachedAny(target.get());
    }

    pub fn constrain(*_, pointer_down: bool, location: Vector1D, target: *Vector1D, body: *ScrollBody) {
        if (!_.shouldConstrain(target.*)) return;
        const edge = if (_.limit.reachedMin(target.get())) _.limit.min else _.limit.max;
        const diff_to_edge = mathAbs(edge - location.get());
        const diff_to_target = target.get() - location.get();
        const friction = @min(diff_to_edge / 50.0, 0.85);
        if (pointer_down) {
            target.subtract(diff_to_target * friction);
        } else {
            target.set(edge);
            body.useDuration(10.0);
        }
    }

    pub fn toggleActive(*_, active: bool) {
        _.disabled = !active;
    }
}

/// Loops `location`, `offset_location`, and `target` seamlessly around `content_size`.
pub struct ScrollLooper {
    pub content_size: f64 = 0.0;
    pub limit: Limit = Limit{},

    pub static fn init(content_size: f64, limit: Limit): ScrollLooper {
        return ScrollLooper{ content_size: content_size, limit: limit };
    }

    pub fn shouldLoop(direction: f64, location: Vector1D): bool {
        if (direction == 1.0) return _.limit.reachedMax(location.get());
        if (direction == -1.0) return _.limit.reachedMin(location.get());
        return false;
    }

    pub fn loop(direction: f64, location: *Vector1D, offset_location: *Vector1D, target: *Vector1D) {
        if (_.content_size <= 0.0) return;
        if (!_.shouldLoop(direction, location.*)) return;
        const loop_distance = _.content_size * (direction * -1.0);
        location.add(loop_distance);
        offset_location.add(loop_distance);
        target.add(loop_distance);
    }
}

pub struct TargetSnap {
    pub index: usize = 0;
    pub distance: f64 = 0.0;
}

/// Resolves target snap index and shortest distance (with wrap-around when looping).
pub struct ScrollTarget {
    pub loop_mode: bool = false;
    pub content_size: f64 = 0.0;
    pub snaps: []const f64 = &.{};
    pub limit: Limit = Limit{},

    pub static fn init(loop_mode: bool, content_size: f64, snaps: []const f64, limit: Limit): ScrollTarget {
        return ScrollTarget{
            loop_mode: loop_mode,
            content_size: content_size,
            snaps: snaps,
            limit: limit,
        };
    }

    pub fn shortcut(target_diff: f64, direction: f64): f64 {
        if (!_.loop_mode || _.content_size <= 0.0) return target_diff;
        const t1 = target_diff;
        const t2 = target_diff + _.content_size;
        const t3 = target_diff - _.content_size;

        if (direction != 0.0) {
            if (direction > 0.0) {
                if (t1 >= 0.0 && t1 <= t2) return t1;
                if (t2 >= 0.0) return t2;
            } else {
                if (t1 <= 0.0 && t1 >= t3) return t1;
                if (t3 <= 0.0) return t3;
            }
        }

        let best = t1;
        if (mathAbs(t2) < mathAbs(best)) best = t2;
        if (mathAbs(t3) < mathAbs(best)) best = t3;
        return best;
    }

    pub fn byIndex(index: usize, current_target: f64, direction: f64): TargetSnap {
        if (_.snaps.len == 0) return TargetSnap{};
        const clamped = @min(index, _.snaps.len - 1);
        const diff = _.snaps[clamped] - current_target;
        return TargetSnap{
            index: clamped,
            distance: _.shortcut(diff, direction),
        };
    }

    pub fn byDistance(current_target: f64, distance: f64, snap_to_nearest: bool): TargetSnap {
        if (_.snaps.len == 0) return TargetSnap{};
        const projected = current_target + distance;
        const effective = if (_.loop_mode) _.limit.removeOffset(projected) else _.limit.constrain(projected);

        let best_idx: usize = 0;
        let best_dist: f64 = std.math.inf(f64);
        let i: usize = 0;
        while (i < _.snaps.len) : (i += 1) {
            const d = mathAbs(_.shortcut(_.snaps[i] - effective, 0.0));
            if (d < best_dist) {
                best_dist = d;
                best_idx = i;
            }
        }
        if (!snap_to_nearest) {
            return TargetSnap{ index: best_idx, distance: distance };
        }
        const snap_diff = _.shortcut(_.snaps[best_idx] - current_target, 0.0);
        return TargetSnap{ index: best_idx, distance: snap_diff };
    }
}

/// Computes CSS transform translation coordinate along the scroll axis.
pub struct Translate {
    pub axis: Axis = Axis{},
    pub previous_location: f64 = std.math.nan(f64);
    pub disabled: bool = false;

    pub static fn init(axis: Axis): Translate {
        return Translate{ axis: axis };
    }

    pub fn to(*_, location: f64): f64 {
        if (_.disabled) return 0.0;
        const rounded = roundToTwoDecimals(_.axis.direction(location));
        _.previous_location = rounded;
        return rounded;
    }

    pub fn toggleActive(*_, active: bool) {
        _.disabled = !active;
    }

    pub fn clear(*_) {
        _.previous_location = 0.0;
    }
}
