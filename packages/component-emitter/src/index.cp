// Source: npm/component-emitter@2.0.0 (https://github.com/sindresorhus/component-emitter, MIT) | Upstream LOC: 106 -> CP LOC: 123 (116.0%)
const std = @import("std");

import { ManagedVec } from "cap:col";

pub type ListenerFn = *const fn (*anyopaque?, []const u8) void;

pub struct ListenerEntry {
    pub callback: ListenerFn,
    pub ctx: *anyopaque? = null,
    pub is_once: bool = false,
}

pub struct EventBucket {
    pub event: []u8,
    pub callbacks: std.ArrayListUnmanaged(ListenerEntry),
}

pub struct Emitter {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(EventBucket),

    pub static fn init(allocator: std.mem.Allocator) -> Emitter {
        return Emitter{ .allocator = allocator, .buckets = .empty };
    }

    pub static fn mixin(allocator: std.mem.Allocator) -> Emitter {
        return Emitter.init(allocator);
    }

    pub fn deinit(*_) {
        _.clearAll();
        _.buckets.deinit(_.allocator);
    }

    fn findBucketIndex(event: []const u8) -> usize? {
        for (i of 0.._.buckets.items.len) {
            if (std.mem.eql(u8, _.buckets.items[i].event, event)) return i;
        }
        return null;
    }

    fn clearAll(*_) {
        for (i of 0.._.buckets.items.len) {
            unsafe { _.allocator.free(_.buckets.items[i].event); }
            _.buckets.items[i].callbacks.deinit(_.allocator);
        }
        _.buckets.clearRetainingCapacity();
    }

    fn removeBucketAt(*_, idx: usize) {
        unsafe { _.allocator.free(_.buckets.items[idx].event); }
        _.buckets.items[idx].callbacks.deinit(_.allocator);
        * = _.buckets.orderedRemove(idx);
    }

    fn addListener(*_, event: []const u8, callback: ListenerFn, ctx: *anyopaque?, is_once: bool) -> !*Emitter {
        const entry = ListenerEntry{ .callback = callback, .ctx = ctx, .is_once = is_once };
        if (idx := _.findBucketIndex(event)) {
            try _.buckets.items[idx].callbacks.append(_.allocator, entry);
            return _;
        }
        const owned_name = try unsafe { _.allocator.dupe(u8, event) };
        errdefer { unsafe { _.allocator.free(owned_name); } }
        let list = ManagedVec<ListenerEntry>.init(_.allocator);
        try list.push(entry);
        try _.buckets.append(_.allocator, EventBucket{ .event = owned_name, .callbacks = list });
        return _;
    }

    pub fn on(*_, event: []const u8, callback: ListenerFn, ctx: *anyopaque?) -> !*Emitter {
        return _.addListener(event, callback, ctx, false);
    }

    pub fn once(*_, event: []const u8, callback: ListenerFn, ctx: *anyopaque?) -> !*Emitter {
        return _.addListener(event, callback, ctx, true);
    }

    pub fn off(*_, event: ([]const u8)?, callback: ListenerFn?) -> *Emitter {
        if (event == null && callback == null) { _.clearAll(); return _; }
        const ev = event ?? return _;
        const idx = _.findBucketIndex(ev) ?? return _;
        if (callback == null) { _.removeBucketAt(idx); return _; }
        const target = callback.?;
        let cb_list = &_.buckets.items[idx].callbacks;
        for (i of 0..cb_list.items.len) {
            if (cb_list.items[i].callback == target) {
                * = cb_list.orderedRemove(i);
                break;
            }
        }
        if (cb_list.items.len == 0) _.removeBucketAt(idx);
        return _;
    }

    pub fn emit(*_, event: []const u8, payload: []const u8) -> !*Emitter {
        const idx = _.findBucketIndex(event) ?? return _;
        const snapshot = try unsafe { _.allocator.dupe(ListenerEntry, _.buckets.items[idx].callbacks.items) };
        defer { unsafe { _.allocator.free(snapshot); } }
        for (entry of snapshot) {
            if (entry.is_once) * = _.off(event, entry.callback);
            entry.callback(entry.ctx, payload);
        }
        return _;
    }

    pub fn listeners(event: []const u8) -> []const ListenerEntry {
        const idx = _.findBucketIndex(event) ?? return &.{};
        return _.buckets.items[idx].callbacks.items;
    }

    pub fn listenerCount(event: ([]const u8)?) -> usize {
        if (ev := event) return _.listeners(ev).len;
        let total: usize = 0;
        for (b of _.buckets.items) total += b.callbacks.items.len;
        return total;
    }

    pub fn hasListeners(event: ([]const u8)?) -> bool { return _.listenerCount(event) > 0; }
    pub fn addEventListener(*_, event: []const u8, callback: ListenerFn, ctx: *anyopaque?) -> !*Emitter { return _.on(event, callback, ctx); }
    pub fn removeListener(*_, event: ([]const u8)?, callback: ListenerFn?) -> *Emitter { return _.off(event, callback); }
    pub fn removeEventListener(*_, event: ([]const u8)?, callback: ListenerFn?) -> *Emitter { return _.off(event, callback); }
    pub fn removeAllListeners(*_, event: ([]const u8)?) -> *Emitter { return _.off(event, null); }
}
