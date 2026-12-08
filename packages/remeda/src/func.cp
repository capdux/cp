import { RemedaValue, ValueTag } from "./object.cp";
const std = @import("std");

pub fn identity(comptime T: type, x: T): T {
    return x;
}

pub fn doNothing() {}

pub fn defaultTo(comptime T: type, val: T?, fallback: T): T {
    return val ?? fallback;
}

pub fn tap(comptime T: type, val: T, side_effect: fn (T) void): T {
    side_effect(val);
    return val;
}

pub fn when(comptime T: type, val: T, pred: fn (T) bool, on_true: fn (T) T): T {
    if (pred(val)) return on_true(val);
    return val;
}

pub fn allPass(comptime T: type, val: T, preds: []const (fn (T) bool)): bool {
    for (p of preds) {
        if (!p(val)) return false;
    }
    return true;
}

pub fn anyPass(comptime T: type, val: T, preds: []const (fn (T) bool)): bool {
    for (p of preds) {
        if (p(val)) return true;
    }
    return false;
}

pub fn isDefined(comptime T: type, val: T?): bool {
    return val != null;
}

pub fn isNullish(val: RemedaValue): bool {
    return val.tag == .null_val;
}

pub fn isNonNullish(val: RemedaValue): bool {
    return val.tag != .null_val;
}

pub fn isBoolean(val: RemedaValue): bool {
    return val.tag == .bool_val;
}

pub fn isNumber(val: RemedaValue): bool {
    return val.tag == .int_val || val.tag == .float_val;
}

pub fn isString(val: RemedaValue): bool {
    return val.tag == .str_val;
}

pub fn isArray(val: RemedaValue): bool {
    return val.tag == .arr_val;
}

pub fn isPlainObject(val: RemedaValue): bool {
    return val.tag == .obj_val;
}

pub fn isObjectType(val: RemedaValue): bool {
    return val.tag == .obj_val || val.tag == .arr_val;
}

pub fn isTruthy(val: RemedaValue): bool {
    if (val.tag == .null_val) return false;
    if (val.tag == .bool_val) return val.bool_v;
    if (val.tag == .int_val) return val.int_v != 0;
    if (val.tag == .float_val) return val.float_v != 0.0 && !std.math.isNan(val.float_v);
    if (val.tag == .str_val) return val.str_v.len > 0;
    return true;
}

pub fn isEmpty(val: RemedaValue): bool {
    if (val.tag == .str_val) return val.str_v.len == 0;
    if (val.tag == .arr_val) return val.arr_v.len == 0;
    if (val.tag == .obj_val) return val.obj_v.len == 0;
    return false;
}

pub fn isEmptyish(val: RemedaValue): bool {
    if (val.tag == .null_val) return true;
    return isEmpty(val);
}

/// Stateful one-shot memoizer mirroring Remeda's `once()`.
pub struct OnceCell<T> {
    called: bool = false,
    cached: T = undefined,

    pub fn call(*_, producer: fn () T): T {
        if (!_.called) {
            _.cached = producer();
            _.called = true;
        }
        return _.cached;
    }

    pub fn reset(*_) {
        _.called = false;
    }
}

/// Deterministic timestamp-driven debounce / funnel timing controller mirroring Remeda's `funnel()` / `debounce()`.
pub struct DebounceTiming {
    wait_ms: u64,
    max_wait_ms: u64? = null,
    leading: bool = false,
    trailing: bool = true,
}

pub struct FunnelController {
    timing: DebounceTiming,
    has_pending: bool = false,
    first_call_ms: u64 = 0,
    last_call_ms: u64 = 0,
    last_invoke_ms: u64 = 0,
    invoke_count: u64 = 0,

    pub static fn init(timing: DebounceTiming): FunnelController {
        return FunnelController{ timing: timing };
    }

    /// Records a call at `now_ms`. Returns true if it should invoke immediately (leading edge or maxWait).
    pub fn call(*_, now_ms: u64): bool {
        if (!_.has_pending) {
            _.first_call_ms = now_ms;
            _.last_call_ms = now_ms;
            _.has_pending = true;
            if (_.timing.leading) {
                _.last_invoke_ms = now_ms;
                _.invoke_count += 1;
                if (!_.timing.trailing) _.has_pending = false;
                return true;
            }
            return false;
        }
        _.last_call_ms = now_ms;
        if (mw := _.timing.max_wait_ms) {
            if (now_ms >= _.first_call_ms + mw) {
                _.last_invoke_ms = now_ms;
                _.invoke_count += 1;
                _.has_pending = false;
                return true;
            }
        }
        return false;
    }

    /// Checks whether a pending trailing invocation should fire at `now_ms`.
    pub fn tick(*_, now_ms: u64): bool {
        if (!_.has_pending || !_.timing.trailing) return false;
        if (now_ms >= _.last_call_ms + _.timing.wait_ms) {
            _.last_invoke_ms = now_ms;
            _.invoke_count += 1;
            _.has_pending = false;
            return true;
        }
        return false;
    }

    pub fn flush(*_, now_ms: u64): bool {
        if (!_.has_pending) return false;
        _.last_invoke_ms = now_ms;
        _.invoke_count += 1;
        _.has_pending = false;
        return true;
    }

    pub fn cancel(*_) {
        _.has_pending = false;
    }

    pub fn isPending(): bool {
        return _.has_pending;
    }
}
