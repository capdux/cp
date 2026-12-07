// Type definitions for CP

import { ObjectId } from "gix-hash";
export class Hasher {
    state: u64,
    fn init(): Hasher;
    fn default(): Hasher;
    fn finish(): u64;
    fn write(_: auto, bytes: &[]u8);
    fn hashObjectId(id: ObjectId): u64;
}

export class Builder {
    fn init(): Builder;
    fn default(): Builder;
    fn buildHasher(): Hasher;
    fn hashOne(bytes: &[]u8): u64;
}

export class ObjectIdContext {
    fn hash(key: ObjectId): u64;
    fn eql(a: ObjectId, b: ObjectId): bool;
}

export class ObjectHashMap {
    inner: Inner,
    fn init(): ObjectHashMap<V>;
    fn default(): ObjectHashMap<V>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn reserve(_: auto, alloc: std.mem.Allocator, additional: u32): !void;
    fn get(key: ObjectId): V?;
    fn getPtr(_: auto, key: ObjectId): (&mut V)?;
    fn containsKey(key: ObjectId): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, key: ObjectId, value: V): !V?;
    fn remove(_: auto, key: ObjectId): V?;
}

export class HashSet {
    inner: Inner,
    fn init(): HashSet;
    fn default(): HashSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn contains(key: ObjectId): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, key: ObjectId): !bool;
    fn remove(_: auto, key: ObjectId): bool;
}

export class ObjectIdMap {
    shards: [256]Shard,
    fn init(): ObjectIdMap<V>;
    fn default(): ObjectIdMap<V>;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, key: ObjectId, value: V): !V?;
    fn get(_: auto, key: ObjectId): V?;
}

