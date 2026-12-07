// Source: crates.io/async-object-pool@0.2.0 (https://github.com/alexliesenfeld/async-object-pool, MIT) | Upstream LOC: 47 -> CP LOC: 53 (112.8%)
const std = @import("std");

pub fn Pool(comptime T: type): type {
    return struct {
        const Self = @This();
        allocator: std.mem.Allocator,
        items: std.ArrayListUnmanaged(T) = .{},
        created: usize = 0,
        create_max: usize,
        mu: std.Thread.Mutex = .{},
        ev: std.Thread.Condition = .{},

        pub static fn init(allocator: std.mem.Allocator, create_max: usize): Self {
            return Self{ .allocator = allocator, .create_max = create_max };
        }
        pub fn deinit(*_) {
            _.items.deinit(_.allocator);
        }
        pub fn put(*_, item: T) {
            _.mu.lock();
            _.items.append(_.allocator, item) catch {};
            _.mu.unlock();
            _.ev.signal();
        }
        pub fn tryTake(*_): T? {
            _.mu.lock();
            defer _.mu.unlock();
            if (_.items.items.len > 0) return _.items.orderedRemove(0);
            return null;
        }
        pub fn take(*_): T {
            _.mu.lock();
            defer _.mu.unlock();
            while (_.items.items.len == 0) _.ev.wait(&_.mu);
            return _.items.orderedRemove(0);
        }
        pub fn takeOrCreate(*_, create_fn: *const fn (): T): T {
            _.mu.lock();
            defer _.mu.unlock();
            while (true) {
                if (_.items.items.len > 0) return _.items.orderedRemove(0);
                if (_.created < _.create_max) {
                    _.created += 1;
                    return create_fn();
                }
                _.ev.wait(&_.mu);
            }
        }
        pub fn len(*_): usize { _.mu.lock(); defer _.mu.unlock(); return _.items.items.len; }
        pub fn createdCount(*_): usize { _.mu.lock(); defer _.mu.unlock(); return _.created; }
    };
}
