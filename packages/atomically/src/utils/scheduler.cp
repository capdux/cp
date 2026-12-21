const std = @import("std");

import { ManagedVec } from "cap:col";

pub type JobCallback = fn(*anyopaque): void;

pub struct QueuedJob {
    pub callback: JobCallback,
    pub ctx: *anyopaque,
}

/// Per-path FIFO job scheduler (1:1 port of atomically's utils/scheduler.js).
pub struct Scheduler {
    pub queues: std.StringHashMap(std.ArrayList(QueuedJob)),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Scheduler {
        return Scheduler{
            queues: std.StringHashMap(std.ArrayList(QueuedJob)).init(allocator),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let it = _.queues.iterator();
        while (entry := it.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            entry.value_ptr.deinit(_.allocator);
        }
        _.queues.deinit();
    }

    pub fn schedule(*_, id: []const u8, callback: JobCallback, ctx: *anyopaque): !bool {
        if (queue_ptr := _.queues.getPtr(id)) {
            try queue_ptr.append(_.allocator, QueuedJob{ callback: callback, ctx: ctx });
            return false;
        }
        let list = ManagedVec<QueuedJob>.init(_.allocator);
        try list.push(QueuedJob{ callback: callback, ctx: ctx });
        const key_copy = try unsafe { _.allocator.dupe(u8, id) };
        try _.queues.put(key_copy, list);
        callback(ctx);
        return true;
    }

    pub fn next(*_, id: []const u8) {
        const queue_ptr = _.queues.getPtr(id) orelse return;
        if (queue_ptr.items.len > 0) {
            * = queue_ptr.orderedRemove(0);
        }
        if (queue_ptr.items.len > 0) {
            const job = queue_ptr.items[0];
            job.callback(job.ctx);
        } else {
            if (kv := _.queues.fetchRemove(id)) {
                unsafe { _.allocator.free(kv.key); }
                let val = kv.value;
                val.deinit(_.allocator);
            }
        }
    }

    pub fn pendingCount(id: []const u8): usize {
        if (queue_ptr := _.queues.getPtr(id)) return queue_ptr.items.len;
        return 0;
    }
}
