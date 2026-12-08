const std = @import("std");

pub type ListenerFn = *const fn (*anyopaque) void;

pub struct ListenerEntry {
    pub id: u64,
    pub ctx: *anyopaque,
    pub cb: ListenerFn,
}

/// Lightweight listener fan-out hub (matching thingies/fanout.js).
pub struct FanOut {
    allocator: std.mem.Allocator,
    next_id: u64 = 1,
    listeners: std.ArrayList(ListenerEntry) = std.ArrayList(ListenerEntry).empty,

    pub static fn init(allocator: std.mem.Allocator): FanOut {
        return FanOut { allocator: allocator };
    }

    pub fn deinit(*_) {
        _.listeners.deinit(_.allocator);
    }

    pub fn listen(*_, ctx: *anyopaque, cb: ListenerFn): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        try _.listeners.append(_.allocator, ListenerEntry { id: id, ctx: ctx, cb: cb });
        return id;
    }

    pub fn unlisten(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].id == id) {
                * = _.listeners.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn emit() {
        for (entry of _.listeners.items) {
            entry.cb(entry.ctx);
        }
    }

    pub fn listenerCount(): usize {
        return _.listeners.items.len;
    }
}

/// Reactive observable value store (matching thingies/sync.js `Value` / `val`).
pub fn Value(comptime T: type): type {
    return struct {
        value: T,
        version: u64 = 0,
        fanout: FanOut,

        pub static fn init(allocator: std.mem.Allocator, initial: T): @This() {
            return @This() {
                value: initial,
                fanout: FanOut.init(allocator),
            };
        }

        pub fn deinit(*_) {
            _.fanout.deinit();
        }

        pub fn getSnapshot(): T {
            return _.value;
        }

        pub fn getVersion(): u64 {
            return _.version;
        }

        pub fn subscribe(*_, ctx: *anyopaque, cb: ListenerFn): !u64 {
            return try _.fanout.listen(ctx, cb);
        }

        pub fn unsubscribe(*_, id: u64): bool {
            return _.fanout.unlisten(id);
        }

        pub fn next(*_, new_val: T, force: bool) {
            if (!force && std.meta.eql(_.value, new_val)) return;
            _.value = new_val;
            _.version += 1;
            _.fanout.emit();
        }
    };
}

pub enum DeferState {
    Pending,
    Resolved,
    Rejected,
}

/// Externally resolvable/rejectable future container (matching thingies/Defer.js).
pub fn Defer(comptime T: type): type {
    return struct {
        state: DeferState = DeferState.Pending,
        value: T? = null,
        err_msg: ([]const u8)? = null,

        pub static fn init(): @This() {
            return @This() {};
        }

        pub fn resolve(*_, val: T): bool {
            if (_.state != DeferState.Pending) return false;
            _.state = DeferState.Resolved;
            _.value = val;
            return true;
        }

        pub fn reject(*_, msg: []const u8): bool {
            if (_.state != DeferState.Pending) return false;
            _.state = DeferState.Rejected;
            _.err_msg = msg;
            return true;
        }

        pub fn isSettled(): bool {
            return _.state != DeferState.Pending;
        }

        pub fn getValue(): T? {
            return _.value;
        }

        pub fn getError(): ([]const u8)? {
            return _.err_msg;
        }
    };
}

/// Memoizes a zero-argument initializer so it runs at most once (matching thingies/once.js).
pub fn OnceCell(comptime T: type): type {
    return struct {
        initialized: bool = false,
        value: T? = null,

        pub static fn init(): @This() {
            return @This() {};
        }

        pub fn getOrInit(*_, factory: *const fn () T): T {
            if (!_.initialized) {
                _.value = factory();
                _.initialized = true;
            }
            return _.value.?;
        }

        pub fn isInitialized(): bool {
            return _.initialized;
        }
    };
}
