// Type definitions for CP

import { HwTimer } from "cap:bench";
export class TimeSpan {
    start_ns: u64,
    fn start(): TimeSpan;
    fn fromStartNs(start_ns: u64): TimeSpan;
    fn nanoseconds(): u64;
    fn milliseconds(): f64;
    fn rounded(): u64;
    fn seconds(): f64;
}

export fn timeSpan(): TimeSpan;
