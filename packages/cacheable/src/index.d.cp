// Type definitions for CP

export error CacheableError { InvalidTtl, InvalidHash, StoreError, KeyNotFound, OutOfMemory }

export enum CacheableHooks {
    BEFORE_SET,
    AFTER_SET,
    BEFORE_SET_MANY,
    AFTER_SET_MANY,
    BEFORE_GET,
    AFTER_GET,
    BEFORE_GET_MANY,
    AFTER_GET_MANY,
    BEFORE_SECONDARY_SETS_PRIMARY
}

export enum CacheableEvents {
    ERROR,
    CACHE_HIT,
    CACHE_MISS
}

export enum CacheableSyncEvents {
    ERROR,
    SET,
    DELETE
}

export enum HashAlgorithm {
    SHA256,
    SHA512,
    DJB2,
    FNV1A
}

export class PerStoreTtl {
    primary: u64?,
    secondary: u64?,
}

export fn nowMs(): i64;
export fn shorthandToMilliseconds(input: &[]u8): u64 ! CacheableError;
export fn shorthandToTime(input: &[]u8, current_ms: i64): i64 ! CacheableError;
export fn getCascadingTtl(instance_ttl: u64?, store_ttl: u64?, explicit_ttl: u64?): u64?;
export fn capTtl(ttl_ms: u64?, max_ttl_ms: u64?): u64?;
export fn calculateTtlFromExpiration(cascade_ttl_ms: u64?, expires_ms: i64?, current_ms: i64): u64?;
export fn resolvePerStoreTtl(scalar_ttl: u64?, per_store: PerStoreTtl?): PerStoreTtl;
export fn hash(alloc: std.mem.Allocator, data: &[]u8, alg: HashAlgorithm): []u8 ! CacheableError;
export class CacheableStats {
    enabled: bool,
    hits: u64,
    misses: u64,
    gets: u64,
    sets: u64,
    deletes: u64,
    clears: u64,
    count: usize,
    ksize: usize,
    vsize: usize,
    fn init(enabled: bool): CacheableStats;
    fn incrementHits(_: auto);
    fn incrementMisses(_: auto);
    fn incrementGets(_: auto);
    fn incrementSets(_: auto);
    fn incrementDeletes(_: auto);
    fn incrementClears(_: auto);
    fn incrementKSize(_: auto, delta: usize);
    fn decrementKSize(_: auto, delta: usize);
    fn incrementVSize(_: auto, delta: usize);
    fn decrementVSize(_: auto, delta: usize);
    fn incrementCount(_: auto);
    fn decrementCount(_: auto);
    fn hitRate(): f64;
    fn reset(_: auto);
}

