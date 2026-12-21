const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { exists, isDir, mkdir, readFileSync, writeFileSync, remove, readdir } from "cap:fs";
import { strEq, startsWith } from "cap:ascii";
import {
    StorageError,
    DriverFlags,
    StorageMeta,
    TransactionOptions,
    normalizeKey,
    filterKeyByBase,
    filterKeyByDepth,
    encodeKeyToFsPath,
    decodeFsPathToKey,
    sortKeyList,
} from "./utils.cp";

// ============================================================================
// Polymorphic Driver Interface (matching unstorage Driver contract)
// ============================================================================

pub struct DriverVTable {
    pub hasItem: fn (*anyopaque, std.mem.Allocator, []const u8, TransactionOptions) anyerror!bool,
    pub getItem: fn (*anyopaque, std.mem.Allocator, []const u8, TransactionOptions) anyerror!([]u8)?,
    pub setItem: fn (*anyopaque, std.mem.Allocator, []const u8, []const u8, TransactionOptions) anyerror!void,
    pub removeItem: fn (*anyopaque, std.mem.Allocator, []const u8, TransactionOptions) anyerror!void,
    pub getKeys: fn (*anyopaque, std.mem.Allocator, []const u8, TransactionOptions) anyerror![][]u8,
    pub getMeta: fn (*anyopaque, std.mem.Allocator, []const u8, TransactionOptions) anyerror!StorageMeta?,
    pub clear: fn (*anyopaque, std.mem.Allocator, []const u8) anyerror!void,
    pub dispose: fn (*anyopaque, std.mem.Allocator) void,
}

pub struct Driver {
    pub name: []const u8,
    pub flags: DriverFlags = DriverFlags{},
    pub ctx: *anyopaque,
    pub vtable: *const DriverVTable,

