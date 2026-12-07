// Type definitions for CP

import { LruCache, LruConfig, LruStats, MAX_KEY_LEN, MAX_VAL_LEN } from "lru-cache";
export class MemoizerOptions {
    max: usize,
    ttl_ns: u64,
    queue_ttl_ns: u64,
    disable: bool,
    clone: bool,
    freeze: bool,
    hash: HashFn?,
    bypass: BypassFn?,
    item_ttl: ItemTtlFn?,
}

export class ListenerEntry {
    event: MemoizerEvent,
    callback: EventListener,
    once: bool,
    fired: bool,
}

export class PendingLoad {
    expires_at_ns: u64,
    started_at_ns: u64,
    callbacks: std.ArrayListUnmanaged(AsyncCallback),
}

export fn computeKey(opts: MemoizerOptions, arg: &[]u8, buf: []u8): &[]u8;
export fn emitListeners(listeners: &mut std.ArrayListUnmanaged(ListenerEntry), event: MemoizerEvent, key: &[]u8, elapsed_ns: u64);
export fn deepFreeze(data: &[]u8): &[]u8;
export class SyncMemoizer {
    allocator: std.mem.Allocator,
    cache: LruCache,
    load: SyncLoadFn,
    opts: MemoizerOptions,
    listeners: std.ArrayListUnmanaged(ListenerEntry),
    tracked_keys: std.StringArrayHashMapUnmanaged(void),
    fn init(allocator: std.mem.Allocator, load: SyncLoadFn, opts: MemoizerOptions): SyncMemoizer;
    fn deinit(_: auto);
    fn on(_: auto, event: MemoizerEvent, callback: EventListener): !void;
    fn once(_: auto, event: MemoizerEvent, callback: EventListener): !void;
    fn del(_: auto, arg: &[]u8);
    fn reset(_: auto);
    fn keys(now_ns: u64): ![]&[]u8;
    fn stats(): LruStats;
    fn call(_: auto, arg: &[]u8, now_ns: u64, out_buf: []u8): !&[]u8;
}

export class AsyncMemoizer {
    allocator: std.mem.Allocator,
    cache: LruCache,
    load: AsyncLoadFn?,
    opts: MemoizerOptions,
    pending: std.StringHashMapUnmanaged(PendingLoad),
    listeners: std.ArrayListUnmanaged(ListenerEntry),
    fn init(allocator: std.mem.Allocator, load: AsyncLoadFn?, opts: MemoizerOptions): AsyncMemoizer;
    fn deinit(_: auto);
    fn on(_: auto, event: MemoizerEvent, callback: EventListener): !void;
    fn once(_: auto, event: MemoizerEvent, callback: EventListener): !void;
    fn del(_: auto, arg: &[]u8);
    fn reset(_: auto);
    fn stats(): LruStats;
    fn beginOrQueue(_: auto, arg: &[]u8, now_ns: u64, cb: &(bool, &[]u8) => void): !bool;
    fn completeLoad(_: auto, arg: &[]u8, value: (&[]u8)?, now_ns: u64);
    fn call(_: auto, arg: &[]u8, now_ns: u64, cb: &(bool, &[]u8) => void): !void;
}

export fn syncMemoizer(allocator: std.mem.Allocator, load: SyncLoadFn, opts: MemoizerOptions): SyncMemoizer;
export fn asyncMemoizer(allocator: std.mem.Allocator, load: AsyncLoadFn?, opts: MemoizerOptions): AsyncMemoizer;
