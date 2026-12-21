const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, startsWith } from "cap:ascii";
import {
    StorageError,
    StorageMeta,
    TransactionOptions,
    WatchEventKind,
    WatchCallback,
    KeyValueEntry,
    OwnedKeyValue,
    freeOwnedKeyValues,
    freeKeyList,
    normalizeKey,
    normalizeBaseKey,
    joinKeys,
    filterKeyByBase,
    filterKeyByDepth,
    stripBasePrefix,
    isMetaKey,
    makeMetaKey,
    sortKeyList,
} from "./utils.cp";
import { Driver, memoryDriver } from "./drivers_core.cp";

// ============================================================================
// Mount Points & Storage Engine (matching unstorage/dist/index.mjs)
// ============================================================================

pub struct MountEntry {
    pub base: []u8,
    pub driver: Driver,
}

pub struct ResolvedMount {
    pub base: []const u8,
    pub driver: Driver,
    pub relative_key: []const u8,
}

pub struct CreateStorageOptions {
    pub driver: Driver? = null,
}

pub struct Storage {
    pub mounts: std.ArrayList(MountEntry) = .empty,
    pub watchers: std.ArrayList(WatchCallback) = .empty,
    pub meta_store: std.StringHashMap(StorageMeta),

    pub static fn init(allocator: std.mem.Allocator, options: CreateStorageOptions): !Storage {
        const root_driver = options.driver orelse try memoryDriver(allocator);
        let s = Storage{
            mounts: .empty,
            watchers: .empty,
            meta_store: std.StringHashMap(StorageMeta).init(allocator),
        };
        errdefer s.dispose(allocator);
        const root_base = try unsafe { allocator.alloc(u8, 0) };
        try s.mounts.append(allocator, MountEntry{ base: root_base, driver: root_driver });
        return s;
    }

