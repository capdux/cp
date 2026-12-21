// Source: npm/raf@3.4.1 (https://github.com/chrisdickinson/raf, MIT) | Upstream LOC: 81 -> CP LOC: 84 (103.7%)
// 60fps requestAnimationFrame / cancelAnimationFrame frame queue scheduler reusing performance-now.

const std = @import("std");
import { now as perfNow } from "../../performance-now/src/index.cp";

pub const FRAME_DURATION_MS: f64 = 1000.0 / 60.0;
pub const FrameCallback = *const fn (f64) void;

pub struct FrameEntry {
    pub handle: u64;
    pub callback: FrameCallback;
    pub cancelled: bool;
}

/// 60fps animation frame scheduler with handle cancellation and deterministic flushing.
pub struct RafScheduler {
    pub last: f64;
    pub next_id: u64;
    pub next_delay_ms: f64;
    pub queue: std.ArrayList(FrameEntry);

    pub static fn init(): RafScheduler {
        return RafScheduler{
            last: 0.0,
            next_id: 0,
            next_delay_ms: 0.0,
            queue: std.ArrayList(FrameEntry).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.queue.deinit(allocator);
    }

    /// Schedule a callback for the next animation frame and return its cancellation handle.
    pub fn requestAnimationFrame(*_, allocator: std.mem.Allocator, callback: FrameCallback): !u64 {
        if (_.queue.items.len == 0) {
            const cur = perfNow();
            const delta = FRAME_DURATION_MS - (cur - _.last);
            _.next_delay_ms = if (delta > 0.0) delta else 0.0;
            _.last = _.next_delay_ms + cur;
        }
        _.next_id += 1;
        try _.queue.append(allocator, FrameEntry{
            handle: _.next_id,
            callback: callback,
            cancelled: false,
        });
        return _.next_id;
    }

    /// Cancel a previously scheduled animation frame callback by handle.
    pub fn cancelAnimationFrame(*_, handle: u64) {
        for (i of 0.._.queue.items.len) {
            if (_.queue.items[i].handle == handle) {
                _.queue.items[i].cancelled = true;
            }
        }
    }

    /// Flush all queued non-cancelled callbacks for the current frame, clearing the queue first
    /// so callbacks that schedule new frames enqueue into the subsequent frame.
    pub fn flush(*_, allocator: std.mem.Allocator): !usize {
        const snapshot = try unsafe { allocator.dupe(FrameEntry, _.queue.items) };
        defer { unsafe { allocator.free(snapshot); } }
        _.queue.clearRetainingCapacity();

        let executed: usize = 0;
        const ts = _.last;
        for (entry of snapshot) {
            if (!entry.cancelled) {
                entry.callback(ts);
                executed += 1;
            }
        }
        return executed;
    }

    /// Return the number of pending (including cancelled) entries in the current frame queue.
    pub fn pendingCount(): usize {
        return _.queue.items.len;
    }
}
