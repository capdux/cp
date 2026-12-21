// Keep-alive configuration and timer state machine (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { EncodeError } from "./error";
import { Sse } from "./event";
import { encodeSse, encodeComment } from "./encode";

/// Default keep-alive interval: 15 seconds (in milliseconds).
pub const DEFAULT_KEEP_ALIVE_INTERVAL_MS: u64 = 15_000;

/// Configure the interval between keep-alive messages and the encoded payload
/// of each keep-alive message.
pub struct KeepAlive {
    owned_bytes: ([]u8)?,
    max_interval_ms: u64,

    /// Create a new `KeepAlive` with default 15s interval and `:\n\n` payload.
    pub static fn init(): KeepAlive {
        return KeepAlive {
            owned_bytes: null,
            max_interval_ms: DEFAULT_KEEP_ALIVE_INTERVAL_MS,
        };
    }

    /// Release any heap-allocated keep-alive payload.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_bytes != null) {
            unsafe { alloc.free(_.owned_bytes.?); }
            _.owned_bytes = null;
        }
    }

    /// Customize the interval between keep-alive messages in milliseconds.
    pub fn withIntervalMs(*_, ms: u64) {
        _.max_interval_ms = ms;
    }

    /// Return the configured interval in milliseconds.
    pub fn intervalMs(): u64 {
        return _.max_interval_ms;
    }

    /// Return the encoded keep-alive bytes.
    pub fn payload(): []const u8 {
        return _.owned_bytes ?? ":\n\n";
    }

    /// Customize the keep-alive payload using an `Sse` event.
    pub fn withEvent(*_, alloc: std.mem.Allocator, event: *const Sse) -> EncodeError!void {
        const encoded = try encodeSse(alloc, event);
        if (_.owned_bytes != null) {
            unsafe { alloc.free(_.owned_bytes.?); }
        }
        _.owned_bytes = encoded;
    }

    /// Customize the keep-alive payload using a comment string.
    pub fn withComment(*_, alloc: std.mem.Allocator, comment: []const u8) -> anyerror!void {
        const encoded = try encodeComment(alloc, comment);
        if (_.owned_bytes != null) {
            unsafe { alloc.free(_.owned_bytes.?); }
        }
        _.owned_bytes = encoded;
    }
}

/// Deterministic clock-driven timer for keep-alive deadlines (in milliseconds).
pub struct KeepAliveTimer {
    interval_ms: u64,
    next_deadline_ms: u64,
    enabled: bool,

    /// Create a disabled (`NeverTimer`) timer that never fires.
    pub static fn never(): KeepAliveTimer {
        return KeepAliveTimer {
            interval_ms: 0,
            next_deadline_ms: 0,
            enabled: false,
        };
    }

    /// Create an active timer armed at `now_ms + interval_ms`.
    pub static fn init(interval_ms: u64, now_ms: u64): KeepAliveTimer {
        return KeepAliveTimer {
            interval_ms: interval_ms,
            next_deadline_ms: now_ms + interval_ms,
            enabled: true,
        };
    }

    /// Reset the deadline to `now_ms + interval_ms`.
    pub fn reset(*_, now_ms: u64) {
        if (_.enabled) {
            _.next_deadline_ms = now_ms + _.interval_ms;
        }
    }

    /// Check if the timer has fired at `now_ms`. If so, rearms it and returns `true`.
    pub fn pollReady(*_, now_ms: u64): bool {
        if (!_.enabled) return false;
        if (now_ms >= _.next_deadline_ms) {
            _.next_deadline_ms = now_ms + _.interval_ms;
            return true;
        }
        return false;
    }
}

/// Combines a `KeepAlive` payload with a `KeepAliveTimer`.
pub struct KeepAliveStream {
    pub keep_alive: KeepAlive,
    pub timer: KeepAliveTimer,

    pub static fn init(keep_alive: KeepAlive, now_ms: u64): KeepAliveStream {
        const interval = keep_alive.intervalMs();
        return KeepAliveStream {
            keep_alive: keep_alive,
            timer: KeepAliveTimer.init(interval, now_ms),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.keep_alive.deinit(alloc);
    }

    pub fn reset(*_, now_ms: u64) {
        _.timer.reset(now_ms);
    }

    /// Poll for a keep-alive frame at `now_ms`; returns owned copy of payload if ready.
    pub fn pollEvent(*_, alloc: std.mem.Allocator, now_ms: u64): (([]u8)?) ! anyerror {
        if (!_.timer.pollReady(now_ms)) {
            return null;
        }
        return try unsafe { alloc.dupe(u8, _.keep_alive.payload()) };
    }
}
