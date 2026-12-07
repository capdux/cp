// Copyright 2018 Developers of the Rand project.
// Copyright 2013-2015 The Rust Project Developers.
//
// Licensed under the Apache License, Version 2.0 or the MIT license.
// Ported 1:1 from `crates.io/rand_jitter@0.6.1` (`src/platform.rs`).

const std = @import("std");
const builtin = @import("builtin");

/// Function pointer type for a high-resolution nanosecond timer callback.
pub type TimerFn = *const fn (): u64;

/// Function pointer type for a stateful timer callback receiving an opaque context pointer.
pub type ContextTimerFn = *const fn ((*anyopaque)?): u64;

/// Returns a high-resolution nanosecond timestamp suitable for timing jitter measurement.
///
/// On Linux, uses zero-allocation vDSO `clock_gettime(.REALTIME)` and combines
/// seconds and sub-second nanoseconds as `(secs << 30) | subsec_nanos`, matching
/// upstream `rand_jitter::platform::get_nstime` (where `log2(10^9) == 29.9`, so
/// shifting by 30 is faster and loses negligible entropy).
///
/// On other POSIX platforms (macOS, BSD, etc.), falls back to `std.c.clock_gettime`.
pub fn getNstime(): u64 {
    if (comptime builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        * = std.os.linux.clock_gettime(.REALTIME, &ts);
        const sec: u64 = if (ts.sec > 0) @as(u64, @intCast(ts.sec)) else 0;
        const nsec: u64 = if (ts.nsec > 0) @as(u64, @intCast(ts.nsec)) else 0;
        return (sec << 30) | nsec;
    }
    if (comptime builtin.os.tag == .freestanding or builtin.os.tag == .wasi) {
        return 0;
    }
    let ts: std.c.timespec = undefined;
    * = std.c.clock_gettime(.REALTIME, &ts);
    const sec: u64 = if (ts.sec > 0) @as(u64, @intCast(ts.sec)) else 0;
    const nsec: u64 = if (ts.nsec > 0) @as(u64, @intCast(ts.nsec)) else 0;
    return (sec << 30) | nsec;
}

/// Returns a monotonic nanosecond timestamp via `clock_gettime(.MONOTONIC)`.
/// Useful as a custom timer in `JitterRng.newWithTimer` when NTP adjustments
/// should not interfere with monotonicity.
pub fn getMonotonicNstime(): u64 {
    if (comptime builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
        const sec: u64 = if (ts.sec > 0) @as(u64, @intCast(ts.sec)) else 0;
        const nsec: u64 = if (ts.nsec > 0) @as(u64, @intCast(ts.nsec)) else 0;
        return (sec << 30) | nsec;
    }
    if (comptime builtin.os.tag == .freestanding or builtin.os.tag == .wasi) {
        return 0;
    }
    let ts: std.c.timespec = undefined;
    * = std.c.clock_gettime(.MONOTONIC, &ts);
    const sec: u64 = if (ts.sec > 0) @as(u64, @intCast(ts.sec)) else 0;
    const nsec: u64 = if (ts.nsec > 0) @as(u64, @intCast(ts.nsec)) else 0;
    return (sec << 30) | nsec;
}
