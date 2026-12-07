// Source: npm/perfect-debounce@2.1.0 (https://github.com/unjs/perfect-debounce, MIT) | Upstream LOC: 89 -> CP LOC: 104 (116.9%)
const std = @import("std");

pub const DEFAULT_WAIT_MS: f64 = 25.0;
pub err DebounceError { InvalidWait }
pub struct DebounceOptions { pub leading: bool = false; pub trailing: bool = true; }
pub enum CallAction { InvokeLeading, CoalescedInFlight, Scheduled }
pub struct TickResult<T> {
    pub fired: bool = false;
    pub invoke_arg: T? = null;
    pub resolved_waiters: usize = 0;
    pub used_leading_value: bool = false;
}

pub struct Debounced<T> {
    pub wait_ms: i64;
    pub options: DebounceOptions;
    pub deadline_ms: i64? = null;
    pub in_flight: bool = false;
    pub trailing_arg: T? = null;
    pub pending_arg: T? = null;
    pub has_leading_value: bool = false;
    pub waiters: usize = 0;
    pub invoke_count: usize = 0;

    pub static fn init(wait_ms: f64, options: DebounceOptions): Debounced<T> ! DebounceError {
        if (!std.math.isFinite(wait_ms)) return DebounceError.InvalidWait;
        const wait_i64: i64 = if (wait_ms <= 0.0) 0 else @intFromFloat(wait_ms);
        return Debounced<T> { wait_ms: wait_i64, options: options };
    }

    pub fn call(*_, now_ms: i64, arg: T): CallAction {
        if (_.options.trailing) _.trailing_arg = arg;
        if (_.in_flight) return CallAction.CoalescedInFlight;
        const should_call_now = (_.deadline_ms == null) && _.options.leading;
        _.deadline_ms = now_ms + _.wait_ms;
        _.pending_arg = arg;
        if (should_call_now) {
            _.in_flight = true;
            _.has_leading_value = true;
            _.invoke_count += 1;
            return CallAction.InvokeLeading;
        }
        _.waiters += 1;
        return CallAction.Scheduled;
    }

    pub fn tick(*_, now_ms: i64): TickResult<T> {
        if (dl := _.deadline_ms) {
            if (now_ms < dl) return TickResult<T> {};
            _.deadline_ms = null;
            const resolved = _.waiters;
            _.waiters = 0;
            _.trailing_arg = null;
            if (_.options.leading && _.has_leading_value) {
                _.has_leading_value = false;
                return TickResult<T> { fired: true, resolved_waiters: resolved, used_leading_value: true };
            }
            const invoke_arg = _.pending_arg;
            _.pending_arg = null;
            if (invoke_arg != null) {
                _.in_flight = true;
                _.invoke_count += 1;
            }
            return TickResult<T> { fired: true, invoke_arg: invoke_arg, resolved_waiters: resolved };
        }
        return TickResult<T> {};
    }

    pub fn finish(*_): T? {
        _.in_flight = false;
        if (_.options.trailing && _.deadline_ms == null) {
            if (arg := _.trailing_arg) {
                _.trailing_arg = null;
                _.in_flight = true;
                _.invoke_count += 1;
                return arg;
            }
        }
        return null;
    }

    pub fn isPending(): bool { return _.deadline_ms != null; }

    pub fn cancel(*_) {
        _.deadline_ms = null;
        _.waiters = 0;
        _.trailing_arg = null;
        _.pending_arg = null;
    }

    pub fn flush(*_): T? {
        _.deadline_ms = null;
        if (_.in_flight) return null;
        if (arg := _.trailing_arg) {
            _.trailing_arg = null;
            _.pending_arg = null;
            _.in_flight = true;
            _.invoke_count += 1;
            return arg;
        }
        return null;
    }
}
