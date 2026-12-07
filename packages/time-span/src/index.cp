// Source: npm/time-span@5.1.0 (https://github.com/sindresorhus/time-span, MIT) | Upstream LOC: 23 -> CP LOC: 27 (117.4%)
import { HwTimer } from "cap:bench";

pub struct TimeSpan {
    pub start_ns: u64;

    pub static fn start(): TimeSpan {
        return TimeSpan { start_ns: HwTimer.nowNs() };
    }
    pub static fn fromStartNs(start_ns: u64): TimeSpan {
        return TimeSpan { start_ns: start_ns };
    }
    pub fn nanoseconds(): u64 {
        const now = HwTimer.nowNs();
        return if (now >= _.start_ns) (now - _.start_ns) else 0;
    }
    pub fn milliseconds(): f64 {
        return @as(f64, @floatFromInt(_.nanoseconds())) / 1_000_000.0;
    }
    pub fn rounded(): u64 {
        return @intFromFloat(@round(_.milliseconds()));
    }
    pub fn seconds(): f64 {
        return @as(f64, @floatFromInt(_.nanoseconds())) / 1_000_000_000.0;
    }
}
pub fn timeSpan(): TimeSpan { return TimeSpan.start(); }
