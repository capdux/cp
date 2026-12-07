// Source: npm/throttleit@3.0.0 (https://github.com/sindresorhus/throttleit, MIT) | Upstream LOC: 65 -> CP LOC: 69 (106.2%)

pub const ThrottleError = error{ InvalidWait };

pub struct ThrottleOutcome<R> {
    pub invoked: bool,
    pub scheduled_delay_ms: u64,
    pub last_result: R?,
}

/// Deterministic, clock-injectable throttle controller mirroring `throttleit@3.0.0`.
pub struct Throttled<Arg, R> {
    func: *const fn (Arg) R,
    wait_ms: u64,
    last_call_ms: u64,
    has_called: bool,
    has_pending: bool,
    pending_at_ms: u64,
    pending_arg: Arg?,
    last_result: R?,

    pub static fn init(func: *const fn (Arg) R, wait_ms: i64): ThrottleError!Throttled<Arg, R> {
        if (wait_ms < 0) { return ThrottleError.InvalidWait; }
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

    pub fn callAt(*_, arg: Arg, now_ms: u64): ThrottleOutcome<R> {
        _.has_pending = false;
        const elapsed: u64 = if (_.has_called && now_ms >= _.last_call_ms) now_ms - _.last_call_ms else _.wait_ms;
        if (!_.has_called || elapsed >= _.wait_ms) {
            _.has_called = true;
            _.last_call_ms = now_ms;
            _.last_result = _.func(arg);
            return ThrottleOutcome<R> { invoked: true, scheduled_delay_ms: 0, last_result: _.last_result };
        }
        const delay = _.wait_ms - elapsed;
        _.has_pending = true;
        _.pending_at_ms = now_ms + delay;
        _.pending_arg = arg;
        return ThrottleOutcome<R> { invoked: false, scheduled_delay_ms: delay, last_result: _.last_result };
    }

    pub fn tick(*_, now_ms: u64): bool {
        if (_.has_pending && now_ms >= _.pending_at_ms) {
            _.has_pending = false;
            _.has_called = true;
            _.last_call_ms = now_ms;
            if (arg := _.pending_arg) { _.last_result = _.func(arg); }
            return true;
        }
        return false;
    }

    pub fn cancel(*_) {
        _.has_pending = false;
        _.pending_arg = null;
    }

    pub fn isPending(): bool { return _.has_pending; }
}