export class StoredItem {
    key: []u8,
    value: []u8,
    expires: i64?,
    created: i64,
    last_accessed: i64,
    fn isExpired(current_ms: i64): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MemoryStoreOptions {
    ttl: u64?,
    lru_size: usize,
    namespace: (&[]u8)?,
}

export class SetManyItem {
    key: &[]u8,
    value: &[]u8,
    ttl: u64?,
}

export class CacheableMemory {
    alloc: std.mem.Allocator,
    ttl: u64?,
    lru_size: usize,
    namespace: (&[]u8)?,
    items: std.ArrayListUnmanaged(StoredItem),
    access_tick: i64,
    fn init(alloc: std.mem.Allocator, opts: MemoryStoreOptions): CacheableMemory;
    fn deinit(_: auto);
    fn formatKey(alloc: std.mem.Allocator, key: &[]u8): []u8 ! CacheableError;
    fn findIndex(full_key: &[]u8): usize?;
    fn evictLruIfNeeded(_: auto, current_ms: i64);
    fn set(_: auto, key: &[]u8, value: &[]u8, ttl_ms: u64?, current_ms: i64): void ! CacheableError;
    fn setMany(_: auto, batch: &[]SetManyItem, current_ms: i64): void ! CacheableError;
    fn formatKeyBuf(buf: &mut [1024]u8, key: &[]u8): &[]u8;
    fn getRaw(_: auto, key: &[]u8, current_ms: i64): StoredItem?;
    fn get(_: auto, key: &[]u8, current_ms: i64): (&[]u8)?;
    fn getMany(_: auto, alloc: std.mem.Allocator, key_list: &[]&[]u8, current_ms: i64): [](&[]u8)? ! CacheableError;
    fn has(_: auto, key: &[]u8, current_ms: i64): bool;
    fn delete(_: auto, key: &[]u8): bool;
    fn deleteMany(_: auto, key_list: &[]&[]u8): bool;
    fn take(_: auto, alloc: std.mem.Allocator, key: &[]u8, current_ms: i64): ([]u8)?;
    fn checkExpiration(_: auto, current_ms: i64): usize;
    fn clear(_: auto);
    fn size(_: auto, current_ms: i64): usize;
    fn keys(_: auto, alloc: std.mem.Allocator, current_ms: i64): []&[]u8 ! CacheableError;
    fn hashKey(alloc: std.mem.Allocator, data: &[]u8, alg: HashAlgorithm): []u8 ! CacheableError;
}

export class TagBinding {
    tag: []u8,
    key: []u8,
}

export class CacheTags {
    alloc: std.mem.Allocator,
    enabled: bool,
    bindings: std.ArrayListUnmanaged(TagBinding),
    fn init(alloc: std.mem.Allocator, enabled: bool): CacheTags;
    fn deinit(_: auto);
    fn set(_: auto, key: &[]u8, tags: &[]&[]u8): void ! CacheableError;
    fn getKeysByTag(alloc: std.mem.Allocator, tag: &[]u8): []&[]u8 ! CacheableError;
    fn getTagsByKey(alloc: std.mem.Allocator, key: &[]u8): []&[]u8 ! CacheableError;
    fn hasTag(tag: &[]u8): bool;
    fn deleteKey(_: auto, key: &[]u8);
    fn popKeysForTag(_: auto, alloc: std.mem.Allocator, tag: &[]u8): [][]u8 ! CacheableError;
    fn clear(_: auto);
}

export class CacheSyncEvent {
    kind: CacheableSyncEvents,
    cache_id: []u8,
    key: []u8,
    value: ([]u8)?,
    ttl_ms: u64?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CacheableSync {
    alloc: std.mem.Allocator,
    namespace: (&[]u8)?,
    cache_id: &[]u8,
    events: std.ArrayListUnmanaged(CacheSyncEvent),
    fn init(alloc: std.mem.Allocator, namespace: (&[]u8)?, cache_id: &[]u8): CacheableSync;
    fn deinit(_: auto);
    fn getPrefixedEvent(alloc: std.mem.Allocator, event_name: &[]u8): []u8 ! CacheableError;
    fn publishSet(_: auto, key: &[]u8, value: &[]u8, ttl_ms: u64?): void ! CacheableError;
    fn publishDelete(_: auto, key: &[]u8): void ! CacheableError;
    fn applyRemoteEvent(store: &mut CacheableMemory, ev: CacheSyncEvent, current_ms: i64): bool ! CacheableError;
}

export class CacheableOptions {
    ttl: u64?,
    max_ttl: u64?,
    non_blocking: bool,
    stats: bool,
    namespace: (&[]u8)?,
    cache_id: &[]u8,
    tags: bool,
    enable_sync: bool,
    primary_ttl: u64?,
    primary_lru_size: usize,
    has_secondary: bool,
    secondary_ttl: u64?,
    secondary_lru_size: usize,
    on_hit: (&(&[]u8, &[]u8) => void)?,
    on_miss: (&(&[]u8) => void)?,
    on_error: (&(CacheableError) => void)?,
}

export class Cacheable {
    alloc: std.mem.Allocator,
    primary: CacheableMemory,
    secondary: CacheableMemory?,
    non_blocking: bool,
    ttl: u64?,
    max_ttl: u64?,
    stats: CacheableStats,
    namespace: (&[]u8)?,
    cache_id: &[]u8,
    tags: CacheTags,
    sync: CacheableSync?,
    on_hit: (&(&[]u8, &[]u8) => void)?,
    on_miss: (&(&[]u8) => void)?,
    on_error: (&(CacheableError) => void)?,
    fn init(alloc: std.mem.Allocator, opts: CacheableOptions): Cacheable;
    fn deinit(_: auto);
    fn setTtl(_: auto, ttl_ms: u64?);
    fn setMaxTtl(_: auto, max_ttl_ms: u64?);
    fn resolveStoreTtl(explicit_ttl: u64?, store_ttl: u64?): u64?;
    fn maxStoreTtl(primary_ttl: u64?, secondary_ttl: u64?): u64?;
    fn set(_: auto, key: &[]u8, value: &[]u8, ttl_ms: u64?, per_store: PerStoreTtl?, tag_list: &[]&[]u8, current_ms: i64): void ! CacheableError;
    fn setSimple(_: auto, key: &[]u8, value: &[]u8, ttl_ms: u64?, current_ms: i64): void ! CacheableError;
    fn setMany(_: auto, batch: &[]SetManyItem, current_ms: i64): void ! CacheableError;
    fn getRaw(_: auto, key: &[]u8, current_ms: i64): StoredItem?;
    fn get(_: auto, key: &[]u8, current_ms: i64): (&[]u8)?;
    fn getMany(_: auto, alloc: std.mem.Allocator, key_list: &[]&[]u8, current_ms: i64): [](&[]u8)? ! CacheableError;
    fn has(_: auto, key: &[]u8, current_ms: i64): bool;
    fn hasMany(_: auto, alloc: std.mem.Allocator, key_list: &[]&[]u8, current_ms: i64): []bool ! CacheableError;
    fn delete(_: auto, key: &[]u8): bool ! CacheableError;
    fn deleteMany(_: auto, key_list: &[]&[]u8): bool ! CacheableError;
    fn deleteByTag(_: auto, tag: &[]u8): usize ! CacheableError;
    fn take(_: auto, alloc: std.mem.Allocator, key: &[]u8, current_ms: i64): ([]u8)?;
    fn clear(_: auto);
    fn getOrSet(_: auto, key: &[]u8, loader: &(&[]u8) => &[]u8, ttl_ms: u64?, current_ms: i64): &[]u8 ! CacheableError;
}