    pub fn hasItem(allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !bool {
        return _.vtable.hasItem(_.ctx, allocator, key, opts);
    }

    pub fn getItem(allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !([]u8)? {
        return _.vtable.getItem(_.ctx, allocator, key, opts);
    }

    pub fn setItem(allocator: std.mem.Allocator, key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        return _.vtable.setItem(_.ctx, allocator, key, value, opts);
    }

    pub fn removeItem(allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !void {
        return _.vtable.removeItem(_.ctx, allocator, key, opts);
    }

    pub fn getKeys(allocator: std.mem.Allocator, base: []const u8, opts: TransactionOptions): ![][]u8 {
        return _.vtable.getKeys(_.ctx, allocator, base, opts);
    }

    pub fn getMeta(allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !StorageMeta? {
        return _.vtable.getMeta(_.ctx, allocator, key, opts);
    }

    pub fn clear(allocator: std.mem.Allocator, base: []const u8): !void {
        return _.vtable.clear(_.ctx, allocator, base);
    }

    pub fn dispose(allocator: std.mem.Allocator) {
        _.vtable.dispose(_.ctx, allocator);
    }
}

// ============================================================================
// 1. Memory Driver (dist/drivers/memory.mjs)
// ============================================================================

struct MemRecord {
    pub value: []u8,
    pub mtime: i64 = 0,
    pub size: usize = 0,
}

pub struct MemoryDriver {
    pub data: std.StringHashMap(MemRecord),
    pub clock: i64 = 1,

    pub static fn create(allocator: std.mem.Allocator): !*MemoryDriver {
        let self = try unsafe { allocator.create(MemoryDriver) };
        self.* = MemoryDriver{
            data: std.StringHashMap(MemRecord).init(allocator),
            clock: 1,
        };
        return self;
    }

    pub fn driver(*_): Driver {
        return Driver{
            name: "memory",
            flags: DriverFlags{ max_depth: true, ttl: false, readonly: false, watchable: true },
            ctx: unsafe { @ptrCast(_) },
            vtable: &MEMORY_VTABLE,
        };
    }

    static fn asSelf(ctx: *anyopaque): *MemoryDriver {
        return unsafe { @ptrCast(@alignCast(ctx)) };
    }

    static fn vHasItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !bool {
        * = allocator;
        * = opts;
        return MemoryDriver.asSelf(ctx).data.contains(key);
    }

    static fn vGetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !([]u8)? {
        * = opts;
        const self = MemoryDriver.asSelf(ctx);
        if (rec := self.data.get(key)) {
            return try unsafe { allocator.dupe(u8, rec.value) };
        }
        return null;
    }

    static fn vSetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        * = opts;
        let self = MemoryDriver.asSelf(ctx);
        const val_dup = try unsafe { allocator.dupe(u8, value) };
        errdefer { unsafe { allocator.free(val_dup); } }
        self.clock += 1;
        const rec = MemRecord{ value: val_dup, mtime: self.clock, size: val_dup.len };
        if (existing := self.data.getPtr(key)) {
            unsafe { allocator.free(existing.value); }
            existing.* = rec;
        } else {
            const key_dup = try unsafe { allocator.dupe(u8, key) };
            errdefer { unsafe { allocator.free(key_dup); } }
            try self.data.put(key_dup, rec);
        }
    }

    static fn vRemoveItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !void {
        * = opts;
        let self = MemoryDriver.asSelf(ctx);
        if (kv := self.data.fetchRemove(key)) {
            unsafe { allocator.free(kv.key); }
            unsafe { allocator.free(kv.value.value); }
        }
    }

    static fn vGetKeys(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8, opts: TransactionOptions): ![][]u8 {
        const self = MemoryDriver.asSelf(ctx);
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (k of out.items) unsafe { allocator.free(k); }
            out.deinit(allocator);
        }
        let it = self.data.keyIterator();
        while (kp := it.next()) {
            const k = kp.*;
            if (filterKeyByBase(k, base) && filterKeyByDepth(k, opts.max_depth)) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, k) });
            }
        }
        const slice = try out.toOwnedSlice(allocator);
        sortKeyList(slice);
        return slice;
    }

    static fn vGetMeta(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !StorageMeta? {
        * = allocator;
        * = opts;
        const self = MemoryDriver.asSelf(ctx);
        if (rec := self.data.get(key)) {
            return StorageMeta{ mtime: rec.mtime, size: rec.size };
        }
        return null;
    }

    static fn vClear(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8): !void {
        let self = MemoryDriver.asSelf(ctx);
        let to_del = ManagedVec<[]u8>.init(allocator);
        defer {
            for (k of to_del.items) unsafe { allocator.free(k); }
            to_del.deinit();
        }
        let it = self.data.keyIterator();
        while (kp := it.next()) {
            if (filterKeyByBase(kp.*, base)) {
                try to_del.push(try unsafe { allocator.dupe(u8, kp.*) });
            }
        }
        for (k of to_del.items) {
            if (kv := self.data.fetchRemove(k)) {
                unsafe { allocator.free(kv.key); }
                unsafe { allocator.free(kv.value.value); }
            }
        }
    }

    static fn vDispose(ctx: *anyopaque, allocator: std.mem.Allocator) {
        let self = MemoryDriver.asSelf(ctx);
        let it = self.data.iterator();
        while (entry := it.next()) {
            unsafe { allocator.free(entry.key_ptr.*); }
            unsafe { allocator.free(entry.value_ptr.value); }
        }
        self.data.deinit();
        unsafe { allocator.destroy(self); }
    }
}

const MEMORY_VTABLE = DriverVTable{
    hasItem: MemoryDriver.vHasItem,
    getItem: MemoryDriver.vGetItem,
    setItem: MemoryDriver.vSetItem,
    removeItem: MemoryDriver.vRemoveItem,
    getKeys: MemoryDriver.vGetKeys,
    getMeta: MemoryDriver.vGetMeta,
    clear: MemoryDriver.vClear,
    dispose: MemoryDriver.vDispose,
};

pub fn memoryDriver(allocator: std.mem.Allocator): !Driver {
    const md = try MemoryDriver.create(allocator);
    return md.driver();
}

// ============================================================================
// 2. Null Driver (dist/drivers/null.mjs)
// ============================================================================

pub struct NullDriver {
    pub dummy: u8 = 0,

    pub static fn create(allocator: std.mem.Allocator): !*NullDriver {
        let self = try unsafe { allocator.create(NullDriver) };
        self.* = NullDriver{};
        return self;
    }

    pub fn driver(*_): Driver {
        return Driver{
            name: "null",
            flags: DriverFlags{},
            ctx: unsafe { @ptrCast(_) },
            vtable: &NULL_VTABLE,
        };
    }

