import { EventEmitter3 } from "./eventemitter.cp";
const std = @import("std");

pub const HEARTBEAT_INTERVAL_MS: u32 = 20_000;
pub const HEARTBEAT_PAYLOAD: []const u8 = "{\"type\":\"heartbeat\"}";

pub enum HmrState {
    Opening,
    Open,
    Closed,
}

pub enum HmrMessageKind {
    Heartbeat,
    BundleRegistered,
    UpdateStart,
    Update,
    UpdateDone,
    Error,
    Unknown,
}

pub struct HmrModuleItem {
    pub id: u32,
    pub code: []const u8,
    pub source_url: []const u8,
}

pub struct HmrUpdate {
    pub revision_id: []const u8,
    pub is_initial_update: bool = false,
    pub added: std.ArrayList(HmrModuleItem) = std.ArrayList(HmrModuleItem).empty,
    pub modified: std.ArrayList(HmrModuleItem) = std.ArrayList(HmrModuleItem).empty,
    pub deleted: std.ArrayList(u32) = std.ArrayList(u32).empty,

    pub static fn init(revision_id: []const u8, is_initial: bool): HmrUpdate {
        return HmrUpdate {
            revision_id: revision_id,
            is_initial_update: is_initial,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.added.deinit(allocator);
        _.modified.deinit(allocator);
        _.deleted.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !HmrUpdate {
        let copy = HmrUpdate.init(_.revision_id, _.is_initial_update);
        errdefer copy.deinit(allocator);
        try copy.added.appendSlice(allocator, _.added.items);
        try copy.modified.appendSlice(allocator, _.modified.items);
        try copy.deleted.appendSlice(allocator, _.deleted.items);
        return copy;
    }
}

fn applyUpdateLocally(
    allocator: std.mem.Allocator,
    update: *const HmrUpdate,
    added_ids: *std.AutoHashMapUnmanaged(u32, u8),
    deleted_ids: *std.AutoHashMapUnmanaged(u32, u8),
    module_map: *std.AutoHashMapUnmanaged(u32, HmrModuleItem),
    order: *std.ArrayList(u32),
): !void {
    for (id of update.deleted.items) {
        if (added_ids.contains(id)) {
            * = added_ids.remove(id);
        } else {
            try deleted_ids.put(allocator, id, 1);
        }
        * = module_map.remove(id);
    }
    for (item of update.added.items) {
        if (deleted_ids.contains(item.id)) {
            * = deleted_ids.remove(item.id);
        } else {
            try added_ids.put(allocator, item.id, 1);
        }
        if (!module_map.contains(item.id)) {
            try order.append(allocator, item.id);
        }
        try module_map.put(allocator, item.id, item);
    }
    for (item of update.modified.items) {
        if (!module_map.contains(item.id)) {
            try order.append(allocator, item.id);
        }
        try module_map.put(allocator, item.id, item);
    }
}

/// Merges two sequential HMR updates preserving exact added/modified/deleted algebra.
pub fn mergeUpdates(allocator: std.mem.Allocator, base: *const HmrUpdate, next: *const HmrUpdate): !HmrUpdate {
    let added_ids = std.AutoHashMapUnmanaged(u32, u8).empty;
    defer added_ids.deinit(allocator);
    let deleted_ids = std.AutoHashMapUnmanaged(u32, u8).empty;
    defer deleted_ids.deinit(allocator);
    let module_map = std.AutoHashMapUnmanaged(u32, HmrModuleItem).empty;
    defer module_map.deinit(allocator);
    let order = std.ArrayList(u32).empty;
    defer order.deinit(allocator);

    try applyUpdateLocally(allocator, base, &added_ids, &deleted_ids, &module_map, &order);
    try applyUpdateLocally(allocator, next, &added_ids, &deleted_ids, &module_map, &order);

    let result = HmrUpdate.init(next.revision_id, next.is_initial_update);
    errdefer result.deinit(allocator);

    let del_it = deleted_ids.keyIterator();
    while (id_ptr := del_it.next()) {
        try result.deleted.append(allocator, id_ptr.*);
    }
    for (id of order.items) {
        if (deleted_ids.contains(id)) continue;
        if (item := module_map.get(id)) {
            if (added_ids.contains(id)) {
                try result.added.append(allocator, item);
            } else {
                try result.modified.append(allocator, item);
            }
        }
    }
    return result;
}

pub fn parseHmrMessageKind(json_msg: []const u8): HmrMessageKind {
    if (std.mem.indexOf(u8, json_msg, "\"heartbeat\"") != null) return HmrMessageKind.Heartbeat;
    if (std.mem.indexOf(u8, json_msg, "\"bundle-registered\"") != null) return HmrMessageKind.BundleRegistered;
    if (std.mem.indexOf(u8, json_msg, "\"update-start\"") != null) return HmrMessageKind.UpdateStart;
    if (std.mem.indexOf(u8, json_msg, "\"update-done\"") != null) return HmrMessageKind.UpdateDone;
    if (std.mem.indexOf(u8, json_msg, "\"update\"") != null) return HmrMessageKind.Update;
    if (std.mem.indexOf(u8, json_msg, "\"error\"") != null) return HmrMessageKind.Error;
    return HmrMessageKind.Unknown;
}

/// Metro HMRClient state machine (port of metro-runtime/src/modules/HMRClient.js).
pub struct HMRClient {
    allocator: std.mem.Allocator,
    pub url: []const u8,
    pub state: HmrState = HmrState.Opening,
    pub is_enabled: bool = false,
    pub heartbeat_active: bool = false,
    pub injected_count: usize = 0,
    pub emitter: EventEmitter3,
    pending_update: HmrUpdate? = null,
    queue: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    sent_log: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(allocator: std.mem.Allocator, url: []const u8): HMRClient {
        return HMRClient {
            allocator: allocator,
            url: url,
            emitter: EventEmitter3.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.emitter.deinit();
        if (_.pending_update != null) {
            _.pending_update.?.deinit(_.allocator);
            _.pending_update = null;
        }
        for (m of _.queue.items) unsafe { _.allocator.free(m); }
        _.queue.deinit(_.allocator);
        for (m of _.sent_log.items) unsafe { _.allocator.free(m); }
        _.sent_log.deinit(_.allocator);
    }

    pub fn onOpen(*_): !void {
        _.state = HmrState.Open;
        _.heartbeat_active = true;
        * = _.emitter.emit("open", "");
        try _.flushQueue();
    }

    pub fn onError(*_, err_msg: []const u8) {
        * = _.emitter.emit("connection-error", err_msg);
    }

    pub fn onClose(*_, reason: []const u8) {
        _.state = HmrState.Closed;
        _.heartbeat_active = false;
        * = _.emitter.emit("close", reason);
    }

    pub fn close(*_) {
        _.onClose("closed");
    }

    pub fn send(*_, message: []const u8): !void {
        switch (_.state) {
            HmrState.Opening => {
                const owned = try unsafe { _.allocator.dupe(u8, message) };
                try _.queue.append(_.allocator, owned);
            },
            HmrState.Open => {
                const owned = try unsafe { _.allocator.dupe(u8, message) };
                try _.sent_log.append(_.allocator, owned);
            },
            HmrState.Closed => {},
        }
    }

    fn flushQueue(*_): !void {
        for (msg of _.queue.items) {
            try _.sent_log.append(_.allocator, msg);
        }
        _.queue.clearRetainingCapacity();
    }

    pub fn sendHeartbeat(*_): !bool {
        if (_.state != HmrState.Open || !_.heartbeat_active) return false;
        try _.send("{\"type\":\"heartbeat\"}");
        return true;
    }

    pub fn onMessage(*_, raw_json: []const u8): HmrMessageKind {
        const kind = parseHmrMessageKind(raw_json);
        switch (kind) {
            HmrMessageKind.Heartbeat => {},
            HmrMessageKind.BundleRegistered => { * = _.emitter.emit("bundle-registered", raw_json); },
            HmrMessageKind.UpdateStart => { * = _.emitter.emit("update-start", raw_json); },
            HmrMessageKind.Update => { * = _.emitter.emit("update", raw_json); },
            HmrMessageKind.UpdateDone => { * = _.emitter.emit("update-done", raw_json); },
            HmrMessageKind.Error => { * = _.emitter.emit("error", raw_json); },
            HmrMessageKind.Unknown => { * = _.emitter.emit("error", "unknown-message"); },
        }
        return kind;
    }

    pub fn receiveUpdate(*_, update: *const HmrUpdate): !void {
        if (_.is_enabled) {
            _.injected_count += update.added.items.len + update.modified.items.len;
            return;
        }
        if (_.pending_update == null) {
            _.pending_update = try update.clone(_.allocator);
        } else {
            let merged = try mergeUpdates(_.allocator, &_.pending_update.?, update);
            _.pending_update.?.deinit(_.allocator);
            _.pending_update = merged;
        }
    }

    pub fn enable(*_) {
        _.is_enabled = true;
        if (_.pending_update != null) {
            const u = &_.pending_update.?;
            _.injected_count += u.added.items.len + u.modified.items.len;
            _.pending_update.?.deinit(_.allocator);
            _.pending_update = null;
        }
    }

    pub fn disable(*_) {
        _.is_enabled = false;
    }

    pub fn isEnabled(): bool {
        return _.is_enabled;
    }

    pub fn hasPendingUpdates(): bool {
        return _.pending_update != null;
    }

    pub fn queuedCount(): usize {
        return _.queue.items.len;
    }

    pub fn sentCount(): usize {
        return _.sent_log.items.len;
    }
}
