// Source: crates.io/gix-hashtable@0.19.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 112 -> CP LOC: 124 (110.7%)
// Customized HashMap, HashSet, Hasher, and sharded sync ObjectIdMap optimized for Git ObjectId keys.

import { ObjectId } from "gix-hash";

const std = @import("std");

/// Pre-hashed key hasher that reads the first 8 bytes as a native-endian u64.
pub struct Hasher {
    state: u64 = 0,

    pub static fn init(): Hasher { return Hasher { state: 0 }; }
    pub static fn default(): Hasher { return Hasher { state: 0 }; }
    pub fn finish(): u64 { return _.state; }
    pub fn write(*_, bytes: []const u8) {
        if (bytes.len < 8) { @panic("gix-hashtable: Hasher.write requires at least 8 bytes"); }
        _.state = std.mem.readInt(u64, bytes[0..8], @import("builtin").cpu.arch.endian());
    }
    pub static fn hashObjectId(id: ObjectId): u64 {
        let h = Hasher.init();
        h.write(id.asSlice());
        return h.finish();
    }
}

/// BuildHasher creating pre-hashed ObjectId Hasher instances.
pub struct Builder {
    pub static fn init(): Builder { return Builder {}; }
    pub static fn default(): Builder { return Builder {}; }
    pub fn buildHasher(): Hasher { return Hasher.init(); }
    pub fn hashOne(bytes: []const u8): u64 {
        let h = Hasher.init();
        h.write(bytes);
        return h.finish();
    }
}

/// HashMap context for ObjectId keys using the first 8 bytes directly as hash.
pub struct ObjectIdContext {
    pub fn hash(key: ObjectId): u64 {
        * = _;
        return Hasher.hashObjectId(key);
    }
    pub fn eql(a: ObjectId, b: ObjectId): bool {
        * = _;
        return a.eql(b);
    }
}

/// Fast HashMap specialized for pre-hashed Git ObjectId keys.
pub struct ObjectHashMap<V> {
    const Inner = std.HashMapUnmanaged(ObjectId, V, ObjectIdContext, 80);
    inner: Inner = Inner {},

    pub static fn init(): ObjectHashMap<V> { return ObjectHashMap<V> { inner: Inner {} }; }
    pub static fn default(): ObjectHashMap<V> { return ObjectHashMap<V>.init(); }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn len(): usize { return _.inner.count(); }
    pub fn isEmpty(): bool { return _.inner.count() == 0; }
    pub fn clear(*_) { _.inner.clearRetainingCapacity(); }
    pub fn reserve(*_, alloc: std.mem.Allocator, additional: u32): !void {
        try _.inner.ensureUnusedCapacity(alloc, additional);
    }
    pub fn get(key: ObjectId): V? { return _.inner.get(key); }
    pub fn getPtr(*_, key: ObjectId): (*V)? { return _.inner.getPtr(key); }
    pub fn containsKey(key: ObjectId): bool { return _.inner.contains(key); }
    pub fn insert(*_, alloc: std.mem.Allocator, key: ObjectId, value: V): !V? {
        const prev = _.inner.get(key);
        try _.inner.put(alloc, key, value);
        return prev;
    }
    pub fn remove(*_, key: ObjectId): V? {
        if (kv := _.inner.fetchRemove(key)) { return kv.value; }
        return null;
    }
}

/// Fast HashSet specialized for pre-hashed Git ObjectId keys.
pub struct HashSet {
    const Inner = std.HashMapUnmanaged(ObjectId, void, ObjectIdContext, 80);
    inner: Inner = Inner {},

    pub static fn init(): HashSet { return HashSet { inner: Inner {} }; }
    pub static fn default(): HashSet { return HashSet.init(); }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn len(): usize { return _.inner.count(); }
    pub fn isEmpty(): bool { return _.inner.count() == 0; }
    pub fn clear(*_) { _.inner.clearRetainingCapacity(); }
    pub fn contains(key: ObjectId): bool { return _.inner.contains(key); }
    pub fn insert(*_, alloc: std.mem.Allocator, key: ObjectId): !bool {
        const existed = _.inner.contains(key);
        try _.inner.put(alloc, key, {});
        return !existed;
    }
    pub fn remove(*_, key: ObjectId): bool { return _.inner.remove(key); }
}

/// Thread-safe 256-sharded map associating values with ObjectIds (sharded by first byte).
pub struct ObjectIdMap<V> {
    const Shard = struct { mu: std.Thread.Mutex = std.Thread.Mutex {}, map: ObjectHashMap<V> = ObjectHashMap<V>.init() };
    shards: [256]Shard,

    pub static fn init(): ObjectIdMap<V> {
        let res: ObjectIdMap<V> = undefined;
        for (i of 0..256) { res.shards[i] = Shard { mu: std.Thread.Mutex {}, map: ObjectHashMap<V>.init() }; }
        return res;
    }
    pub static fn default(): ObjectIdMap<V> { return ObjectIdMap<V>.init(); }
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0..256) { _.shards[i].map.deinit(alloc); }
    }
    pub fn insert(*_, alloc: std.mem.Allocator, key: ObjectId, value: V): !V? {
        const idx: usize = key.asSlice()[0];
        _.shards[idx].mu.lock();
        defer _.shards[idx].mu.unlock();
        return try _.shards[idx].map.insert(alloc, key, value);
    }
    pub fn get(*_, key: ObjectId): V? {
        const idx: usize = key.asSlice()[0];
        _.shards[idx].mu.lock();
        defer _.shards[idx].mu.unlock();
        return _.shards[idx].map.get(key);
    }
}