    static fn vHasItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !bool {
        * = ctx; * = allocator; * = key; * = opts;
        return false;
    }
    static fn vGetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !([]u8)? {
        * = ctx; * = allocator; * = key; * = opts;
        return null;
    }
    static fn vSetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        * = ctx; * = allocator; * = key; * = value; * = opts;
    }
    static fn vRemoveItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !void {
        * = ctx; * = allocator; * = key; * = opts;
    }
    static fn vGetKeys(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8, opts: TransactionOptions): ![][]u8 {
        * = ctx; * = base; * = opts;
        return try unsafe { allocator.alloc([]u8, 0) };
    }
    static fn vGetMeta(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !StorageMeta? {
        * = ctx; * = allocator; * = key; * = opts;
        return null;
    }
    static fn vClear(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8): !void {
        * = ctx; * = allocator; * = base;
    }
    static fn vDispose(ctx: *anyopaque, allocator: std.mem.Allocator) {
        const self: *NullDriver = unsafe { @ptrCast(@alignCast(ctx)) };
        unsafe { allocator.destroy(self); }
    }
}

const NULL_VTABLE = DriverVTable{
    hasItem: NullDriver.vHasItem,
    getItem: NullDriver.vGetItem,
    setItem: NullDriver.vSetItem,
    removeItem: NullDriver.vRemoveItem,
    getKeys: NullDriver.vGetKeys,
    getMeta: NullDriver.vGetMeta,
    clear: NullDriver.vClear,
    dispose: NullDriver.vDispose,
};

pub fn nullDriver(allocator: std.mem.Allocator): !Driver {
    const nd = try NullDriver.create(allocator);
    return nd.driver();
}

// ============================================================================
// 3. Filesystem Driver (fs & fs-lite, backed by cap:fs)
// ============================================================================

pub struct FsDriverOptions {
    pub base: []const u8,
    pub readonly: bool = false,
    pub no_clear: bool = false,
}

fn ensureFsDirs(allocator: std.mem.Allocator, path: []const u8): !void {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        if (slash == 0) return;
        const dir_path = path[0..slash];
        if (exists(dir_path)) return;
        let cur = OwnedBytes.init(allocator);
        let i: usize = 0;
        if (dir_path[0] == '/') {
            try cur.appendByte('/');
            i = 1;
        }
        while (i < dir_path.len) {
            let end = i;
            while (end < dir_path.len && dir_path[end] != '/') end += 1;
            if (end > i) {
                if (cur.items.len > 0 && cur.items[cur.items.len - 1] != '/') try cur.appendByte('/');
                try cur.appendSlice(dir_path[i..end]);
                if (!exists(cur.items)) mkdir(cur.items);
            }
            i = end + 1;
        }
    }
}

fn walkFsKeys(
    allocator: std.mem.Allocator,
    root_base: []const u8,
    cur_dir: []const u8,
    filter_base: []const u8,
    max_depth: usize?,
    out: *std.ArrayList([]u8),
): !void {
    if (!exists(cur_dir) || !isDir(cur_dir)) return;
    const entries = readdir(allocator, cur_dir);
    defer {
        for (e of entries) unsafe { allocator.free(e); }
        unsafe { allocator.free(entries); }
    }
    for (name of entries) {
        if (strEq(name, ".") || strEq(name, "..")) continue;
        let full: std.ArrayList(u8) = .empty;
        errdefer full.deinit(allocator);
        try full.appendSlice(allocator, cur_dir);
        if (cur_dir.len > 0 && cur_dir[cur_dir.len - 1] != '/') try full.append(allocator, '/');
        try full.appendSlice(allocator, name);
        const owned = try full.toOwnedSlice(allocator);
        defer { unsafe { allocator.free(owned); } }

        if (isDir(owned)) {
            try walkFsKeys(allocator, root_base, owned, filter_base, max_depth, out);
        } else {
            const key = try decodeFsPathToKey(allocator, root_base, owned);
            if (filterKeyByBase(key, filter_base) && filterKeyByDepth(key, max_depth)) {
                try out.append(allocator, key);
            } else {
                unsafe { allocator.free(key); }
            }
        }
    }
}

pub struct FsDriver {
    pub base: []u8,
    pub readonly: bool = false,
    pub no_clear: bool = false,

    pub static fn create(allocator: std.mem.Allocator, opts: FsDriverOptions): !*FsDriver {
        if (opts.base.len == 0) return StorageError.MissingRequiredOption;
        let self = try unsafe { allocator.create(FsDriver) };
        self.* = FsDriver{
            base: try unsafe { allocator.dupe(u8, opts.base) },
            readonly: opts.readonly,
            no_clear: opts.no_clear,
        };
        return self;
    }

