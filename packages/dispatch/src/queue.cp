// Serial & concurrent dispatch queues (`Queue`, `QueuePriority`, `QueueAttribute`, `SuspendGuard`).
const std = @import("std");
import { Group } from "./group.cp";

pub const QueueError = error{
    QueueSuspended,
    InvalidLabel,
    OutOfMemory,
};

pub const QueuePriority = enum(i32) {
    high = 2,
    default = 0,
    low = -2,
    background = -32768,

    pub fn label(): []const u8 {
        return switch (_) {
            .high => "com.apple.root.high-priority",
            .default => "com.apple.root.default-priority",
            .low => "com.apple.root.low-priority",
            .background => "com.apple.root.background-priority",
        };
    }

    pub fn qosWeight(): u32 {
        return switch (_) {
            .high => 100,
            .default => 50,
            .low => 20,
            .background => 5,
        };
    }
};

pub const QueueAttribute = enum {
    serial,
    concurrent,

    pub fn isConcurrent(): bool {
        return _ == .concurrent;
    }

    pub fn isSerial(): bool {
        return _ == .serial;
    }
};

pub struct QueuedWork {
    pub ctx_ptr: *anyopaque,
    pub invoke: *const fn (*anyopaque) void,
    pub is_barrier: bool,
    pub delay_ms: u64,
}

pub struct QueueStats {
    pub executed_sync: u64,
    pub executed_async: u64,
    pub executed_barriers: u64,
    pub executed_apply: u64,
    pub pending_items: usize,
    pub suspended: bool,
}

pub struct Queue {
    pub allocator: std.mem.Allocator,
    pub label_str: []const u8,
    pub attr: QueueAttribute,
    pub priority: QueuePriority,
    pub suspend_count: usize,
    pub pending: std.ArrayListUnmanaged(QueuedWork),
    pub executed_sync: u64,
    pub executed_async: u64,
    pub executed_barriers: u64,
    pub executed_apply: u64,

    pub static fn create(allocator: std.mem.Allocator, queue_label: []const u8, attr: QueueAttribute): Queue {
        return Queue{
            .allocator = allocator,
            .label_str = queue_label,
            .attr = attr,
            .priority = .default,
            .suspend_count = 0,
            .pending = std.ArrayListUnmanaged(QueuedWork).empty,
            .executed_sync = 0,
            .executed_async = 0,
            .executed_barriers = 0,
            .executed_apply = 0,
        };
    }

    pub static fn global(allocator: std.mem.Allocator, priority: QueuePriority): Queue {
        let q = Queue.create(allocator, priority.label(), .concurrent);
        q.priority = priority;
        return q;
    }

    pub static fn main(allocator: std.mem.Allocator): Queue {
        return Queue.create(allocator, "com.apple.main-thread", .serial);
    }

    pub fn deinit(*_) {
        _.pending.deinit(_.allocator);
    }

    pub fn label(): []const u8 {
        return _.label_str;
    }

    pub fn attribute(): QueueAttribute {
        return _.attr;
    }

    pub fn isSuspended(): bool {
        return _.suspend_count > 0;
    }

    pub fn suspendQueue(*_): SuspendGuard {
        _.suspend_count += 1;
        return SuspendGuard{ .queue = _, .resumed = false };
    }

    pub fn resumeQueue(*_) {
        if (_.suspend_count > 0) {
            _.suspend_count -= 1;
        }
        if (_.suspend_count == 0) {
            _.drain();
        }
    }

    pub fn drain(*_) {
        if (_.suspend_count > 0) return;
        let i: usize = 0;
        while (i < _.pending.items.len) {
            const item = _.pending.items[i];
            item.invoke(item.ctx_ptr);
            if (item.is_barrier) {
                _.executed_barriers += 1;
            } else {
                _.executed_async += 1;
            }
            i += 1;
        }
        _.pending.clearRetainingCapacity();
    }

    pub fn execSync(*_, comptime R: type, ctx: anytype, work: *const fn (@TypeOf(ctx)) R): R {
        _.executed_sync += 1;
        return work(ctx);
    }

    pub fn execAsync(*_, ctx_ptr: *anyopaque, invoke: *const fn (*anyopaque) void): !void {
        if (_.suspend_count > 0) {
            try _.pending.append(_.allocator, QueuedWork{
                .ctx_ptr = ctx_ptr,
                .invoke = invoke,
                .is_barrier = false,
                .delay_ms = 0,
            });
            return;
        }
        invoke(ctx_ptr);
        _.executed_async += 1;
    }

    pub fn execAfterMs(*_, delay_ms: u64, ctx_ptr: *anyopaque, invoke: *const fn (*anyopaque) void): !void {
        if (_.suspend_count > 0) {
            try _.pending.append(_.allocator, QueuedWork{
                .ctx_ptr = ctx_ptr,
                .invoke = invoke,
                .is_barrier = false,
                .delay_ms = delay_ms,
            });
            return;
        }
        invoke(ctx_ptr);
        _.executed_async += 1;
    }

    pub fn barrierSync(*_, comptime R: type, ctx: anytype, work: *const fn (@TypeOf(ctx)) R): R {
        _.drain();
        _.executed_barriers += 1;
        return work(ctx);
    }

    pub fn barrierAsync(*_, ctx_ptr: *anyopaque, invoke: *const fn (*anyopaque) void): !void {
        if (_.suspend_count > 0) {
            try _.pending.append(_.allocator, QueuedWork{
                .ctx_ptr = ctx_ptr,
                .invoke = invoke,
                .is_barrier = true,
                .delay_ms = 0,
            });
            return;
        }
        invoke(ctx_ptr);
        _.executed_barriers += 1;
    }

    pub fn apply(*_, iterations: usize, ctx: anytype, work: *const fn (@TypeOf(ctx), usize) void) {
        let i: usize = 0;
        while (i < iterations) {
            work(ctx, i);
            i += 1;
        }
        _.executed_apply += @as(u64, @intCast(iterations));
    }

    pub fn forEach(*_, comptime T: type, slice: []T, ctx: anytype, work: *const fn (@TypeOf(ctx), *T) void) {
        let i: usize = 0;
        while (i < slice.len) {
            work(ctx, &slice[i]);
            i += 1;
        }
        _.executed_apply += @as(u64, @intCast(slice.len));
    }

    pub fn map(*_, comptime T: type, comptime U: type, allocator: std.mem.Allocator, slice: []const T, ctx: anytype, f: *const fn (@TypeOf(ctx), T) U): ![]U {
        let out = try unsafe { allocator.alloc(U, slice.len) };
        let i: usize = 0;
        while (i < slice.len) {
            out[i] = f(ctx, slice[i]);
            i += 1;
        }
        _.executed_apply += @as(u64, @intCast(slice.len));
        return out;
    }

    pub fn execAsyncInGroup(*_, group: *Group, ctx_ptr: *anyopaque, invoke: *const fn (*anyopaque) void): !void {
        let g = group.enter();
        defer g.drop();
        try _.execAsync(ctx_ptr, invoke);
    }

    pub fn stats(): QueueStats {
        return QueueStats{
            .executed_sync = _.executed_sync,
            .executed_async = _.executed_async,
            .executed_barriers = _.executed_barriers,
            .executed_apply = _.executed_apply,
            .pending_items = _.pending.items.len,
            .suspended = _.suspend_count > 0,
        };
    }
}

pub struct SuspendGuard {
    pub queue: *Queue,
    pub resumed: bool,

    pub fn resumeNow(*_) {
        if (!_.resumed) {
            _.resumed = true;
            _.queue.resumeQueue();
        }
    }
}
