// Source: npm/lru-memoizer@3.0.0 (https://github.com/jfromaniello/lru-memoizer, MIT) | Upstream LOC: 231 -> CP LOC: 260 (112.6%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { LruCache, LruConfig, LruStats, MAX_KEY_LEN, MAX_VAL_LEN } from "lru-cache";

pub const MemoizerEvent = enum { hit, miss, queue, loaded };

pub const EventListener = *const fn (MemoizerEvent, []const u8, u64) void;
pub const HashFn = *const fn ([]const u8, []u8) []const u8;
pub const BypassFn = *const fn ([]const u8) bool;
pub const ItemTtlFn = *const fn ([]const u8, []const u8) u64;
pub const SyncLoadFn = *const fn ([]const u8, []u8) []const u8;
pub const AsyncCallback = *const fn (bool, []const u8) void;
pub const OptSlice = ([]const u8)?;
pub const AsyncLoadFn = *const fn ([]const u8, []u8) OptSlice;

pub struct MemoizerOptions {
    pub max: usize = 256,
    pub ttl_ns: u64 = 0,
    pub queue_ttl_ns: u64 = 1_000_000_000,
    pub disable: bool = false,
    pub clone: bool = false,
    pub freeze: bool = false,
    pub hash: HashFn? = null,
    pub bypass: BypassFn? = null,
    pub item_ttl: ItemTtlFn? = null,
}

struct ListenerEntry {
    event: MemoizerEvent,
    callback: EventListener,
    once: bool,
    fired: bool,
}

struct PendingLoad {
    expires_at_ns: u64,
    started_at_ns: u64,
    callbacks: std.ArrayListUnmanaged(AsyncCallback),
}

fn computeKey(opts: MemoizerOptions, arg: []const u8, buf: []u8): []const u8 {
    if (opts.hash != null) return opts.hash.?(arg, buf);
    return if (arg.len == 0) "_" else arg;
}

fn emitListeners(listeners: *std.ArrayListUnmanaged(ListenerEntry), event: MemoizerEvent, key: []const u8, elapsed_ns: u64) {
    for (i of 0..listeners.items.len) {
        if (listeners.items[i].event == event && !listeners.items[i].fired) {
            if (listeners.items[i].once) listeners.items[i].fired = true;
            listeners.items[i].callback(event, key, elapsed_ns);
        }
    }
}

/// Deep-freeze helper (returns an immutable read-only slice view, parity with `freeze.js`).
pub fn deepFreeze(data: []const u8): []const u8 {
    return data;
}

/// Synchronous LRU memoizer wrapping `LruCache` with bypass, itemTTL, clone, freeze, and events.
pub struct SyncMemoizer {
    allocator: std.mem.Allocator,
    cache: LruCache,
    load: SyncLoadFn,
    opts: MemoizerOptions,
    listeners: std.ArrayListUnmanaged(ListenerEntry),
    tracked_keys: std.StringArrayHashMapUnmanaged(void),

    pub static fn init(allocator: std.mem.Allocator, load: SyncLoadFn, opts: MemoizerOptions): SyncMemoizer {
        return SyncMemoizer {
            allocator: allocator,
            cache: LruCache.init(LruConfig { max_entries: opts.max, default_ttl_ns: opts.ttl_ns }),
            load: load,
            opts: opts,
            listeners: .empty,
            tracked_keys: .empty,
        };
    }

    pub fn deinit(*_) {
        _.listeners.deinit(_.allocator);
        let it = _.tracked_keys.iterator();
        while (entry := it.next()) unsafe { _.allocator.free(entry.key_ptr.*); }
        _.tracked_keys.deinit(_.allocator);
    }