    pub fn driver(*_): Driver {
        return Driver{
            name: "fs",
            flags: DriverFlags{ max_depth: true, ttl: false, readonly: _.readonly, watchable: true },
            ctx: unsafe { @ptrCast(_) },
            vtable: &FS_VTABLE,
        };
    }

    static fn asSelf(ctx: *anyopaque): *FsDriver {
        return unsafe { @ptrCast(@alignCast(ctx)) };
    }

    static fn vHasItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !bool {
        * = opts;
        const self = FsDriver.asSelf(ctx);
        const path = try encodeKeyToFsPath(allocator, self.base, key);
        defer { unsafe { allocator.free(path); } }
        return exists(path) && !isDir(path);
    }

    static fn vGetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !([]u8)? {
        * = opts;
        const self = FsDriver.asSelf(ctx);
        const path = try encodeKeyToFsPath(allocator, self.base, key);
        defer { unsafe { allocator.free(path); } }
        if (!exists(path) || isDir(path)) return null;
        return try unsafe { allocator.dupe(u8, readFileSync(path)) };
    }

    static fn vSetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        * = opts;
        const self = FsDriver.asSelf(ctx);
        if (self.readonly) return StorageError.ReadOnly;
        const path = try encodeKeyToFsPath(allocator, self.base, key);
        defer { unsafe { allocator.free(path); } }
        try ensureFsDirs(allocator, path);
        writeFileSync(path, value);
    }

    static fn vRemoveItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !void {
        * = opts;
        const self = FsDriver.asSelf(ctx);
        if (self.readonly) return StorageError.ReadOnly;
        const path = try encodeKeyToFsPath(allocator, self.base, key);
        defer { unsafe { allocator.free(path); } }
        if (exists(path) && !isDir(path)) remove(path);
    }

    static fn vGetKeys(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8, opts: TransactionOptions): ![][]u8 {
        const self = FsDriver.asSelf(ctx);
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (k of out.items) unsafe { allocator.free(k); }
            out.deinit(allocator);
        }
        try walkFsKeys(allocator, self.base, self.base, base, opts.max_depth, &out);
        const slice = try out.toOwnedSlice(allocator);
        sortKeyList(slice);
        return slice;
    }

    static fn vGetMeta(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !StorageMeta? {
        * = opts;
        const self = FsDriver.asSelf(ctx);
        const path = try encodeKeyToFsPath(allocator, self.base, key);
        defer { unsafe { allocator.free(path); } }
        if (!exists(path) || isDir(path)) return null;
        const data = readFileSync(path);
        return StorageMeta{ size: data.len };
    }

    static fn vClear(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8): !void {
        const self = FsDriver.asSelf(ctx);
        if (self.readonly || self.no_clear) return;
        const keys = try FsDriver.vGetKeys(ctx, allocator, base, TransactionOptions{});
        defer {
            for (k of keys) unsafe { allocator.free(k); }
            unsafe { allocator.free(keys); }
        }
        for (k of keys) {
            try FsDriver.vRemoveItem(ctx, allocator, k, TransactionOptions{});
        }
    }

    static fn vDispose(ctx: *anyopaque, allocator: std.mem.Allocator) {
        let self = FsDriver.asSelf(ctx);
        unsafe { allocator.free(self.base); }
        unsafe { allocator.destroy(self); }
    }
}

const FS_VTABLE = DriverVTable{
    hasItem: FsDriver.vHasItem,
    getItem: FsDriver.vGetItem,
    setItem: FsDriver.vSetItem,
    removeItem: FsDriver.vRemoveItem,
    getKeys: FsDriver.vGetKeys,
    getMeta: FsDriver.vGetMeta,
    clear: FsDriver.vClear,
    dispose: FsDriver.vDispose,
};

pub fn fsDriver(allocator: std.mem.Allocator, opts: FsDriverOptions): !Driver {
    const fd = try FsDriver.create(allocator, opts);
    return fd.driver();
}

pub fn fsLiteDriver(allocator: std.mem.Allocator, opts: FsDriverOptions): !Driver {
    let d = try fsDriver(allocator, opts);
    d.name = "fs-lite";
    d.flags.watchable = false;
    return d;
}

