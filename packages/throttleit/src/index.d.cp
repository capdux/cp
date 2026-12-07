// Type definitions for CP

export class ThrottleOutcome {
    invoked: bool,
    scheduled_delay_ms: u64,
    last_result: R?,
}

export class Throttled {
    func: &(Arg) => R,
    wait_ms: u64,
    last_call_ms: u64,
    has_called: bool,
    has_pending: bool,
    pending_at_ms: u64,
    pending_arg: Arg?,
    last_result: R?,
    fn init(func: &(Arg) => R, wait_ms: i64): Throttled<Arg, R> ! ThrottleError;
    fn callAt(_: auto, arg: Arg, now_ms: u64): ThrottleOutcome<R>;
    fn tick(_: auto, now_ms: u64): bool;
    fn cancel(_: auto);
    fn isPending(): bool;
}