    pub fn on(*_, event: MemoizerEvent, callback: EventListener): !void {
        try _.listeners.append(_.allocator, ListenerEntry { event: event, callback: callback, once: false, fired: false });
    }
    pub fn once(*_, event: MemoizerEvent, callback: EventListener): !void {
        try _.listeners.append(_.allocator, ListenerEntry { event: event, callback: callback, once: true, fired: false });
    }
    pub fn del(*_, arg: []const u8) {
        let key_buf: [MAX_KEY_LEN]u8 = undefined;
        const key = computeKey(_.opts, arg, &key_buf);
        * = _.cache.remove(key);
        if (kv := _.tracked_keys.fetchOrderedRemove(key)) unsafe { _.allocator.free(kv.key); }
    }
    pub fn reset(*_) {
        _.cache.clear();
        let it = _.tracked_keys.iterator();
        while (entry := it.next()) unsafe { _.allocator.free(entry.key_ptr.*); }
        _.tracked_keys.clearRetainingCapacity();
    }
    pub fn keys(now_ns: u64): ![][]const u8 {
        let out: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer out.deinit(_.allocator);
        const all = _.tracked_keys.keys();
        for (i of 0..all.len) {
            if (_.cache.contains(all[i], now_ns)) try out.append(_.allocator, all[i]);
        }
        return try out.toOwnedSlice(_.allocator);
    }
    pub fn stats(): LruStats { return _.cache.stats(); }

    pub fn call(*_, arg: []const u8, now_ns: u64, out_buf: []u8): ![]const u8 {
        if (_.opts.disable) return _.load(arg, out_buf);
        if (_.opts.bypass != null && _.opts.bypass.?(arg)) {
            emitListeners(&_.listeners, .miss, arg, 0);
            return _.load(arg, out_buf);
        }
        let key_buf: [MAX_KEY_LEN]u8 = undefined;
        const key = computeKey(_.opts, arg, &key_buf);
        if (cached := _.cache.get(key, now_ns)) {
            emitListeners(&_.listeners, .hit, key, 0);
            if (_.opts.clone && out_buf.len >= cached.len) {
                std.mem.copyForwards(u8, out_buf[0..cached.len], cached);
                return if (_.opts.freeze) deepFreeze(out_buf[0..cached.len]) else out_buf[0..cached.len];
            }
            return if (_.opts.freeze) deepFreeze(cached) else cached;
        }
        emitListeners(&_.listeners, .miss, key, 0);
        const loaded = _.load(arg, out_buf);
        const ttl = if (_.opts.item_ttl != null) _.opts.item_ttl.?(arg, loaded) else _.opts.ttl_ns;
        * = _.cache.putWithOptions(key, loaded, ttl, 0, now_ns);
        if (!_.tracked_keys.contains(key)) {
            const owned_k = try unsafe { _.allocator.dupe(u8, key) };
            try _.tracked_keys.put(_.allocator, owned_k, {});
        }
        return if (_.opts.freeze) deepFreeze(loaded) else loaded;
    }
}

/// Asynchronous LRU memoizer with in-flight request coalescing (`queueTTL`) and events.
pub struct AsyncMemoizer {
    allocator: std.mem.Allocator,
    cache: LruCache,
    load: AsyncLoadFn?,
    opts: MemoizerOptions,
    pending: std.StringHashMapUnmanaged(PendingLoad),
    listeners: std.ArrayListUnmanaged(ListenerEntry),

    pub static fn init(allocator: std.mem.Allocator, load: AsyncLoadFn?, opts: MemoizerOptions): AsyncMemoizer {
        return AsyncMemoizer {
            allocator: allocator,
            cache: LruCache.init(LruConfig { max_entries: opts.max, default_ttl_ns: opts.ttl_ns }),
            load: load,
            opts: opts,
            pending: .empty,
            listeners: .empty,
        };
    }

    pub fn deinit(*_) {
        let it = _.pending.iterator();
        while (entry := it.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            entry.value_ptr.callbacks.deinit(_.allocator);
        }
        _.pending.deinit(_.allocator);
        _.listeners.deinit(_.allocator);
    }

    pub fn on(*_, event: MemoizerEvent, callback: EventListener): !void {
        try _.listeners.append(_.allocator, ListenerEntry { event: event, callback: callback, once: false, fired: false });
    }
    pub fn once(*_, event: MemoizerEvent, callback: EventListener): !void {
        try _.listeners.append(_.allocator, ListenerEntry { event: event, callback: callback, once: true, fired: false });
    }
    pub fn del(*_, arg: []const u8) {
        let key_buf: [MAX_KEY_LEN]u8 = undefined;
        * = _.cache.remove(computeKey(_.opts, arg, &key_buf));
    }
    pub fn reset(*_) { _.cache.clear(); }
    pub fn stats(): LruStats { return _.cache.stats(); }