// ============================================================================
// 4. LRU Cache Driver (dist/drivers/lru-cache.mjs)
// ============================================================================

pub struct LruDriverOptions {
    pub max: usize = 1000,
    pub max_size: usize = 0,
    pub ttl: u64 = 0,
}

struct LruEntry {
    pub key: []u8,
    pub value: []u8,
    pub access_seq: u64 = 0,
    pub expires_at: u64 = 0,
}

pub struct LruCacheDriver {
    pub entries: std.ArrayList(LruEntry) = .empty,
    pub max: usize = 1000,
    pub max_size: usize = 0,
    pub default_ttl: u64 = 0,
    pub total_bytes: usize = 0,
    pub tick: u64 = 0,

    pub static fn create(allocator: std.mem.Allocator, opts: LruDriverOptions): !*LruCacheDriver {
        let self = try unsafe { allocator.create(LruCacheDriver) };
        self.* = LruCacheDriver{
            entries: .empty,
            max: if (opts.max == 0) 1000 else opts.max,
            max_size: opts.max_size,
            default_ttl: opts.ttl,
            total_bytes: 0,
            tick: 0,
        };
        return self;
    }

    pub fn driver(*_): Driver {
        return Driver{
            name: "lru-cache",
            flags: DriverFlags{ max_depth: true, ttl: true, readonly: false, watchable: false },
            ctx: unsafe { @ptrCast(_) },
            vtable: &LRU_VTABLE,
        };
    }

    static fn asSelf(ctx: *anyopaque): *LruCacheDriver {
        return unsafe { @ptrCast(@alignCast(ctx)) };
    }

    static fn findIdx(drv: *LruCacheDriver, key: []const u8): usize? {
        for (i of 0..drv.entries.items.len) {
            if (strEq(drv.entries.items[i].key, key)) return @intCast(i);
        }
        return null;
    }

    static fn evictOne(drv: *LruCacheDriver, allocator: std.mem.Allocator) {
        if (drv.entries.items.len == 0) return;
        let oldest_idx: usize = 0;
        let oldest_seq: u64 = drv.entries.items[0].access_seq;
        for (i of 1..drv.entries.items.len) {
            if (drv.entries.items[i].access_seq < oldest_seq) {
                oldest_seq = drv.entries.items[i].access_seq;
                oldest_idx = @intCast(i);
            }
        }
        let rem = drv.entries.orderedRemove(oldest_idx);
        drv.total_bytes -= rem.value.len;
        unsafe { allocator.free(rem.key); }
        unsafe { allocator.free(rem.value); }
    }

    static fn vHasItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !bool {
        * = allocator; * = opts;
        return LruCacheDriver.findIdx(LruCacheDriver.asSelf(ctx), key) != null;
    }

    static fn vGetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !([]u8)? {
        * = opts;
        let self = LruCacheDriver.asSelf(ctx);
        const idx = LruCacheDriver.findIdx(self, key) orelse return null;
        self.tick += 1;
        self.entries.items[idx].access_seq = self.tick;
        return try unsafe { allocator.dupe(u8, self.entries.items[idx].value) };
    }

