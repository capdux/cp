// Capability-based clocks and time helpers (mirrors cap-std/src/time/).
const std = @import("std");
import {
    AmbientAuthority,
    Duration,
    Instant,
    MonotonicClock,
    SystemClock,
    SystemTime,
    SystemTimeSpec,
} from "cap-primitives";

/// Capability-based `SystemClock` re-export and convenience stopwatch wrapper.
pub struct Stopwatch {
    clock: MonotonicClock;
    started_at: Instant;

    pub static fn start(clock: MonotonicClock): Stopwatch {
        return .{
            .clock = clock,
            .started_at = clock.now(),
        };
    }

    pub fn elapsed(): Duration {
        return _.clock.elapsed(_.started_at);
    }

    pub fn reset(*_): Duration {
        const now = _.clock.now();
        const dur = now.durationSince(_.started_at);
        _.started_at = now;
        return dur;
    }
}

/// Acquire a capability-gated `SystemClock` using explicit `AmbientAuthority`.
pub fn newSystemClock(auth: AmbientAuthority): SystemClock {
    return SystemClock.init(auth);
}

/// Acquire a capability-gated `MonotonicClock` using explicit `AmbientAuthority`.
pub fn newMonotonicClock(auth: AmbientAuthority): MonotonicClock {
    return MonotonicClock.init(auth);
}
