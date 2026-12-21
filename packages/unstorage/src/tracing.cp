const std = @import("std");
import {
    StorageMeta,
    TransactionOptions,
    KeyValueEntry,
    OwnedKeyValue,
    normalizeKey,
    normalizeBaseKey,
    isMetaKey,
} from "./utils.cp";
import { Storage } from "./storage.cp";

// ============================================================================
// Storage Tracing & Instrumentation (matching unstorage/dist/tracing.mjs)
// ============================================================================

pub enum TraceOperation {
    getItem,
    getMeta,
    setItem,
    removeItem,
    getKeys,
    clear,
    hasItem,
    setItems,
    getItems,
    getItemRaw,
    setItemRaw,

    pub fn channelName(): []const u8 {
        if (_ == .getItem || _ == .getMeta) return "unstorage.getItem";
        if (_ == .setItem) return "unstorage.setItem";
        if (_ == .removeItem) return "unstorage.removeItem";
        if (_ == .getKeys) return "unstorage.getKeys";
        if (_ == .clear) return "unstorage.clear";
        if (_ == .hasItem) return "unstorage.hasItem";
        if (_ == .setItems) return "unstorage.setItems";
        if (_ == .getItems) return "unstorage.getItems";
        if (_ == .getItemRaw) return "unstorage.getItemRaw";
        return "unstorage.setItemRaw";
    }

    pub fn operationName(): []const u8 {
        if (_ == .getItem) return "getItem";
        if (_ == .getMeta) return "getMeta";
        if (_ == .setItem) return "setItem";
        if (_ == .removeItem) return "removeItem";
        if (_ == .getKeys) return "getKeys";
        if (_ == .clear) return "clear";
        if (_ == .hasItem) return "hasItem";
        if (_ == .setItems) return "setItems";
        if (_ == .getItems) return "getItems";
        if (_ == .getItemRaw) return "getItemRaw";
        return "setItemRaw";
    }

    pub fn isBaseOp(): bool {
        return _ == .getKeys || _ == .clear;
    }

    pub fn supportsMetaFlag(): bool {
        return _ == .getItem || _ == .setItem || _ == .removeItem || _ == .getMeta;
    }
}

pub struct TraceRecord {
    pub channel: []const u8,
    pub operation: TraceOperation,
    pub key: []u8,
    pub is_meta: bool,
    pub mount_base: []const u8,
    pub driver_name: []const u8,
    pub succeeded: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
    }
}

pub type TraceSubscriber = fn (TraceRecord) void;

pub struct TracedStorage {
    pub storage: *Storage,
    pub traced: bool = true,
    pub records: std.ArrayList(TraceRecord) = .empty,
    pub subscribers: std.ArrayList(TraceSubscriber) = .empty,

    pub static fn init(storage: *Storage): TracedStorage {
        return TracedStorage{
            storage: storage,
            traced: true,
            records: .empty,
            subscribers: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.records.items.len) {
            _.records.items[i].deinit(allocator);
        }
        _.records.deinit(allocator);
        _.subscribers.deinit(allocator);
    }

    pub fn subscribe(*_, allocator: std.mem.Allocator, cb: TraceSubscriber): !void {
        try _.subscribers.append(allocator, cb);
    }

    pub fn recordCount(): usize {
        return _.records.items.len;
    }