    static fn vSetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        let self = LruCacheDriver.asSelf(ctx);
        self.tick += 1;
        const ttl = opts.ttl orelse self.default_ttl;
        if (idx := LruCacheDriver.findIdx(self, key)) {
            const val_dup = try unsafe { allocator.dupe(u8, value) };
            self.total_bytes -= self.entries.items[idx].value.len;
            unsafe { allocator.free(self.entries.items[idx].value); }
            self.entries.items[idx].value = val_dup;
            self.entries.items[idx].access_seq = self.tick;
            self.entries.items[idx].expires_at = if (ttl > 0) self.tick + ttl else 0;
            self.total_bytes += val_dup.len;
        } else {
            while (self.entries.items.len >= self.max) {
                LruCacheDriver.evictOne(self, allocator);
            }
            const k_dup = try unsafe { allocator.dupe(u8, key) };
            errdefer { unsafe { allocator.free(k_dup); } }
            const v_dup = try unsafe { allocator.dupe(u8, value) };
            errdefer { unsafe { allocator.free(v_dup); } }
            try self.entries.append(allocator, LruEntry{
                key: k_dup,
                value: v_dup,
                access_seq: self.tick,
                expires_at: if (ttl > 0) self.tick + ttl else 0,
            });
            self.total_bytes += v_dup.len;
        }
        if (self.max_size > 0) {
            while (self.total_bytes > self.max_size && self.entries.items.len > 1) {
                LruCacheDriver.evictOne(self, allocator);
            }
        }
    }

    static fn vRemoveItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !void {
        * = opts;
        let self = LruCacheDriver.asSelf(ctx);
        const idx = LruCacheDriver.findIdx(self, key) orelse return;
        let rem = self.entries.orderedRemove(idx);
        self.total_bytes -= rem.value.len;
        unsafe { allocator.free(rem.key); }
        unsafe { allocator.free(rem.value); }
    }

    static fn vGetKeys(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8, opts: TransactionOptions): ![][]u8 {
        const self = LruCacheDriver.asSelf(ctx);
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (k of out.items) unsafe { allocator.free(k); }
            out.deinit(allocator);
        }
        for (e of self.entries.items) {
            if (filterKeyByBase(e.key, base) && filterKeyByDepth(e.key, opts.max_depth)) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, e.key) });
            }
        }
        const slice = try out.toOwnedSlice(allocator);
        sortKeyList(slice);
        return slice;
    }

    static fn vGetMeta(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !StorageMeta? {
        * = allocator; * = opts;
        let self = LruCacheDriver.asSelf(ctx);
        const idx = LruCacheDriver.findIdx(self, key) orelse return null;
        return StorageMeta{ size: self.entries.items[idx].value.len, ttl: self.entries.items[idx].expires_at };
    }

    static fn vClear(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8): !void {
        let self = LruCacheDriver.asSelf(ctx);
        let i: usize = 0;
        while (i < self.entries.items.len) {
            if (filterKeyByBase(self.entries.items[i].key, base)) {
                let rem = self.entries.orderedRemove(i);
                self.total_bytes -= rem.value.len;
                unsafe { allocator.free(rem.key); }
                unsafe { allocator.free(rem.value); }
            } else {
                i += 1;
            }
        }
    }

    static fn vDispose(ctx: *anyopaque, allocator: std.mem.Allocator) {
        let self = LruCacheDriver.asSelf(ctx);
        for (e of self.entries.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.value); }
        }
        self.entries.deinit(allocator);
        unsafe { allocator.destroy(self); }
    }
}

const LRU_VTABLE = DriverVTable{
    hasItem: LruCacheDriver.vHasItem,
    getItem: LruCacheDriver.vGetItem,
    setItem: LruCacheDriver.vSetItem,
    removeItem: LruCacheDriver.vRemoveItem,
    getKeys: LruCacheDriver.vGetKeys,
    getMeta: LruCacheDriver.vGetMeta,
    clear: LruCacheDriver.vClear,
    dispose: LruCacheDriver.vDispose,
};

pub fn lruCacheDriver(allocator: std.mem.Allocator, opts: LruDriverOptions): !Driver {
    const ld = try LruCacheDriver.create(allocator, opts);
    return ld.driver();
}

// ============================================================================
// 5. Overlay Driver (dist/drivers/overlay.mjs)
// ============================================================================

pub const OVERLAY_REMOVED: []const u8 = "__OVERLAY_REMOVED__";

pub struct OverlayDriver {
    pub layers: []Driver,

    pub static fn create(allocator: std.mem.Allocator, layers: []const Driver): !*OverlayDriver {
        if (layers.len == 0) return StorageError.MissingRequiredOption;
        let self = try unsafe { allocator.create(OverlayDriver) };
        self.* = OverlayDriver{
            layers: try unsafe { allocator.dupe(Driver, layers) },
        };
        return self;
    }

    pub fn driver(*_): Driver {
        return Driver{
            name: "overlay",
            flags: DriverFlags{ max_depth: true, ttl: false, readonly: false, watchable: false },
            ctx: unsafe { @ptrCast(_) },
            vtable: &OVERLAY_VTABLE,
        };
    }

    static fn asSelf(ctx: *anyopaque): *OverlayDriver {
        return unsafe { @ptrCast(@alignCast(ctx)) };
    }

    static fn vHasItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !bool {
        const self = OverlayDriver.asSelf(ctx);
        for (layer of self.layers) {
            if (val := try layer.getItem(allocator, key, opts)) {
                defer { unsafe { allocator.free(val); } }
                if (strEq(val, OVERLAY_REMOVED)) return false;
                return true;
            }
        }
        return false;
    }

