const std = @import("std");
import { StoreListenerFn } from "./types";

pub const MAX_LISTENERS: usize = 64;
pub const MAX_SCHEDULED_PRIORITY: usize = 8;

pub const ItemScoreEntry = struct {
    pub id: []u8,
    pub score: f64,
};

pub const FilteredState = struct {
    pub count: usize,
    pub items: std.ArrayListUnmanaged(ItemScoreEntry),
    pub groups: std.ArrayListUnmanaged([]u8),

    pub static fn init(): FilteredState {
        return FilteredState{
            count: 0,
            items: std.ArrayListUnmanaged(ItemScoreEntry).empty,
            groups: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (entry of _.items.items) {
            unsafe { alloc.free(entry.id); }
        }
        _.items.deinit(alloc);
        for (g of _.groups.items) {
            unsafe { alloc.free(g); }
        }
        _.groups.deinit(alloc);
    }

    pub fn setItemScore(*_, alloc: std.mem.Allocator, id: []const u8, score: f64): !void {
        for (*entry of _.items.items) {
            if (std.mem.eql(u8, entry.id, id)) {
                entry.score = score;
                return;
            }
        }
        const dup = try unsafe { alloc.dupe(u8, id) };
        try _.items.append(alloc, ItemScoreEntry{ id: dup, score: score });
    }

    pub fn getItemScore(id: []const u8): f64 {
        for (entry of _.items.items) {
            if (std.mem.eql(u8, entry.id, id)) return entry.score;
        }
        return 0.0;
    }

    pub fn removeItemScore(*_, alloc: std.mem.Allocator, id: []const u8) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].id, id)) {
                unsafe { alloc.free(_.items.items[i].id); }
                * = _.items.orderedRemove(i);
                return;
            }
        }
    }

    pub fn clearGroups(*_, alloc: std.mem.Allocator) {
        for (g of _.groups.items) {
            unsafe { alloc.free(g); }
        }
        _.groups.clearRetainingCapacity();
    }

    pub fn addGroup(*_, alloc: std.mem.Allocator, groupId: []const u8): !void {
        if (_.hasGroup(groupId)) return;
        const dup = try unsafe { alloc.dupe(u8, groupId) };
        try _.groups.append(alloc, dup);
    }

    pub fn hasGroup(groupId: []const u8): bool {
        for (g of _.groups.items) {
            if (std.mem.eql(u8, g, groupId)) return true;
        }
        return false;
    }
};

pub const ListenerSlot = struct {
    pub id: usize,
    pub active: bool,
    pub cb: StoreListenerFn,
};

pub const CommandStore = struct {
    pub alloc: std.mem.Allocator,
    pub search: []u8,
    pub value: []u8,
    pub selectedItemId: ([]u8)?,
    pub filtered: FilteredState,
    pub listeners: [MAX_LISTENERS]ListenerSlot,
    pub listenerCount: usize,
    pub nextListenerId: usize,
    pub emitCount: usize,
    pub scrollCount: usize,
    pub scheduledMask: u16,

    pub static fn init(alloc: std.mem.Allocator, initialValue: []const u8): !CommandStore {
        const searchBuf = try unsafe { alloc.dupe(u8, "") };
        const valueBuf = try unsafe { alloc.dupe(u8, initialValue) };
        return CommandStore{
            alloc: alloc,
            search: searchBuf,
            value: valueBuf,
            selectedItemId: null,
            filtered: FilteredState.init(),
            listeners: undefined,
            listenerCount: 0,
            nextListenerId: 1,
            emitCount: 0,
            scrollCount: 0,
            scheduledMask: 0,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.search); }
        unsafe { _.alloc.free(_.value); }
        if (sid := _.selectedItemId) unsafe { _.alloc.free(sid); }
        _.filtered.deinit(_.alloc);
    }

    pub fn subscribe(*_, cb: StoreListenerFn): usize? {
        if (_.listenerCount >= MAX_LISTENERS) return null;
        const id = _.nextListenerId;
        _.nextListenerId += 1;
        _.listeners[_.listenerCount] = ListenerSlot{
            id: id,
            active: true,
            cb: cb,
        };
        _.listenerCount += 1;
        return id;
    }

    pub fn unsubscribe(*_, id: usize): bool {
        let i: usize = 0;
        while (i < _.listenerCount) : (i += 1) {
            if (_.listeners[i].id == id && _.listeners[i].active) {
                _.listeners[i].active = false;
                return true;
            }
        }
        return false;
    }

    pub fn emit(*_) {
        _.emitCount += 1;
        let i: usize = 0;
        while (i < _.listenerCount) : (i += 1) {
            if (_.listeners[i].active) {
                _.listeners[i].cb(_.emitCount);
            }
        }
    }

    pub fn setSearchRaw(*_, nextSearch: []const u8): !bool {
        if (std.mem.eql(u8, _.search, nextSearch)) return false;
        const dup = try unsafe { _.alloc.dupe(u8, nextSearch) };
        unsafe { _.alloc.free(_.search); }
        _.search = dup;
        return true;
    }

    pub fn setValueRaw(*_, nextValue: []const u8): !bool {
        if (std.mem.eql(u8, _.value, nextValue)) return false;
        const dup = try unsafe { _.alloc.dupe(u8, nextValue) };
        unsafe { _.alloc.free(_.value); }
        _.value = dup;
        return true;
    }

    pub fn setSelectedItemId(*_, id: ([]const u8)?): !void {
        if (old := _.selectedItemId) {
            unsafe { _.alloc.free(old); }
            _.selectedItemId = null;
        }
        if (nextId := id) {
            _.selectedItemId = try unsafe { _.alloc.dupe(u8, nextId) };
        }
    }

    pub fn schedulePriority(*_, priority: u4) {
        _.scheduledMask |= (@as(u16, 1) << priority);
    }

    pub fn flushSchedule(*_): u16 {
        const mask = _.scheduledMask;
        _.scheduledMask = 0;
        return mask;
    }
};
