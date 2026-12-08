const std = @import("std");

pub const MicrotaskFn = *const fn (ctx: ?*anyopaque, arg0: usize, arg1: usize) void;

pub struct Microtask {
    pub run: MicrotaskFn,
    pub ctx: (*anyopaque)? = null,
    pub arg0: usize = 0,
    pub arg1: usize = 0,
}

pub struct AsapQueue {
    allocator: std.mem.Allocator,
    tasks: std.ArrayListUnmanaged(Microtask),
    head: usize = 0,
    flushing: bool = false,

    pub static fn init(allocator: std.mem.Allocator): AsapQueue {
        return AsapQueue{ .allocator = allocator, .tasks = .empty };
    }

    pub fn deinit(*_) {
        _.tasks.deinit(_.allocator);
    }

    pub fn enqueue(*_, task: Microtask): !void {
        try _.tasks.append(_.allocator, task);
    }

    pub fn pendingCount(): usize {
        if (_.head >= _.tasks.items.len) return 0;
        return _.tasks.items.len - _.head;
    }

    pub fn flush(*_): usize {
        if (_.flushing) return 0;
        _.flushing = true;
        let executed: usize = 0;
        while (_.head < _.tasks.items.len) {
            const task = _.tasks.items[_.head];
            _.head += 1;
            task.run(task.ctx, task.arg0, task.arg1);
            executed += 1;
        }
        _.tasks.clearRetainingCapacity();
        _.head = 0;
        _.flushing = false;
        return executed;
    }
}
