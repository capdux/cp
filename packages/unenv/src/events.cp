// packages/unenv/src/events.cp
// Node.js EventEmitter polyfill (runtime/node/events).

const std = @import("std");

pub const DEFAULT_MAX_LISTENERS: usize = 10;

pub const EventListener = struct {
    id: u64,
    event: []u8,
    once: bool = false,
    tag: u32 = 0,
    call_count: u64 = 0,
    last_payload: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.event); }
        if (lp := _.last_payload) unsafe { alloc.free(lp); }
    }
};

pub struct UnenvEventEmitter {
    alloc: std.mem.Allocator,
    max_listeners: usize = DEFAULT_MAX_LISTENERS,
    next_id: u64 = 1,
    listeners: std.ArrayList(EventListener),
    max_listeners_warned: bool = false,

    pub static fn init(alloc: std.mem.Allocator): UnenvEventEmitter {
        return .{
            alloc: alloc,
            max_listeners: DEFAULT_MAX_LISTENERS,
            next_id: 1,
            listeners: .empty,
            max_listeners_warned: false,
        };
    }

    pub fn deinit(*_) {
        for (*l of _.listeners.items) l.deinit(_.alloc);
        _.listeners.deinit(_.alloc);
    }

    pub fn setMaxListeners(*_, n: usize): *UnenvEventEmitter {
        _.max_listeners = n;
        return _;
    }

    pub fn getMaxListeners(): usize {
        return _.max_listeners;
    }

    pub fn addListener(*_, event: []const u8, tag: u32): !u64 {
        return try _.on(event, tag);
    }

    pub fn on(*_, event: []const u8, tag: u32): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        try _.listeners.append(_.alloc, .{
            id: id,
            event: try unsafe { _.alloc.dupe(u8, event) },
            once: false,
            tag: tag,
            call_count: 0,
            last_payload: null,
        });
        if (_.max_listeners > 0 and _.listenerCount(event) > _.max_listeners) {
            _.max_listeners_warned = true;
        }
        return id;
    }

    pub fn once(*_, event: []const u8, tag: u32): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        try _.listeners.append(_.alloc, .{
            id: id,
            event: try unsafe { _.alloc.dupe(u8, event) },
            once: true,
            tag: tag,
            call_count: 0,
            last_payload: null,
        });
        return id;
    }

    pub fn prependListener(*_, event: []const u8, tag: u32): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        try _.listeners.insert(_.alloc, 0, .{
            id: id,
            event: try unsafe { _.alloc.dupe(u8, event) },
            once: false,
            tag: tag,
            call_count: 0,
            last_payload: null,
        });
        return id;
    }

    pub fn prependOnceListener(*_, event: []const u8, tag: u32): !u64 {
        const id = _.next_id;
        _.next_id += 1;
        try _.listeners.insert(_.alloc, 0, .{
            id: id,
            event: try unsafe { _.alloc.dupe(u8, event) },
            once: true,
            tag: tag,
            call_count: 0,
            last_payload: null,
        });
        return id;
    }

    pub fn removeListenerById(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].id == id) {
                _.listeners.items[i].deinit(_.alloc);
                * = _.listeners.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn off(*_, id: u64): bool {
        return _.removeListenerById(id);
    }

    pub fn removeAllListeners(*_, event: ([]const u8)?): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            const matched = if (ev := event) std.mem.eql(u8, _.listeners.items[i].event, ev) else true;
            if (matched) {
                _.listeners.items[i].deinit(_.alloc);
                * = _.listeners.orderedRemove(i);
                removed += 1;
                continue;
            }
            i += 1;
        }
        return removed;
    }

    pub fn emit(*_, event: []const u8, payload: []const u8): !bool {
        let fired: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event, event)) {
                _.listeners.items[i].call_count += 1;
                if (old := _.listeners.items[i].last_payload) unsafe { _.alloc.free(old); }
                _.listeners.items[i].last_payload = try unsafe { _.alloc.dupe(u8, payload) };
                fired += 1;
                if (_.listeners.items[i].once) {
                    _.listeners.items[i].deinit(_.alloc);
                    * = _.listeners.orderedRemove(i);
                    continue;
                }
            }
            i += 1;
        }
        return fired > 0;
    }

    pub fn listenerCount(event: []const u8): usize {
        let n: usize = 0;
        for (l of _.listeners.items) {
            if (std.mem.eql(u8, l.event, event)) n += 1;
        }
        return n;
    }

    pub fn eventNames(alloc: std.mem.Allocator): !std.ArrayList([]u8) {
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (s of out.items) unsafe { alloc.free(s); }
            out.deinit(alloc);
        }
        for (l of _.listeners.items) {
            let exists = false;
            for (prev of out.items) {
                if (std.mem.eql(u8, prev, l.event)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) try out.append(alloc, try unsafe { alloc.dupe(u8, l.event) });
        }
        return out;
    }

    pub fn totalListeners(): usize {
        return _.listeners.items.len;
    }
}