    pub fn clearRecords(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.records.items.len) {
            _.records.items[i].deinit(allocator);
        }
        _.records.clearRetainingCapacity();
    }

    fn emit(*_, allocator: std.mem.Allocator, op: TraceOperation, raw_key: []const u8, succeeded: bool): !void {
        const norm = if (op.isBaseOp())
            try normalizeBaseKey(allocator, raw_key)
        else
            try normalizeKey(allocator, raw_key);
        errdefer { unsafe { allocator.free(norm); } }

        const is_meta = (op == .getMeta) || (op.supportsMetaFlag() && isMetaKey(norm));
        const m = _.storage.getMount(norm);
        const rec = TraceRecord{
            channel: op.channelName(),
            operation: op,
            key: norm,
            is_meta: is_meta,
            mount_base: m.base,
            driver_name: m.driver.name,
            succeeded: succeeded,
        };
        try _.records.append(allocator, rec);
        for (cb of _.subscribers.items) {
            cb(rec);
        }
    }

    pub fn hasItem(*_, allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !bool {
        const res = _.storage.hasItem(allocator, raw_key, opts) catch |e| {
            _.emit(allocator, .hasItem, raw_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .hasItem, raw_key, true);
        return res;
    }

    pub fn has(*_, allocator: std.mem.Allocator, raw_key: []const u8): !bool {
        return try _.hasItem(allocator, raw_key, TransactionOptions{});
    }

    pub fn getItem(*_, allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !([]u8)? {
        const res = _.storage.getItem(allocator, raw_key, opts) catch |e| {
            _.emit(allocator, .getItem, raw_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .getItem, raw_key, true);
        return res;
    }

    pub fn get(*_, allocator: std.mem.Allocator, raw_key: []const u8): !([]u8)? {
        return try _.getItem(allocator, raw_key, TransactionOptions{});
    }

    pub fn getItemRaw(*_, allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !([]u8)? {
        const res = _.storage.getItemRaw(allocator, raw_key, opts) catch |e| {
            _.emit(allocator, .getItemRaw, raw_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .getItemRaw, raw_key, true);
        return res;
    }

    pub fn getItems(*_, allocator: std.mem.Allocator, raw_keys: []const []const u8, opts: TransactionOptions): ![]OwnedKeyValue {
        const first_key: []const u8 = if (raw_keys.len > 0) raw_keys[0] else "";
        const res = _.storage.getItems(allocator, raw_keys, opts) catch |e| {
            _.emit(allocator, .getItems, first_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .getItems, first_key, true);
        return res;
    }

    pub fn getMeta(*_, allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !StorageMeta {
        const res = _.storage.getMeta(allocator, raw_key, opts) catch |e| {
            _.emit(allocator, .getMeta, raw_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .getMeta, raw_key, true);
        return res;
    }

    pub fn setItem(*_, allocator: std.mem.Allocator, raw_key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        _.storage.setItem(allocator, raw_key, value, opts) catch |e| {
            _.emit(allocator, .setItem, raw_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .setItem, raw_key, true);
    }

    pub fn set(*_, allocator: std.mem.Allocator, raw_key: []const u8, value: []const u8): !void {
        try _.setItem(allocator, raw_key, value, TransactionOptions{});
    }

    pub fn setItemRaw(*_, allocator: std.mem.Allocator, raw_key: []const u8, value: []const u8, opts: TransactionOptions): !void {
        _.storage.setItemRaw(allocator, raw_key, value, opts) catch |e| {
            _.emit(allocator, .setItemRaw, raw_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .setItemRaw, raw_key, true);
    }

    pub fn setItems(*_, allocator: std.mem.Allocator, items: []const KeyValueEntry, opts: TransactionOptions): !void {
        const first_key: []const u8 = if (items.len > 0) items[0].key else "";
        _.storage.setItems(allocator, items, opts) catch |e| {
            _.emit(allocator, .setItems, first_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .setItems, first_key, true);
    }

    pub fn removeItem(*_, allocator: std.mem.Allocator, raw_key: []const u8, opts: TransactionOptions): !void {
        _.storage.removeItem(allocator, raw_key, opts) catch |e| {
            _.emit(allocator, .removeItem, raw_key, false) catch {};
            return e;
        };
        try _.emit(allocator, .removeItem, raw_key, true);
    }

    pub fn del(*_, allocator: std.mem.Allocator, raw_key: []const u8): !void {
        try _.removeItem(allocator, raw_key, TransactionOptions{ remove_meta: true });
    }

    pub fn remove(*_, allocator: std.mem.Allocator, raw_key: []const u8): !void {
        try _.removeItem(allocator, raw_key, TransactionOptions{ remove_meta: true });
    }

    pub fn getKeys(*_, allocator: std.mem.Allocator, raw_base: []const u8, opts: TransactionOptions): ![][]u8 {
        const res = _.storage.getKeys(allocator, raw_base, opts) catch |e| {
            _.emit(allocator, .getKeys, raw_base, false) catch {};
            return e;
        };
        try _.emit(allocator, .getKeys, raw_base, true);
        return res;
    }

    pub fn keys(*_, allocator: std.mem.Allocator, raw_base: []const u8): ![][]u8 {
        return try _.getKeys(allocator, raw_base, TransactionOptions{});
    }

    pub fn clear(*_, allocator: std.mem.Allocator, raw_base: []const u8): !void {
        _.storage.clear(allocator, raw_base) catch |e| {
            _.emit(allocator, .clear, raw_base, false) catch {};
            return e;
        };
        try _.emit(allocator, .clear, raw_base, true);
    }
}

pub fn withTracing(storage: *Storage): TracedStorage {
    return TracedStorage.init(storage);
}
