// Source: npm/strict-event-emitter@0.5.1 (https://github.com/open-draft/strict-event-emitter, MIT) | Upstream LOC: 171 -> CP LOC: 195 (114.0%)
const std = @import("std");

pub const EmitterError = error { OutOfMemory };
pub type ListenerFn = *const fn (usize, []const u8): void;

pub struct ListenerEntry {
    pub cb: ListenerFn,
    pub ctx: usize = 0,
    pub once: bool = false,
}

pub struct MemoryLeakError {
    pub name: []const u8 = "MaxListenersExceededWarning",
    pub event_type: []const u8 = "",
    pub count: usize = 0,

    pub fn formatMessage(buf: []u8): []const u8 {
        return std.fmt.bufPrint(
            buf,
            "Possible EventEmitter memory leak detected. {d} {s} listeners added. Use emitter.setMaxListeners() to increase limit",
            .{ _.count, _.event_type },
        ) catch "MaxListenersExceededWarning";
    }
}

pub struct Emitter {
    pub const defaultMaxListeners: usize = 10;

    alloc: std.mem.Allocator,
    events: std.StringHashMapUnmanaged(std.ArrayListUnmanaged(ListenerEntry)) = .empty,
    max_listeners: usize = defaultMaxListeners,
    pub has_warned_about_potential_memory_leak: bool = false,
    pub last_leak_warning: MemoryLeakError? = null,

    pub static fn init(alloc: std.mem.Allocator): Emitter {
        return Emitter { alloc: alloc };
    }

    pub fn deinit(*_) {
        let it = _.events.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            entry.value_ptr.deinit(_.alloc);
        }
        _.events.deinit(_.alloc);
    }

    pub static fn staticListenerCount(emitter: *const Emitter, event_name: []const u8): usize {
        return emitter.listenerCount(event_name);
    }

    pub fn setMaxListeners(*_, max_listeners: usize): *Emitter {
        _.max_listeners = max_listeners;
        return _;
    }

    pub fn getMaxListeners(): usize {
        return _.max_listeners;
    }

    pub fn eventNames(alloc: std.mem.Allocator): ([][]const u8) ! EmitterError {
        let out: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer out.deinit(alloc);
        let it = _.events.iterator();
        while (entry := it.next()) {
            if (entry.value_ptr.items.len > 0) {
                try out.append(alloc, entry.key_ptr.*);
            }
        }
        return out.toOwnedSlice(alloc);
    }

    fn emitInternalEvent(*_, internal_name: []const u8, event_name: []const u8) {
        if (std.mem.eql(u8, internal_name, event_name)) return;
        * = _.emit(internal_name, event_name);
    }

    fn ensureList(*_, event_name: []const u8): (*std.ArrayListUnmanaged(ListenerEntry)) ! EmitterError {
        if (existing := _.events.getPtr(event_name)) return existing;
        const dup_key = try unsafe { _.alloc.dupe(u8, event_name) };
        errdefer { unsafe { _.alloc.free(dup_key); } }
        try _.events.put(_.alloc, dup_key, .empty);
        return _.events.getPtr(dup_key).?;
    }

    fn checkMemoryLeak(*_, event_name: []const u8) {
        const count = _.listenerCount(event_name);
        if (_.max_listeners > 0 && count > _.max_listeners && !_.has_warned_about_potential_memory_leak) {
            _.has_warned_about_potential_memory_leak = true;
            const stored_key = _.events.getKey(event_name) orelse event_name;
            _.last_leak_warning = MemoryLeakError {
                event_type: stored_key,
                count: count,
            };
        }
    }

    pub fn emit(*_, event_name: []const u8, payload: []const u8): bool {
        const list_ptr = _.events.getPtr(event_name) orelse return false;
        if (list_ptr.items.len == 0) return false;
        const snapshot = unsafe { _.alloc.dupe(ListenerEntry, list_ptr.items) } catch return false;
        defer { unsafe { _.alloc.free(snapshot); } }
        for (entry of snapshot) {
            if (entry.once) {
                * = _.removeListener(event_name, entry.cb, entry.ctx);
            }
            entry.cb(entry.ctx, payload);
        }
        return true;
    }

    pub fn addListener(*_, event_name: []const u8, cb: ListenerFn, ctx: usize): (*Emitter) ! EmitterError {
        _.emitInternalEvent("newListener", event_name);
        const list = try _.ensureList(event_name);
        try list.append(_.alloc, ListenerEntry { cb: cb, ctx: ctx, once: false });
        _.checkMemoryLeak(event_name);
        return _;
    }

    pub fn on(*_, event_name: []const u8, cb: ListenerFn, ctx: usize): (*Emitter) ! EmitterError {
        return _.addListener(event_name, cb, ctx);
    }

    pub fn once(*_, event_name: []const u8, cb: ListenerFn, ctx: usize): (*Emitter) ! EmitterError {
        _.emitInternalEvent("newListener", event_name);
        const list = try _.ensureList(event_name);
        try list.append(_.alloc, ListenerEntry { cb: cb, ctx: ctx, once: true });
        _.checkMemoryLeak(event_name);
        return _;
    }

    pub fn prependListener(*_, event_name: []const u8, cb: ListenerFn, ctx: usize): (*Emitter) ! EmitterError {
        const list = try _.ensureList(event_name);
        try list.insert(_.alloc, 0, ListenerEntry { cb: cb, ctx: ctx, once: false });
        return _;
    }

    pub fn prependOnceListener(*_, event_name: []const u8, cb: ListenerFn, ctx: usize): (*Emitter) ! EmitterError {
        const list = try _.ensureList(event_name);
        try list.insert(_.alloc, 0, ListenerEntry { cb: cb, ctx: ctx, once: true });
        return _;
    }

    pub fn removeListener(*_, event_name: []const u8, cb: ListenerFn, ctx: usize): *Emitter {
        if (list := _.events.getPtr(event_name)) {
            for (i of 0..list.items.len) {
                if (list.items[i].cb == cb && list.items[i].ctx == ctx) {
                    * = list.orderedRemove(i);
                    _.emitInternalEvent("removeListener", event_name);
                    break;
                }
            }
        }
        return _;
    }

    pub fn off(*_, event_name: []const u8, cb: ListenerFn, ctx: usize): *Emitter {
        return _.removeListener(event_name, cb, ctx);
    }

    pub fn removeAllListeners(*_, event_name: ([]const u8)?): *Emitter {
        if (name := event_name) {
            if (kv := _.events.fetchRemove(name)) {
                unsafe { _.alloc.free(kv.key); }
                let val = kv.value;
                val.deinit(_.alloc);
            }
        } else {
            let it = _.events.iterator();
            while (entry := it.next()) {
                unsafe { _.alloc.free(entry.key_ptr.*); }
                entry.value_ptr.deinit(_.alloc);
            }
            _.events.clearRetainingCapacity();
        }
        return _;
    }

    pub fn listeners(alloc: std.mem.Allocator, event_name: []const u8): ([]ListenerEntry) ! EmitterError {
        if (list := _.events.get(event_name)) {
            return unsafe { alloc.dupe(ListenerEntry, list.items) };
        }
        return unsafe { alloc.alloc(ListenerEntry, 0) };
    }

    pub fn listenerCount(event_name: []const u8): usize {
        if (list := _.events.get(event_name)) return list.items.len;
        return 0;
    }

    pub fn rawListeners(alloc: std.mem.Allocator, event_name: []const u8): ([]ListenerEntry) ! EmitterError {
        return _.listeners(alloc, event_name);
    }
}
