// CacheTags invalidation index and CacheableSync pub/sub coordinator
import { strEq } from "cap:ascii";
import { CacheableError, CacheableSyncEvents } from "./utils.cp";
import { CacheableMemory } from "./memory.cp";
const std = @import("std");

pub struct TagBinding {
    pub tag: []u8,
    pub key: []u8,
}

pub struct CacheTags {
    pub alloc: std.mem.Allocator,
    pub enabled: bool,
    pub bindings: std.ArrayListUnmanaged(TagBinding),

    pub static fn init(alloc: std.mem.Allocator, enabled: bool): CacheTags {
        return CacheTags{
            .alloc = alloc,
            .enabled = enabled,
            .bindings = std.ArrayListUnmanaged(TagBinding).empty,
        };
    }

    pub fn deinit(*_) {
        for (b of _.bindings.items) {
            unsafe { _.alloc.free(b.tag); }
            unsafe { _.alloc.free(b.key); }
        }
        _.bindings.deinit(_.alloc);
    }

    pub fn set(*_, key: []const u8, tags: []const []const u8): CacheableError!void {
        if (!_.enabled) return;
        _.deleteKey(key);
        for (t of tags) {
            const t_copy = unsafe { _.alloc.dupe(u8, t) } catch return CacheableError.OutOfMemory;
            errdefer { unsafe { _.alloc.free(t_copy); } }
            const k_copy = unsafe { _.alloc.dupe(u8, key) } catch return CacheableError.OutOfMemory;
            _.bindings.append(_.alloc, TagBinding{ .tag = t_copy, .key = k_copy }) catch {
                unsafe { _.alloc.free(k_copy); }
                return CacheableError.OutOfMemory;
            };
        }
    }

    pub fn getKeysByTag(alloc: std.mem.Allocator, tag: []const u8): CacheableError![][]const u8 {
        let list = std.ArrayListUnmanaged([]const u8).empty;
        for (b of _.bindings.items) {
            if (strEq(b.tag, tag)) {
                list.append(alloc, b.key) catch return CacheableError.OutOfMemory;
            }
        }
        return list.toOwnedSlice(alloc) catch return CacheableError.OutOfMemory;
    }

    pub fn getTagsByKey(alloc: std.mem.Allocator, key: []const u8): CacheableError![][]const u8 {
        let list = std.ArrayListUnmanaged([]const u8).empty;
        for (b of _.bindings.items) {
            if (strEq(b.key, key)) {
                list.append(alloc, b.tag) catch return CacheableError.OutOfMemory;
            }
        }
        return list.toOwnedSlice(alloc) catch return CacheableError.OutOfMemory;
    }

    pub fn hasTag(tag: []const u8): bool {
        for (b of _.bindings.items) {
            if (strEq(b.tag, tag)) return true;
        }
        return false;
    }

    pub fn deleteKey(*_, key: []const u8) {
        let i: usize = _.bindings.items.len;
        while (i > 0) {
            i -= 1;
            if (strEq(_.bindings.items[i].key, key)) {
                const removed = _.bindings.orderedRemove(i);
                unsafe { _.alloc.free(removed.tag); }
                unsafe { _.alloc.free(removed.key); }
            }
        }
    }

    pub fn popKeysForTag(*_, alloc: std.mem.Allocator, tag: []const u8): CacheableError![][]u8 {
        let list = std.ArrayListUnmanaged([]u8).empty;
        let i: usize = _.bindings.items.len;
        while (i > 0) {
            i -= 1;
            if (strEq(_.bindings.items[i].tag, tag)) {
                const removed = _.bindings.orderedRemove(i);
                const k_copy = unsafe { alloc.dupe(u8, removed.key) } catch return CacheableError.OutOfMemory;
                unsafe { _.alloc.free(removed.tag); }
                unsafe { _.alloc.free(removed.key); }
                list.append(alloc, k_copy) catch return CacheableError.OutOfMemory;
            }
        }
        return list.toOwnedSlice(alloc) catch return CacheableError.OutOfMemory;
    }

