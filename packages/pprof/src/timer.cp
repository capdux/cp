// Sampling timer and report timing metadata.
// Mirrors crates.io/pprof src/timer.rs.

const std = @import("std");

pub const MAX_FREQUENCY_HZ: i32 = 1000000;
pub const DEFAULT_FREQUENCY_HZ: i32 = 99;

/// POSIX-compatible timeval structure.
pub struct Timeval {
    pub tvSec: i64;
    pub tvUsec: i64;

    pub static fn fromFrequency(freqHz: i32): !Timeval {
        if (freqHz <= 0 or freqHz > MAX_FREQUENCY_HZ) {
            return error.InvalidFrequency;
        }
        const periodUsec: i64 = @divTrunc(@as(i64, 1000000), @as(i64, freqHz));
        const sec = @divTrunc(periodUsec, 1000000);
        const usec = @rem(periodUsec, 1000000);
        return Timeval{
            .tvSec = sec,
            .tvUsec = if (sec == 0 and usec == 0) 1 else usec,
        };
    }

    pub fn totalUsec(): i64 {
        return _.tvSec * 1000000 + _.tvUsec;
    }

    pub fn totalNanos(): i64 {
        return _.totalUsec() * 1000;
    }
}

/// Interval timer configuration matching POSIX `itimerval`.
pub struct Itimerval {
    pub itInterval: Timeval;
    pub itValue: Timeval;

    pub static fn fromFrequency(freqHz: i32): !Itimerval {
        const tv = try Timeval.fromFrequency(freqHz);
        return Itimerval{
            .itInterval = tv,
            .itValue = tv,
        };
    }

    pub static fn disabled(): Itimerval {
        return Itimerval{
            .itInterval = Timeval{ .tvSec = 0, .tvUsec = 0 },
            .itValue = Timeval{ .tvSec = 0, .tvUsec = 0 },
        };
    }
}

/// Timing metadata captured for a profiling session and embedded into reports/protobuf.
pub struct ReportTiming {
    pub frequency: i32;
    pub startTimeNanos: i64;
    pub durationNanos: i64;

    pub static fn init(frequency: i32, startTimeNanos: i64, durationNanos: i64): ReportTiming {
        return ReportTiming{
            .frequency = frequency,
            .startTimeNanos = startTimeNanos,
            .durationNanos = durationNanos,
        };
    }

    pub fn periodNanos(): i64 {
        if (_.frequency <= 0) {
            return 0;
        }
        return @divTrunc(@as(i64, 1000000000), @as(i64, _.frequency));
    }
}

/// Tracks profiling session frequency, interval, start timestamp, and elapsed duration.
pub struct Timer {
    pub frequency: i32;
    pub interval: Itimerval;
    pub startTimeNanos: i64;
    pub stopTimeNanos: i64;
    pub running: bool;

    pub static fn init(frequency: i32): !Timer {
        const iv = try Itimerval.fromFrequency(frequency);
        return Timer{
            .frequency = frequency,
            .interval = iv,
            .startTimeNanos = 0,
            .stopTimeNanos = 0,
            .running = false,
        };
    }

    pub fn start(*_, nowNanos: i64) {
        _.startTimeNanos = nowNanos;
        _.stopTimeNanos = nowNanos;
        _.running = true;
    }

    pub fn stop(*_, nowNanos: i64) {
        _.stopTimeNanos = nowNanos;
        _.running = false;
    }

    pub fn elapsedNanos(nowNanos: i64): i64 {
        const endTs = if (_.running) nowNanos else _.stopTimeNanos;
        if (endTs <= _.startTimeNanos) {
            return 0;
        }
        return endTs - _.startTimeNanos;
    }

    pub fn timing(nowNanos: i64): ReportTiming {
        return ReportTiming.init(_.frequency, _.startTimeNanos, _.elapsedNanos(nowNanos));
    }
}
