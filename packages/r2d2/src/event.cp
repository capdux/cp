// Event subscriptions and lifecycle hooks for r2d2 connection pools.

import { Duration } from "cap:time/clock";

/// Information about a connection acquire event.
pub struct AcquireEvent {
    id: u64;

    pub static fn init(id: u64): AcquireEvent {
        return .{ .id = id };
    }

    /// Returns the ID of the newly acquired connection.
    pub fn connectionId(): u64 {
        return _.id;
    }
}

/// Information about a connection release event.
pub struct ReleaseEvent {
    id: u64;
    age_val: Duration;

    pub static fn init(id: u64, age_val: Duration): ReleaseEvent {
        return .{ .id = id, .age_val = age_val };
    }

    /// Returns the ID of the released connection.
    pub fn connectionId(): u64 {
        return _.id;
    }

    /// Returns the total lifetime age of the connection.
    pub fn age(): Duration {
        return _.age_val;
    }
}

/// Information about a connection checkout event.
pub struct CheckoutEvent {
    id: u64;
    dur: Duration;

    pub static fn init(id: u64, dur: Duration): CheckoutEvent {
        return .{ .id = id, .dur = dur };
    }

    /// Returns the ID of the checked-out connection.
    pub fn connectionId(): u64 {
        return _.id;
    }

    /// Returns the time taken to check out the connection.
    pub fn duration(): Duration {
        return _.dur;
    }
}

/// Information about a checkout timeout event.
pub struct TimeoutEvent {
    timeout_val: Duration;

    pub static fn init(timeout_val: Duration): TimeoutEvent {
        return .{ .timeout_val = timeout_val };
    }

    /// Returns the timeout duration of the failed checkout attempt.
    pub fn timeout(): Duration {
        return _.timeout_val;
    }
}

/// Information about a connection checkin event.
pub struct CheckinEvent {
    id: u64;
    dur: Duration;

    pub static fn init(id: u64, dur: Duration): CheckinEvent {
        return .{ .id = id, .dur = dur };
    }

    /// Returns the ID of the checked-in connection.
    pub fn connectionId(): u64 {
        return _.id;
    }

    /// Returns the duration the connection was checked out.
    pub fn duration(): Duration {
        return _.dur;
    }
}

pub const EventCtx = (*anyopaque)?;
pub const AcquireCallback = *const fn (EventCtx, AcquireEvent) void;
pub const ReleaseCallback = *const fn (EventCtx, ReleaseEvent) void;
pub const CheckoutCallback = *const fn (EventCtx, CheckoutEvent) void;
pub const TimeoutCallback = *const fn (EventCtx, TimeoutEvent) void;
pub const CheckinCallback = *const fn (EventCtx, CheckinEvent) void;

/// Polymorphic event handler mirroring upstream `HandleEvent` trait.
pub struct EventHandler {
    ctx: EventCtx = null;
    on_acquire: (AcquireCallback)? = null;
    on_release: (ReleaseCallback)? = null;
    on_checkout: (CheckoutCallback)? = null;
    on_timeout: (TimeoutCallback)? = null;
    on_checkin: (CheckinCallback)? = null;

    /// Returns a no-op event handler (`NopEventHandler`).
    pub static fn nop(): EventHandler {
        return .{};
    }

    pub fn handleAcquire(event: AcquireEvent) {
        if (cb := _.on_acquire) cb(_.ctx, event);
    }

    pub fn handleRelease(event: ReleaseEvent) {
        if (cb := _.on_release) cb(_.ctx, event);
    }

    pub fn handleCheckout(event: CheckoutEvent) {
        if (cb := _.on_checkout) cb(_.ctx, event);
    }

    pub fn handleTimeout(event: TimeoutEvent) {
        if (cb := _.on_timeout) cb(_.ctx, event);
    }

    pub fn handleCheckin(event: CheckinEvent) {
        if (cb := _.on_checkin) cb(_.ctx, event);
    }
}

/// Convenience marker struct matching upstream `NopEventHandler`.
pub struct NopEventHandler {
    pub static fn handler(): EventHandler {
        return EventHandler.nop();
    }
}