    /// Begin an async lookup; returns `true` if caller must load, `false` if cached or queued.
    pub fn beginOrQueue(*_, arg: []const u8, now_ns: u64, cb: *const fn (bool, []const u8) void): !bool {
        if (_.opts.disable) return true;
        if (_.opts.bypass != null && _.opts.bypass.?(arg)) {
            emitListeners(&_.listeners, .miss, arg, 0);
            return true;
        }
        let key_buf: [MAX_KEY_LEN]u8 = undefined;
        const key = computeKey(_.opts, arg, &key_buf);
        if (cached := _.cache.get(key, now_ns)) {
            emitListeners(&_.listeners, .hit, key, 0);
            cb(false, if (_.opts.freeze) deepFreeze(cached) else cached);
            return false;
        }
        if (pend := _.pending.getPtr(key)) {
            if (pend.expires_at_ns > now_ns) {
                try pend.callbacks.append(_.allocator, cb);
                emitListeners(&_.listeners, .queue, key, 0);
                return false;
            }
            pend.callbacks.clearRetainingCapacity();
            pend.started_at_ns = now_ns;
            pend.expires_at_ns = now_ns + _.opts.queue_ttl_ns;
            try pend.callbacks.append(_.allocator, cb);
            emitListeners(&_.listeners, .miss, key, 0);
            return true;
        }
        emitListeners(&_.listeners, .miss, key, 0);
        let q = ManagedVec<AsyncCallback>.init(_.allocator);
        try q.push(cb);
        const owned_k = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(owned_k); } }
        try _.pending.put(_.allocator, owned_k, PendingLoad {
            expires_at_ns: now_ns + _.opts.queue_ttl_ns,
            started_at_ns: now_ns,
            callbacks: q,
        });
        return true;
    }

    /// Complete an in-flight load for `arg`, caching on success and fanning out to queued callbacks.
    pub fn completeLoad(*_, arg: []const u8, value: ([]const u8)?, now_ns: u64) {
        let key_buf: [MAX_KEY_LEN]u8 = undefined;
        const key = computeKey(_.opts, arg, &key_buf);
        if (val := value) {
            const ttl = if (_.opts.item_ttl != null) _.opts.item_ttl.?(arg, val) else _.opts.ttl_ns;
            * = _.cache.putWithOptions(key, val, ttl, 0, now_ns);
        }
        if (kv := _.pending.fetchRemove(key)) {
            const elapsed = if (now_ns >= kv.value.started_at_ns) now_ns - kv.value.started_at_ns else 0;
            emitListeners(&_.listeners, .loaded, key, elapsed);
            const has_err = (value == null);
            const payload = value orelse "";
            for (i of 0..kv.value.callbacks.items.len) kv.value.callbacks.items[i](has_err, payload);
            let cbs = kv.value.callbacks;
            cbs.deinit(_.allocator);
            unsafe { _.allocator.free(kv.key); }
        }
    }

    /// Convenience one-shot async invocation using the configured `load` callback.
    pub fn call(*_, arg: []const u8, now_ns: u64, cb: *const fn (bool, []const u8) void): !void {
        if (!try _.beginOrQueue(arg, now_ns, cb)) return;
        if (_.load != null) {
            let val_buf: [MAX_VAL_LEN]u8 = undefined;
            const res = _.load.?(arg, &val_buf);
            if (_.opts.disable) { cb(res == null, res orelse ""); return; }
            _.completeLoad(arg, res, now_ns);
        }
    }
}

pub fn syncMemoizer(allocator: std.mem.Allocator, load: SyncLoadFn, opts: MemoizerOptions): SyncMemoizer { return SyncMemoizer.init(allocator, load, opts); }
pub fn asyncMemoizer(allocator: std.mem.Allocator, load: AsyncLoadFn?, opts: MemoizerOptions): AsyncMemoizer { return AsyncMemoizer.init(allocator, load, opts); }
