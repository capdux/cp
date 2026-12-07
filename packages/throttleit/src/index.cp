// Source: npm/throttleit@3.0.0 (https://github.com/sindresorhus/throttleit, MIT) | Upstream LOC: 65 -> CP LOC: 105 (161.5%)

const std = @import("std");

/// Validation errors mirroring `throttleit@3.0.0` `TypeError` guards.
pub const ThrottleError = error{
    InvalidWait,
};

/// Result of invoking a throttled function at timestamp `now_ms`.
pub struct ThrottleOutcome<R> {
    /// Whether the underlying function was invoked immediately.
    pub invoked: bool,
    /// Remaining milliseconds until the trailing scheduled call fires (`0` if invoked immediately).
    pub scheduled_delay_ms: u64,
    /// Most recent return value (if any call has executed).
    pub last_result: R?,
}

/// Deterministic, clock-injectable throttle controller mirroring `throttle(fn, wait)` from `throttleit@3.0.0`.
///
/// Supports both immediate leading calls when `now - last_call_time >= wait` and trailing
/// deferral (`scheduled_at_ms = now + delay`) that can be driven via `flush(now_ms)`.
pub struct Throttled<Arg, R> {
    func: *const fn (Arg) R,
    wait_ms: u64,
    last_call_ms: u64,
    has_called: bool,
    has_pending: bool,
    pending_at_ms: u64,
    pending_arg: Arg?,
    last_result: R?,

    /// Create a new throttled wrapper with `wait_ms` milliseconds interval.
    pub static fn init(func: *const fn (Arg) R, wait_ms: i64): ThrottleError!Throttled<Arg, R> {
        if (wait_ms < 0) {
            return ThrottleError.InvalidWait;
        }
        return Throttled<Arg, R> {
            func: func,
            wait_ms: @as(u64, @intCast(wait_ms)),
            last_call_ms: 0,
            has_called: false,
            has_pending: false,
            pending_at_ms: 0,
            pending_arg: null,
            last_result: null,
        };
    }

    /// Invoke the throttled function at timestamp `now_ms` (in milliseconds).
    pub fn callAt(*_, arg: Arg, now_ms: u64): ThrottleOutcome<R> {
        // Cancel any previously pending trailing timer (mirrors `clearTimeout(timeoutId)`).
        _.has_pending = false;

        const elapsed: u64 = if (_.has_called && now_ms >= _.last_call_ms)
            now_ms - _.last_call_ms
        else
            _.wait_ms;

        if (!_.has_called || elapsed >= _.wait_ms) {
            _.has_called = true;
            _.last_call_ms = now_ms;
            _.last_result = _.func(arg);
            return ThrottleOutcome<R> {
                invoked: true,
                scheduled_delay_ms: 0,
                last_result: _.last_result,
            };
        }

        const delay = _.wait_ms - elapsed;
        _.has_pending = true;
        _.pending_at_ms = now_ms + delay;
        _.pending_arg = arg;
        return ThrottleOutcome<R> {
            invoked: false,
            scheduled_delay_ms: delay,
            last_result: _.last_result,
        };
    }

    /// Advance the clock to `now_ms`, firing a scheduled trailing call if due.
    pub fn tick(*_, now_ms: u64): bool {
        if (_.has_pending && now_ms >= _.pending_at_ms) {
            _.has_pending = false;
            _.has_called = true;
            _.last_call_ms = now_ms;
            if (arg := _.pending_arg) {
                _.last_result = _.func(arg);
            }
            return true;
        }
        return false;
    }

    /// Cancel any pending trailing invocation without executing it.
    pub fn cancel(*_) {
        _.has_pending = false;
        _.pending_arg = null;
    }

    /// Returns `true` if a trailing call is currently scheduled.
    pub fn isPending(): bool {
        return _.has_pending;
    }
}