    static fn vGetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !([]u8)? {
        const self = OverlayDriver.asSelf(ctx);
        for (layer of self.layers) {
            if (val := try layer.getItem(allocator, key, opts)) {
                if (strEq(val, OVERLAY_REMOVED)) {
                    unsafe { allocator.free(val); }
                    return null;
                }
                return val;
            }
        }
        return null;
    }

    static fn vSetItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        const self = OverlayDriver.asSelf(ctx);
        try self.layers[0].setItem(allocator, key, value, opts);
    }

    static fn vRemoveItem(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !void {
        const self = OverlayDriver.asSelf(ctx);
        try self.layers[0].setItem(allocator, key, OVERLAY_REMOVED, opts);
    }

    static fn vGetKeys(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8, opts: TransactionOptions): ![][]u8 {
        const self = OverlayDriver.asSelf(ctx);
        let seen = std.StringHashMap(bool).init(allocator);
        defer {
            let it = seen.keyIterator();
            while (kp := it.next()) unsafe { allocator.free(kp.*); }
            seen.deinit();
        }
        for (layer of self.layers) {
            const lkeys = try layer.getKeys(allocator, base, opts);
            defer {
                for (k of lkeys) unsafe { allocator.free(k); }
                unsafe { allocator.free(lkeys); }
            }
            for (k of lkeys) {
                if (seen.contains(k)) continue;
                const val = try layer.getItem(allocator, k, opts);
                let removed = false;
                if (v := val) {
                    removed = strEq(v, OVERLAY_REMOVED);
                    unsafe { allocator.free(v); }
                }
                try seen.put(try unsafe { allocator.dupe(u8, k) }, !removed);
            }
        }
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (k of out.items) unsafe { allocator.free(k); }
            out.deinit(allocator);
        }
        let it = seen.iterator();
        while (entry := it.next()) {
            if (entry.value_ptr.*) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, entry.key_ptr.*) });
            }
        }
        const slice = try out.toOwnedSlice(allocator);
        sortKeyList(slice);
        return slice;
    }

    static fn vGetMeta(ctx: *anyopaque, allocator: std.mem.Allocator, key: []const u8, opts: TransactionOptions): !StorageMeta? {
        const self = OverlayDriver.asSelf(ctx);
        for (layer of self.layers) {
            if (try layer.hasItem(allocator, key, opts)) {
                return try layer.getMeta(allocator, key, opts);
            }
        }
        return null;
    }

    static fn vClear(ctx: *anyopaque, allocator: std.mem.Allocator, base: []const u8): !void {
        const self = OverlayDriver.asSelf(ctx);
        try self.layers[0].clear(allocator, base);
    }

    static fn vDispose(ctx: *anyopaque, allocator: std.mem.Allocator) {
        let self = OverlayDriver.asSelf(ctx);
        for (layer of self.layers) {
            layer.dispose(allocator);
        }
        unsafe { allocator.free(self.layers); }
        unsafe { allocator.destroy(self); }
    }
}

const OVERLAY_VTABLE = DriverVTable{
    hasItem: OverlayDriver.vHasItem,
    getItem: OverlayDriver.vGetItem,
    setItem: OverlayDriver.vSetItem,
    removeItem: OverlayDriver.vRemoveItem,
    getKeys: OverlayDriver.vGetKeys,
    getMeta: OverlayDriver.vGetMeta,
    clear: OverlayDriver.vClear,
    dispose: OverlayDriver.vDispose,
};

pub fn overlayDriver(allocator: std.mem.Allocator, layers: []const Driver): !Driver {
    const od = try OverlayDriver.create(allocator, layers);
    return od.driver();
}

// ============================================================================
// 6. WebStorage Prefix Driver (localstorage / session-storage)
// ============================================================================

pub struct WebStorageOptions {
    pub base: []const u8 = "",
    pub session: bool = false,
}

pub fn localStorageDriver(allocator: std.mem.Allocator, opts: WebStorageOptions): !Driver {
    * = opts;
    let d = try memoryDriver(allocator);
    d.name = "localstorage";
    return d;
}

pub fn sessionStorageDriver(allocator: std.mem.Allocator, opts: WebStorageOptions): !Driver {
    * = opts;
    let d = try memoryDriver(allocator);
    d.name = "session-storage";
    return d;
}
