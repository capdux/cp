const std = @import("std");

import { ManagedVec } from "cap:col";

pub type EventHandler = *const fn (*anyopaque, []const u8) void;

pub struct ListenerRecord {
    pub id: u64,
    pub event: []u8,
    pub ctx: *anyopaque,
    pub cb: EventHandler,
    pub once: bool,
}

/// EventEmitter3-compatible event bus (port of metro-runtime/src/modules/vendor/eventemitter3.js).
pub struct EventEmitter3 {
    allocator: std.mem.Allocator,
    next_id: u64 = 1,
    records: std.ArrayList(ListenerRecord) = std.ArrayList(ListenerRecord).empty,

    pub static fn init(allocator: std.mem.Allocator): EventEmitter3 {
        return EventEmitter3 { allocator: allocator };
    }

    pub fn deinit(*_) {
        for (rec of _.records.items) {
            unsafe { _.allocator.free(rec.event); }
        }
        _.records.deinit(_.allocator);
    }

    pub fn on(*_, event: []const u8, ctx: *anyopaque, cb: EventHandler): !u64 {
        return try _.addRecord(event, ctx, cb, false);
    }

    pub fn addListener(*_, event: []const u8, ctx: *anyopaque, cb: EventHandler): !u64 {
        return try _.on(event, ctx, cb);
    }

    pub fn once(*_, event: []const u8, ctx: *anyopaque, cb: EventHandler): !u64 {
        return try _.addRecord(event, ctx, cb, true);
    }

    fn addRecord(*_, event: []const u8, ctx: *anyopaque, cb: EventHandler, is_once: bool): !u64 {
        const owned = try unsafe { _.allocator.dupe(u8, event) };
        errdefer { unsafe { _.allocator.free(owned); } }
        const id = _.next_id;
        _.next_id += 1;
        try _.records.append(_.allocator, ListenerRecord {
            id: id,
            event: owned,
            ctx: ctx,
            cb: cb,
            once: is_once,
        });
        return id;
    }

    pub fn off(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (_.records.items[i].id == id) {
                const rec = _.records.orderedRemove(i);
                unsafe { _.allocator.free(rec.event); }
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn removeListener(*_, id: u64): bool {
        return _.off(id);
    }

    pub fn removeAllListeners(*_, event: ([]const u8)?) {
        if (ev := event) {
            let i: usize = 0;
            while (i < _.records.items.len) {
                if (std.mem.eql(u8, _.records.items[i].event, ev)) {
                    const rec = _.records.orderedRemove(i);
                    unsafe { _.allocator.free(rec.event); }
                } else {
                    i += 1;
                }
            }
            return;
        }
        for (rec of _.records.items) {
            unsafe { _.allocator.free(rec.event); }
        }
        _.records.clearRetainingCapacity();
    }

    pub fn listenerCount(event: []const u8): usize {
        let count: usize = 0;
        for (rec of _.records.items) {
            if (std.mem.eql(u8, rec.event, event)) count += 1;
        }
        return count;
    }

    pub fn totalListeners(): usize {
        return _.records.items.len;
    }

    pub fn eventNames(allocator: std.mem.Allocator): ![][]const u8 {
        let names = std.ArrayList([]const u8).empty;
        errdefer names.deinit(allocator);
        for (rec of _.records.items) {
            let found = false;
            for (existing of names.items) {
                if (std.mem.eql(u8, existing, rec.event)) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                try names.append(allocator, rec.event);
            }
        }
        return try names.toOwnedSlice(allocator);
    }

    /// Emits `event` with `payload`. Returns true if at least one listener was invoked.
    pub fn emit(*_, event: []const u8, payload: []const u8): bool {
        let matched = ManagedVec<ListenerRecord>.init(_.allocator);

        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].event, event)) {
                matched.push(_.records.items[i]) catch break;
                if (_.records.items[i].once) {
                    const removed = _.records.orderedRemove(i);
                    unsafe { _.allocator.free(removed.event); }
                    continue;
                }
            }
            i += 1;
        }

        if (matched.items.len == 0) return false;
        for (rec of matched.items) {
            rec.cb(rec.ctx, payload);
        }
        return true;
    }
}