    pub fn clear(*_) {
        for (b of _.bindings.items) {
            unsafe { _.alloc.free(b.tag); }
            unsafe { _.alloc.free(b.key); }
        }
        _.bindings.clearRetainingCapacity();
    }
}

pub struct CacheSyncEvent {
    pub kind: CacheableSyncEvents,
    pub cache_id: []u8,
    pub key: []u8,
    pub value: ([]u8)?,
    pub ttl_ms: u64?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.cache_id); }
        unsafe { alloc.free(_.key); }
        if (v := _.value) { unsafe { alloc.free(v); } }
    }
}

pub struct CacheableSync {
    pub alloc: std.mem.Allocator,
    pub namespace: ([]const u8)?,
    pub cache_id: []const u8,
    pub events: std.ArrayListUnmanaged(CacheSyncEvent),

    pub static fn init(alloc: std.mem.Allocator, namespace: ([]const u8)?, cache_id: []const u8): CacheableSync {
        return CacheableSync{
            .alloc = alloc,
            .namespace = namespace,
            .cache_id = cache_id,
            .events = std.ArrayListUnmanaged(CacheSyncEvent).empty,
        };
    }

    pub fn deinit(*_) {
        for (*ev of _.events.items) {
            ev.deinit(_.alloc);
        }
        _.events.deinit(_.alloc);
    }

    pub fn getPrefixedEvent(alloc: std.mem.Allocator, event_name: []const u8): CacheableError![]u8 {
        if (ns := _.namespace) {
            if (ns.len > 0) {
                return std.fmt.allocPrint(alloc, "{s}::{s}", .{ ns, event_name }) catch return CacheableError.OutOfMemory;
            }
        }
        return unsafe { alloc.dupe(u8, event_name) } catch return CacheableError.OutOfMemory;
    }

    pub fn publishSet(*_, key: []const u8, value: []const u8, ttl_ms: u64?): CacheableError!void {
        const cid = unsafe { _.alloc.dupe(u8, _.cache_id) } catch return CacheableError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(cid); } }
        const k = unsafe { _.alloc.dupe(u8, key) } catch return CacheableError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(k); } }
        const v = unsafe { _.alloc.dupe(u8, value) } catch return CacheableError.OutOfMemory;
        _.events.append(_.alloc, CacheSyncEvent{
            .kind = CacheableSyncEvents.SET,
            .cache_id = cid,
            .key = k,
            .value = v,
            .ttl_ms = ttl_ms,
        }) catch {
            unsafe { _.alloc.free(v); }
            return CacheableError.OutOfMemory;
        };
    }

    pub fn publishDelete(*_, key: []const u8): CacheableError!void {
        const cid = unsafe { _.alloc.dupe(u8, _.cache_id) } catch return CacheableError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(cid); } }
        const k = unsafe { _.alloc.dupe(u8, key) } catch return CacheableError.OutOfMemory;
        _.events.append(_.alloc, CacheSyncEvent{
            .kind = CacheableSyncEvents.DELETE,
            .cache_id = cid,
            .key = k,
            .value = null,
            .ttl_ms = null,
        }) catch {
            unsafe { _.alloc.free(k); }
            return CacheableError.OutOfMemory;
        };
    }

    pub fn applyRemoteEvent(store: *CacheableMemory, ev: CacheSyncEvent, current_ms: i64): CacheableError!bool {
        if (strEq(ev.cache_id, _.cache_id)) return false;
        if (ev.kind == CacheableSyncEvents.SET) {
            if (v := ev.value) {
                try store.set(ev.key, v, ev.ttl_ms, current_ms);
                return true;
            }
        } else if (ev.kind == CacheableSyncEvents.DELETE) {
            * = store.delete(ev.key);
            return true;
        }
        return false;
    }
}
