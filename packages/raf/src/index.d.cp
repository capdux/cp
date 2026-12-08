// Type definitions for CP

import { now as perfNow } from "../../performance-now/src/index.cp";
export class FrameEntry {
    handle: u64,
    callback: FrameCallback,
    cancelled: bool,
}

export class RafScheduler {
    last: f64,
    next_id: u64,
    next_delay_ms: f64,
    queue: std.ArrayList(FrameEntry),
    fn init(): RafScheduler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn requestAnimationFrame(_: auto, allocator: std.mem.Allocator, callback: FrameCallback): !u64;
    fn cancelAnimationFrame(_: auto, handle: u64);
    fn flush(_: auto, allocator: std.mem.Allocator): !usize;
    fn pendingCount(): usize;
}

