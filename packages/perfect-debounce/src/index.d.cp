// Type definitions for CP

export error DebounceError { InvalidWait }

export class DebounceOptions {
    leading: bool,
    trailing: bool,
}

export enum CallAction {
    InvokeLeading,
    CoalescedInFlight,
    Scheduled
}

export class TickResult {
    fired: bool,
    invoke_arg: T?,
    resolved_waiters: usize,
    used_leading_value: bool,
}

export class Debounced {
    wait_ms: i64,
    options: DebounceOptions,
    deadline_ms: i64?,
    in_flight: bool,
    trailing_arg: T?,
    pending_arg: T?,
    has_leading_value: bool,
    waiters: usize,
    invoke_count: usize,
    fn init(wait_ms: f64, options: DebounceOptions): Debounced<T> ! DebounceError;
    fn call(_: auto, now_ms: i64, arg: T): CallAction;
    fn tick(_: auto, now_ms: i64): TickResult<T>;
    fn finish(_: auto): T?;
    fn isPending(): bool;
    fn cancel(_: auto);
    fn flush(_: auto): T?;
}

