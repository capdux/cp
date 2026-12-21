// Source: npm/throat@6.0.2 (https://github.com/ForbesLindesay/throat, MIT) | Upstream LOC: 145 -> CP LOC: 150 (103.4%)
const std = @import("std");

pub const BLOCK_SIZE: usize = 64;

pub struct Delayed {
    pub id: u64,
    pub task: *const fn ((*anyopaque)?) void,
    pub ctx: (*anyopaque)? = null,
}

pub struct BlockQueue {
    alloc: std.mem.Allocator,
    s1: std.ArrayList(*[BLOCK_SIZE]Delayed),
    s2: std.ArrayList(*[BLOCK_SIZE]Delayed),
    push_block: *[BLOCK_SIZE]Delayed,
    shift_block: *[BLOCK_SIZE]Delayed,
    push_index: usize = 0,
    shift_index: usize = 0,
    count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): BlockQueue! {
        const first = try unsafe { alloc.create([BLOCK_SIZE]Delayed) };
        return BlockQueue {
            alloc: alloc,
            s1: .empty,
            s2: .empty,
            push_block: first,
            shift_block: first,
        };
    }

    pub fn deinit(*_) {
        for (blk of _.s1.items) { unsafe { _.alloc.destroy(blk); } }
        for (blk of _.s2.items) { unsafe { _.alloc.destroy(blk); } }
        unsafe { _.alloc.destroy(_.shift_block); }
        _.s1.deinit(_.alloc);
        _.s2.deinit(_.alloc);
    }

    pub fn push(*_, value: Delayed): void! {
        if (_.push_index == BLOCK_SIZE) {
            _.push_index = 0;
            const next_blk = try unsafe { _.alloc.create([BLOCK_SIZE]Delayed) };
            try _.s1.append(_.alloc, next_blk);
            _.push_block = next_blk;
        }
        _.push_block[_.push_index] = value;
        _.push_index += 1;
        _.count += 1;
    }

    pub fn shift(*_): Delayed? {
        if (_.shift_index == BLOCK_SIZE) {
            if (_.s2.items.len == 0) {
                if (_.s1.items.len == 0) return null;
                std.mem.reverse(*[BLOCK_SIZE]Delayed, _.s1.items);
                const tmp = _.s1;
                _.s1 = _.s2;
                _.s2 = tmp;
            }
            unsafe { _.alloc.destroy(_.shift_block); }
            _.shift_index = 0;
            _.shift_block = _.s2.pop().?;
        }
        if (_.push_block == _.shift_block && _.push_index == _.shift_index) return null;
        const result = _.shift_block[_.shift_index];
        _.shift_index += 1;
        _.count -= 1;
        return result;
    }

    pub fn len(): usize { return _.count; }
}

pub struct Throat {
    limit: usize,
    available: usize,
    active: usize = 0,
    completed: usize = 0,
    next_id: u64 = 1,
    queue: BlockQueue,

    pub static fn init(alloc: std.mem.Allocator, size: usize): Throat! {
        if (size == 0) return error.InvalidSize;
        return Throat {
            limit: size,
            available: size,
            queue: try BlockQueue.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.queue.deinit();
    }

    pub fn tryAcquire(*_): bool {
        if (_.available == 0) return false;
        _.available -= 1;
        _.active += 1;
        return true;
    }

    pub fn submit(*_, task: *const fn ((*anyopaque)?) void, ctx: (*anyopaque)?): bool! {
        const id = _.next_id;
        _.next_id += 1;
        if (_.available > 0) {
            _.available -= 1;
            _.active += 1;
            task(ctx);
            return true;
        }
        try _.queue.push(Delayed { id: id, task: task, ctx: ctx });
        return false;
    }

    pub fn release(*_): bool {
        if (_.active > 0) _.completed += 1;
        if (next := _.queue.shift()) {
            next.task(next.ctx);
            return true;
        }
        if (_.active > 0) {
            _.active -= 1;
            _.available += 1;
        }
        return false;
    }

    pub fn activeCount(): usize { return _.active; }
    pub fn pendingCount(): usize { return _.queue.len(); }
    pub fn availableSlots(): usize { return _.available; }
    pub fn completedCount(): usize { return _.completed; }
    pub fn maxConcurrency(): usize { return _.limit; }
}

pub struct BoundThroat {
    inner: Throat,
    task: *const fn ((*anyopaque)?) void,

    pub static fn init(alloc: std.mem.Allocator, size: usize, task: *const fn ((*anyopaque)?) void): BoundThroat! {
        return BoundThroat { inner: try Throat.init(alloc, size), task: task };
    }
    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn call(*_, ctx: (*anyopaque)?): bool! { return _.inner.submit(_.task, ctx); }
    pub fn release(*_): bool { return _.inner.release(); }
}

pub fn throat(alloc: std.mem.Allocator, size: usize): Throat! { return Throat.init(alloc, size); }
pub fn throatBound(alloc: std.mem.Allocator, size: usize, task: *const fn ((*anyopaque)?) void): BoundThroat! { return BoundThroat.init(alloc, size, task); }
