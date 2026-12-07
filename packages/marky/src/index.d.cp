// Type definitions for CP

import { osMonotonicNs, PerfClock } from "cap:perf";
export error MarkyError { EmptyName, UnknownMark }

export class PerformanceEntry {
    startTime: f64,
    name: &[]u8,
    duration: f64,
    entryType: &[]u8,
}

export class Marky {
    alloc: std.mem.Allocator,
    clock: PerfClock,
    load_ns: u64,
    marks: std.StringHashMapUnmanaged(f64),
    entries: std.ArrayList(PerformanceEntry),
    fn init(alloc: std.mem.Allocator): Marky;
    fn initWithClock(alloc: std.mem.Allocator, clock: PerfClock): Marky;
    fn deinit(_: auto);
    fn nowMs(_: auto): f64;
    fn checkName(name: &[]u8): !void;
    fn insertSorted(_: auto, item: PerformanceEntry): !void;
    fn mark(_: auto, name: &[]u8): !void;
    fn stop(_: auto, name: &[]u8): !PerformanceEntry;
    fn getEntries(): &[]PerformanceEntry;
    fn clear(_: auto);
}

