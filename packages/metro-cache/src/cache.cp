// metro-cache/src/cache.cp — Multi-tier Cache coordinator with hit tracking and selective backfill
const std = @import("std");
import { CacheValue, CacheLogger, AggregateWriteError } from "./types.cp";
import { bytesToHex } from "./stableHash.cp";
import { FileStore, AutoCleanFileStore } from "./fileStore.cp";
import { HttpStore, HttpGetStore } from "./httpStore.cp";

pub enum StoreTag {
    File,
    AutoCleanFile,
    Http,
    HttpGet,
}

pub struct StoreRef {
    pub tag: StoreTag,
    pub file_store: (*FileStore)? = null,
    pub auto_clean_store: (*AutoCleanFileStore)? = null,
    pub http_store: (*HttpStore)? = null,
    pub http_get_store: (*HttpGetStore)? = null,

    pub static fn fromFileStore(s: *FileStore): StoreRef {
        return StoreRef{ tag: StoreTag.File, file_store: s };
    }

    pub static fn fromAutoCleanFileStore(s: *AutoCleanFileStore): StoreRef {
        return StoreRef{ tag: StoreTag.AutoCleanFile, auto_clean_store: s };
    }

    pub static fn fromHttpStore(s: *HttpStore): StoreRef {
        return StoreRef{ tag: StoreTag.Http, http_store: s };
    }

    pub static fn fromHttpGetStore(s: *HttpGetStore): StoreRef {
        return StoreRef{ tag: StoreTag.HttpGet, http_get_store: s };
    }

    pub fn getName(): []const u8 {
        return switch (_.tag) {
            .File => _.file_store.?.name,
            .AutoCleanFile => _.auto_clean_store.?.name,
            .Http => _.http_store.?.name,
            .HttpGet => _.http_get_store.?.name,
        };
    }

    pub fn get(allocator: std.mem.Allocator, key: []const u8): !CacheValue? {
        return switch (_.tag) {
            .File => try _.file_store.?.get(allocator, key),
            .AutoCleanFile => try _.auto_clean_store.?.get(allocator, key),
            .Http => try _.http_store.?.get(allocator, key),
            .HttpGet => try _.http_get_store.?.get(allocator, key),
        };
    }

    pub fn set(allocator: std.mem.Allocator, key: []const u8, value: *const CacheValue): !void {
        switch (_.tag) {
            .File => try _.file_store.?.set(allocator, key, value),
            .AutoCleanFile => try _.auto_clean_store.?.set(allocator, key, value),
            .Http => try _.http_store.?.set(allocator, key, value),
            .HttpGet => try _.http_get_store.?.set(allocator, key, value),
        }
    }
}

pub struct Cache {
    pub stores: std.ArrayList(StoreRef) = .empty,
    pub hits: std.StringHashMapUnmanaged(usize) = .{},
    pub logger: (*CacheLogger)? = null,

    pub static fn init(allocator: std.mem.Allocator, stores: []const StoreRef): !Cache {
        let list: std.ArrayList(StoreRef) = .empty;
        try list.appendSlice(allocator, stores);
        return Cache{ stores: list };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let it = _.hits.iterator();
        while (entry := it.next()) unsafe { allocator.free(entry.key_ptr.*); }
        _.hits.deinit(allocator);
        _.stores.deinit(allocator);
    }

    pub fn setLogger(*_, logger: (*CacheLogger)?) { _.logger = logger; }
    pub fn isDisabled(): bool { return _.stores.items.len == 0; }

    pub fn get(*_, allocator: std.mem.Allocator, key: []const u8): !CacheValue? {
        const key_hex = try bytesToHex(allocator, key);
        defer { unsafe { allocator.free(key_hex); } }

        let idx: usize = 0;
        while (idx < _.stores.items.len) {
            const store = _.stores.items[idx];
            const label = try std.fmt.allocPrint(allocator, "{s}::{s}", .{ store.getName(), key_hex });
            defer { unsafe { allocator.free(label); } }

            if (lg := _.logger) try lg.log(allocator, "Cache get", label, "start", 0);

            const maybe_val = try store.get(allocator, key);
            if (lg := _.logger) {
                const action_name: []const u8 = if (maybe_val != null) "Cache hit" else "Cache miss";
                const hit_or_miss: []const u8 = if (maybe_val != null) "hit" else "miss";
                try lg.log(allocator, action_name, label, hit_or_miss, 0);
            }

            if (maybe_val != null) {
                if (old := _.hits.fetchRemove(key_hex)) unsafe { allocator.free(old.key); }
                try _.hits.put(allocator, try unsafe { allocator.dupe(u8, key_hex) }, idx);
                return maybe_val;
            }
            idx += 1;
        }
        return null;
    }

    pub fn stopIndex(key_hex: []const u8): usize {
        if (idx := _.hits.get(key_hex)) return idx;
        return _.stores.items.len;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: *const CacheValue): !void {
        const key_hex = try bytesToHex(allocator, key);
        defer { unsafe { allocator.free(key_hex); } }

        const stop = _.stopIndex(key_hex);
        let agg = AggregateWriteError{};
        defer agg.deinit(allocator);

        let i: usize = 0;
        while (i < stop) {
            const store = _.stores.items[i];
            const store_name = store.getName();
            const label = try std.fmt.allocPrint(allocator, "{s}::{s}", .{ store_name, key_hex });
            defer { unsafe { allocator.free(label); } }

            if (lg := _.logger) try lg.log(allocator, "Cache set", label, "start", 0);

            store.set(allocator, key, value) catch |e| {
                try agg.add(allocator, store_name, @errorName(e));
                i += 1;
                continue;
            };
            i += 1;
        }
        if (agg.failures.items.len > 0) return error.AggregateWriteFailure;
    }
}