    pub fn dispose(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.mounts.items.len) {
            _.mounts.items[i].driver.dispose(allocator);
            unsafe { allocator.free(_.mounts.items[i].base); }
        }
        _.mounts.deinit(allocator);
        _.watchers.deinit(allocator);
        let it = _.meta_store.keyIterator();
        while (kp := it.next()) unsafe { allocator.free(kp.*); }
        _.meta_store.deinit();
    }

    // ------------------------------------------------------------------------
    // Mount Management (longest-prefix routing)
    // ------------------------------------------------------------------------

    fn sortMountsBySpecificity(*_) {
        // Sort descending by base.len so longest prefix matches first
        if (_.mounts.items.len <= 1) return;
        let i: usize = 1;
        while (i < _.mounts.items.len) {
            const cur = _.mounts.items[i];
            let j: usize = i;
            while (j > 0 && _.mounts.items[j - 1].base.len < cur.base.len) {
                _.mounts.items[j] = _.mounts.items[j - 1];
                j -= 1;
            }
            _.mounts.items[j] = cur;
            i += 1;
        }
    }

    pub fn mount(*_, allocator: std.mem.Allocator, raw_base: []const u8, driver: Driver): !void {
        const base = try normalizeBaseKey(allocator, raw_base);
        errdefer { unsafe { allocator.free(base); } }
        for (i of 0.._.mounts.items.len) {
            if (strEq(_.mounts.items[i].base, base)) {
                _.mounts.items[i].driver.dispose(allocator);
                _.mounts.items[i].driver = driver;
                unsafe { allocator.free(base); }
                return;
            }
        }
        try _.mounts.append(allocator, MountEntry{ base: base, driver: driver });
        _.sortMountsBySpecificity();
    }

    pub fn unmount(*_, allocator: std.mem.Allocator, raw_base: []const u8, dispose_driver: bool): !bool {
        const base = try normalizeBaseKey(allocator, raw_base);
        defer { unsafe { allocator.free(base); } }
        if (base.len == 0) return false; // cannot unmount root
        for (i of 0.._.mounts.items.len) {
            if (strEq(_.mounts.items[i].base, base)) {
                const rem = _.mounts.orderedRemove(@intCast(i));
                if (dispose_driver) rem.driver.dispose(allocator);
                unsafe { allocator.free(rem.base); }
                return true;
            }
        }
        return false;
    }

    pub fn getMount(norm_key: []const u8): ResolvedMount {
        for (m of _.mounts.items) {
            if (m.base.len == 0) {
                return ResolvedMount{ base: m.base, driver: m.driver, relative_key: norm_key };
            }
            if (startsWith(norm_key, m.base)) {
                return ResolvedMount{
                    base: m.base,
                    driver: m.driver,
                    relative_key: norm_key[m.base.len..],
                };
            }
            // Exact match without trailing colon
            if (m.base.len > 0 && m.base[m.base.len - 1] == ':' && strEq(norm_key, m.base[0 .. m.base.len - 1])) {
                return ResolvedMount{ base: m.base, driver: m.driver, relative_key: "" };
            }
        }
        // Fallback to last mount (root)
        const last = _.mounts.items[_.mounts.items.len - 1];
        return ResolvedMount{ base: last.base, driver: last.driver, relative_key: norm_key };
    }

    pub fn getMountCount(): usize {
        return _.mounts.items.len;
    }

    // ------------------------------------------------------------------------
    // Watcher Dispatch
    // ------------------------------------------------------------------------

    pub fn watch(*_, allocator: std.mem.Allocator, callback: WatchCallback): !usize {
        const idx = _.watchers.items.len;
        try _.watchers.append(allocator, callback);
        return idx;
    }

    pub fn unwatchAll(*_) {
        _.watchers.clearRetainingCapacity();
    }

    fn notifyWatchers(kind: WatchEventKind, key: []const u8) {
        for (cb of _.watchers.items) {
            cb(kind, key);
        }
    }

    // ------------------------------------------------------------------------
    // Item CRUD Operations (hasItem / getItem / setItem / removeItem)
    // ------------------------------------------------------------------------

    pub fn hasItem(allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !bool {
        const key = try normalizeKey(allocator, raw_key);
        defer { unsafe { allocator.free(key); } }
        if (key.len == 0) return false;
        const m = _.getMount(key);
        return try m.driver.hasItem(allocator, m.relative_key, opts);
    }

    pub fn has(allocator: std.mem.Allocator, raw_key: []const u8): !bool {
        return try _.hasItem(allocator, raw_key, TransactionOptions{});
    }

    pub fn getItem(allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !([]u8)? {
        const key = try normalizeKey(allocator, raw_key);
        defer { unsafe { allocator.free(key); } }
        if (key.len == 0) return null;
        const m = _.getMount(key);
        return try m.driver.getItem(allocator, m.relative_key, opts);
    }

    pub fn get(allocator: std.mem.Allocator, raw_key: []const u8): !([]u8)? {
        return try _.getItem(allocator, raw_key, TransactionOptions{});
    }

    pub fn getItemRaw(allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !([]u8)? {
        return try _.getItem(allocator, raw_key, opts);
    }

    pub fn getItems(allocator: std.mem.Allocator, raw_keys: []const []const u8, opts: TransactionOptions): ![]OwnedKeyValue {
        let out: std.ArrayList(OwnedKeyValue) = .empty;
        errdefer {
            for (i of 0..out.items.len) out.items[i].deinit(allocator);
            out.deinit(allocator);
        }
        for (rk of raw_keys) {
            const norm = try normalizeKey(allocator, rk);
            errdefer { unsafe { allocator.free(norm); } }
            if (val := try _.getItem(allocator, norm, opts)) {
                try out.append(allocator, OwnedKeyValue{ key: norm, value: val });
            } else {
                unsafe { allocator.free(norm); }
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn setItem(*_, allocator: std.mem.Allocator, raw_key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        const key = try normalizeKey(allocator, raw_key);
        defer { unsafe { allocator.free(key); } }
        if (key.len == 0) return StorageError.InvalidKey;
        const m = _.getMount(key);
        try m.driver.setItem(allocator, m.relative_key, value, opts);
        _.notifyWatchers(.update, key);
    }

    pub fn set(*_, allocator: std.mem.Allocator, raw_key: []const u8, value: []const u8): !void {
        try _.setItem(allocator, raw_key, value, TransactionOptions{});
    }

    pub fn setItemRaw(*_, allocator: std.mem.Allocator, raw_key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        try _.setItem(allocator, raw_key, value, opts);
    }

    pub fn setItems(*_, allocator: std.mem.Allocator, items: []const KeyValueEntry, opts: TransactionOptions): !void {
        for (item of items) {
            try _.setItem(allocator, item.key, item.value, opts);
        }
    }

    pub fn removeItem(*_, allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !void {
        const key = try normalizeKey(allocator, raw_key);
        defer { unsafe { allocator.free(key); } }
        if (key.len == 0) return;
        const m = _.getMount(key);
        try m.driver.removeItem(allocator, m.relative_key, opts);
        if (opts.remove_meta) {
            if (kv := _.meta_store.fetchRemove(key)) {
                unsafe { allocator.free(kv.key); }
            }
        }
        _.notifyWatchers(.remove, key);
    }

    pub fn del(*_, allocator: std.mem.Allocator, raw_key: []const u8): !void {
        try _.removeItem(allocator, raw_key, TransactionOptions{ remove_meta: true });
    }

    // ------------------------------------------------------------------------
    // Metadata Operations (getMeta / setMeta / removeMeta)
    // ------------------------------------------------------------------------

    pub fn getMeta(allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !StorageMeta {
        const key = try normalizeKey(allocator, raw_key);
        defer { unsafe { allocator.free(key); } }
        let merged = StorageMeta{};
        if (key.len > 0) {
            const m = _.getMount(key);
            if (native := try m.driver.getMeta(allocator, m.relative_key, opts)) {
                merged = native;
            }
            if (custom := _.meta_store.get(key)) {
                if (custom.atime != null) merged.atime = custom.atime;
                if (custom.mtime != null) merged.mtime = custom.mtime;
                if (custom.size != null) merged.size = custom.size;
                if (custom.ttl != null) merged.ttl = custom.ttl;
                if (custom.etag != null) merged.etag = custom.etag;
                if (custom.content_type != null) merged.content_type = custom.content_type;
                if (custom.native_meta != null) merged.native_meta = custom.native_meta;
            }
        }
        return merged;
    }

    pub fn setMeta(*_, allocator: std.mem.Allocator, raw_key: []const u8, meta: StorageMeta): !void {
        const key = try normalizeKey(allocator, raw_key);
        errdefer { unsafe { allocator.free(key); } }
        if (existing := _.meta_store.getPtr(key)) {
            existing.* = meta;
            unsafe { allocator.free(key); }
        } else {
            try _.meta_store.put(key, meta);
        }
    }

    pub fn removeMeta(*_, allocator: std.mem.Allocator, raw_key: []const u8): !void {
        const key = try normalizeKey(allocator, raw_key);
        defer { unsafe { allocator.free(key); } }
        if (kv := _.meta_store.fetchRemove(key)) {
            unsafe { allocator.free(kv.key); }
        }
    }

    // ------------------------------------------------------------------------
    // Key Listing & Clearing across Mounted Drivers
    // ------------------------------------------------------------------------

    pub fn getKeys(allocator: std.mem.Allocator, raw_base: []const u8, opts: TransactionOptions): ![][]u8 {
        const base = try normalizeBaseKey(allocator, raw_base);
        defer { unsafe { allocator.free(base); } }

        let seen = std.StringHashMap(bool).init(allocator);
        defer {
            let it = seen.keyIterator();
            while (kp := it.next()) unsafe { allocator.free(kp.*); }
            seen.deinit();
        }

        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (k of out.items) unsafe { allocator.free(k); }
            out.deinit(allocator);
        }

        for (m of _.mounts.items) {
            const mount_matches = base.len == 0 || startsWith(m.base, base) || startsWith(base, m.base);
            if (!mount_matches) continue;

            const rel_base = if (m.base.len > 0 && startsWith(base, m.base))
                base[m.base.len..]
            else
                "";

            const sub_keys = try m.driver.getKeys(allocator, rel_base, TransactionOptions{});
            defer freeKeyList(allocator, sub_keys);

            for (sk of sub_keys) {
                if (isMetaKey(sk)) continue;
                let full = OwnedBytes.init(allocator);
                if (m.base.len > 0) try full.appendSlice(m.base);
                try full.appendSlice(sk);
                const full_key = try full.toOwnedSlice();

                if (filterKeyByBase(full_key, base) && filterKeyByDepth(full_key, opts.max_depth)) {
                    if (!seen.contains(full_key)) {
                        try seen.put(try unsafe { allocator.dupe(u8, full_key) }, true);
                        try out.append(allocator, full_key);
                    } else {
                        unsafe { allocator.free(full_key); }
                    }
                } else {
                    unsafe { allocator.free(full_key); }
                }
            }
        }

        const slice = try out.toOwnedSlice(allocator);
        sortKeyList(slice);
        return slice;
    }

    pub fn keys(allocator: std.mem.Allocator, raw_base: []const u8): ![][]u8 {
        return try _.getKeys(allocator, raw_base, TransactionOptions{});
    }

    pub fn clear(*_, allocator: std.mem.Allocator, raw_base: []const u8): !void {
        const base = try normalizeBaseKey(allocator, raw_base);
        defer { unsafe { allocator.free(base); } }
        for (m of _.mounts.items) {
            if (base.len == 0) {
                try m.driver.clear(allocator, "");
            } else if (startsWith(m.base, base)) {
                try m.driver.clear(allocator, "");
            } else if (startsWith(base, m.base)) {
                try m.driver.clear(allocator, base[m.base.len..]);
            }
        }
    }
}

pub fn createStorage(allocator: std.mem.Allocator, options: CreateStorageOptions): !Storage {
    return try Storage.init(allocator, options);
}

// ============================================================================
// PrefixedStorage (matching prefixStorage(storage, base))
// ============================================================================

pub struct PrefixedStorage {
    pub storage: *Storage,
    pub base: []u8,

    pub static fn init(allocator: std.mem.Allocator, storage: *Storage, raw_base: []const u8): !PrefixedStorage {
        return PrefixedStorage{
            storage: storage,
            base: try normalizeBaseKey(allocator, raw_base),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.base); }
    }

    fn prefixedKey(allocator: std.mem.Allocator, key: []const u8): ![]u8 {
        const parts: [2][]const u8 = [_.base, key];
        return try joinKeys(allocator, &parts);
    }

    pub fn hasItem(allocator: std.mem.Allocator, key: []const u8): !bool {
        const fk = try _.prefixedKey(allocator, key);
        defer { unsafe { allocator.free(fk); } }
        return try _.storage.has(allocator, fk);
    }

    pub fn getItem(allocator: std.mem.Allocator, key: []const u8): !([]u8)? {
        const fk = try _.prefixedKey(allocator, key);
        defer { unsafe { allocator.free(fk); } }
        return try _.storage.get(allocator, fk);
    }

    pub fn setItem(allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        const fk = try _.prefixedKey(allocator, key);
        defer { unsafe { allocator.free(fk); } }
        try _.storage.set(allocator, fk, value);
    }

    pub fn removeItem(allocator: std.mem.Allocator, key: []const u8): !void {
        const fk = try _.prefixedKey(allocator, key);
        defer { unsafe { allocator.free(fk); } }
        try _.storage.del(allocator, fk);
    }

    pub fn getKeys(allocator: std.mem.Allocator, sub_base: []const u8): ![][]u8 {
        const fk = try _.prefixedKey(allocator, sub_base);
        defer { unsafe { allocator.free(fk); } }
        const full_keys = try _.storage.keys(allocator, fk);
        defer freeKeyList(allocator, full_keys);
        let out = try unsafe { allocator.alloc([]u8, full_keys.len) };
        for (i of 0..full_keys.len) {
            out[i] = try unsafe { allocator.dupe(u8, stripBasePrefix(full_keys[i], _.base)) };
        }
        return out;
    }

    pub fn clear(allocator: std.mem.Allocator, sub_base: []const u8): !void {
        const fk = try _.prefixedKey(allocator, sub_base);
        defer { unsafe { allocator.free(fk); } }
        try _.storage.clear(allocator, fk);
    }
}

pub fn prefixStorage(allocator: std.mem.Allocator, storage: *Storage, base: []const u8): !PrefixedStorage {
    return try PrefixedStorage.init(allocator, storage, base);
}

// ============================================================================
// Snapshot & RestoreSnapshot (matching snapshot / restoreSnapshot)
// ============================================================================

pub fn snapshot(allocator: std.mem.Allocator, storage: *Storage, base: []const u8): ![]OwnedKeyValue {
    const all_keys = try storage.keys(allocator, base);
    defer freeKeyList(allocator, all_keys);
    let out: std.ArrayList(OwnedKeyValue) = .empty;
    errdefer {
        for (i of 0..out.items.len) out.items[i].deinit(allocator);
        out.deinit(allocator);
    }
    for (k of all_keys) {
        if (val := try storage.get(allocator, k)) {
            try out.append(allocator, OwnedKeyValue{
                key: try unsafe { allocator.dupe(u8, k) },
                value: val,
            });
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn restoreSnapshot(allocator: std.mem.Allocator, storage: *Storage, data: []const OwnedKeyValue, base: []const u8): !usize {
    let count: usize = 0;
    for (entry of data) {
        if (base.len > 0) {
            const parts: [2][]const u8 = [base, entry.key];
            const fk = try joinKeys(allocator, &parts);
            defer { unsafe { allocator.free(fk); } }
            try storage.set(allocator, fk, entry.value);
        } else {
            try storage.set(allocator, entry.key, entry.value);
        }
        count += 1;
    }
    return count;
}
