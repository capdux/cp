// Type definitions for CP

export class Duration {
    ns: i64,
    fn fromNanos(ns: i64): Duration;
    fn fromMicros(us: i64): Duration;
    fn fromMillis(ms: i64): Duration;
    fn fromSeconds(sec: i64): Duration;
    fn fromMinutes(min: i64): Duration;
    fn fromHours(hrs: i64): Duration;
    fn fromDays(days: i64): Duration;
    fn toNanos(): i64;
    fn toMicros(): i64;
    fn toMillis(): i64;
    fn toSeconds(): i64;
    fn add(other: Duration): Duration;
    fn sub(other: Duration): Duration;
    fn isZero(): bool;
    fn isNegative(): bool;
    fn abs(): Duration;
}

export fn nowRealtimeNs(): i64;
export fn nowMonotonicNs(): i64;
export error BuildError { MissingRequired, InvalidValue, CapacityOverflow, AllocationFailed, ZeroMaxSize, ZeroTtl, InvalidShardCount, InvalidConfig }

export class BuildErrorDetail {
    kind: BuildErrorKind,
    field: string,
    reason: string,
    fn missingRequired(field: string): BuildErrorDetail;
    fn invalidValue(field: string, reason: string): BuildErrorDetail;
    fn capacityOverflow(field: string): BuildErrorDetail;
    fn allocationFailed(field: string): BuildErrorDetail;
    fn isMissingRequired(): bool;
    fn isInvalidValue(): bool;
}

export enum BuildErrorKind {
    MissingRequired = 0,
    InvalidValue = 1,
    CapacityOverflow = 2,
    AllocationFailed = 3
}

export error SetMaxSizeError { ZeroSize, CapacityOverflow, AllocationFailed, Unsupported }

export error SetTtlError { ZeroTtl, NegativeTtl, Overflow, Unsupported }

export error CacheError { OutOfMemory, NotFound, Expired, InvalidKey, InvalidValue, InvalidCapacity, InvalidTtl, LockContended, CodecError, IoError, Unsupported }

export enum ExpirationPolicy {
    None = 0,
    TimeToLive = 1,
    TimeToIdle = 2,
    PerEntry = 3,
    SlidingTtl = 4
}

export enum RefreshPolicy {
    Never = 0,
    OnHit = 1,
    OnNearExpiry = 2,
    StaleWhileRevalidate = 3
}

export enum EvictionPolicy {
    Unbounded = 0,
    Lru = 1,
    Fifo = 2,
    EarliestExpiry = 3,
    ExpiredThenLru = 4
}

export enum EvictionReason {
    Capacity = 0,
    Expired = 1,
    Replaced = 2,
    ExplicitRemove = 3,
    Cleared = 4,
    RetainedOut = 5,
    Resized = 6
}

export enum SyncWriteMode {
    None = 0,
    ByKey = 1,
    Global = 2
}

export enum LookupStatus {
    Hit = 0,
    Miss = 1,
    Expired = 2
}

export class CacheCapabilities {
    has_capacity_bound: bool,
    has_ttl: bool,
    has_per_entry_expiry: bool,
    supports_refresh_on_hit: bool,
    is_sharded: bool,
    is_persistent: bool,
    is_distributed: bool,
    expiration_policy: ExpirationPolicy,
    eviction_policy: EvictionPolicy,
    fn unbounded(): CacheCapabilities;
    fn lru(): CacheCapabilities;
    fn ttl(): CacheCapabilities;
    fn lruTtl(): CacheCapabilities;
    fn expiring(): CacheCapabilities;
    fn expiringLru(): CacheCapabilities;
    fn disk(): CacheCapabilities;
    fn redis(): CacheCapabilities;
    fn withSharded(): CacheCapabilities;
}

export class CacheMetrics {
    hits: u64,
    misses: u64,
    evictions: u64,
    expirations: u64,
    inserts: u64,
    removals: u64,
    updates: u64,
    clears: u64,
    current_len: usize,
    capacity: usize,
    fn new(): CacheMetrics;
    fn withCounts(hits: u64, misses: u64): CacheMetrics;
    fn totalLookups(): u64;
    fn hitRatio(): f64;
    fn missRatio(): f64;
    fn hitPercent(): f64;
    fn fillRatio(): f64;
    fn recordHit(_: auto);
    fn recordMiss(_: auto);
    fn recordEviction(_: auto);
    fn recordEvictions(_: auto, count: u64);
    fn recordExpiration(_: auto);
    fn recordExpirations(_: auto, count: u64);
    fn recordInsert(_: auto);
    fn recordUpdate(_: auto);
    fn recordRemoval(_: auto);
    fn recordClear(_: auto);
    fn resetCounters(_: auto);
    fn merge(_: auto, other: CacheMetrics);
    fn deltaSince(earlier: CacheMetrics): CacheMetrics;
    fn equals(other: CacheMetrics): bool;
}

export class Return {
    value: T,
    was_cached: bool,
    fn new(value: T): Return<T>;
    fn cached(value: T): Return<T>;
    fn fresh(value: T): Return<T>;
    fn withFlag(value: T, was_cached: bool): Return<T>;
    fn isHit(): bool;
    fn isMiss(): bool;
    fn unwrap(): T;
    fn intoInner(): T;
}

export class CacheClock {
    is_virtual: bool,
    virtual_now_ns: i64,
    fn system(): CacheClock;
    fn virtualClock(start_ns: i64): CacheClock;
    fn nowNs(): i64;
    fn nowMs(): i64;
    fn nowSecs(): i64;
    fn advanceNs(_: auto, delta_ns: i64);
    fn advanceMs(_: auto, delta_ms: i64);
    fn advanceSecs(_: auto, delta_secs: i64);
    fn advanceDuration(_: auto, dur: Duration);
    fn setVirtualNs(_: auto, ns: i64);
}

export class CacheEntry {
    value: V,
    created_at_ns: i64,
    last_accessed_ns: i64,
    expires_at_ns: i64,
    ttl_ns: i64,
    access_count: u64,
    version: u64,
    weight: u32,
    fn new(value: V, now_ns: i64): CacheEntry<V>;
    fn withTtlNs(value: V, now_ns: i64, ttl_ns: i64): CacheEntry<V>;
    fn withExpiryNs(value: V, now_ns: i64, expires_at_ns: i64): CacheEntry<V>;
    fn hasExpiration(): bool;
    fn isExpiredAt(now_ns: i64): bool;
    fn remainingTtlNsAt(now_ns: i64): i64?;
    fn ageNsAt(now_ns: i64): i64;
    fn idleNsAt(now_ns: i64): i64;
    fn touch(_: auto, now_ns: i64, refresh_ttl: bool);
    fn setExpiryNs(_: auto, expires_at_ns: i64);
    fn extendTtlNs(_: auto, extra_ns: i64, now_ns: i64);
    fn replaceValue(_: auto, new_val: V, now_ns: i64): V;
}

export class CacheValue {
    value: V,
    meta: M,
    fn new(value: V, meta: M): CacheValue<V, M>;
    fn intoValue(): V;
    fn intoMeta(): M;
}

export class ExpiringItem {
    value: V,
    expires_at_ns: i64,
    fn new(value: V, expires_at_ns: i64): ExpiringItem<V>;
    fn neverExpires(value: V): ExpiringItem<V>;
    fn fromTtlNs(value: V, now_ns: i64, ttl_ns: i64): ExpiringItem<V>;
    fn isExpiredAt(now_ns: i64): bool;
    fn remainingTtlNsAt(now_ns: i64): i64?;
}

export class EvictionRecord {
    key_hash: u64,
    reason: EvictionReason,
    evicted_at_ns: i64,
    fn new(key_hash: u64, reason: EvictionReason, now_ns: i64): EvictionRecord;
}

export enum KeyHashAlgorithm {
    Wyhash = 0,
    Fnv1a = 1,
    Xxhash3 = 2
}

export class KeyHasher {
    algorithm: KeyHashAlgorithm,
    seed: u64,
    fn defaultHasher(): KeyHasher;
    fn withSeed(seed: u64): KeyHasher;
    fn fnv1a(): KeyHasher;
    fn xxhash3(seed: u64): KeyHasher;
    fn hashBytes(data: &[]u8): u64;
    fn hashU64(k: u64): u64;
    fn hashI64(k: i64): u64;
}

export fn bytesEq(a: &[]u8, b: &[]u8): bool;
export fn startsWithBytes(haystack: &[]u8, prefix: &[]u8): bool;
export fn findByteInBytes(haystack: &[]u8, needle: u8, start_pos: usize): usize?;
export fn keysEqual(a: &[]u8, b: &[]u8): bool;
export fn cloneKeyBytes(key: &[]u8): []u8 ! CacheError;
export fn freeKeyBytes(key: []u8);
export fn nextPowerOfTwo(n: usize, min_pow2: usize): usize;
export fn tableCapacityFor(expected_entries: usize): usize;
export trait CanExpire {
    fn isExpiredAt(now_ns: i64): bool;
    fn expiresAtNs(): i64;
}

export trait Expires {
    fn isExpiredAt(now_ns: i64): bool;
}

export trait CacheInspect {
    fn len(): usize;
    fn isEmpty(): bool;
    fn hits(): u64;
    fn misses(): u64;
    fn metrics(): CacheMetrics;
}

export trait CacheTtlControl {
    fn getLifespanNs(): i64;
    fn setLifespanNs(_: auto, lifespan_ns: i64): void ! SetTtlError;
    fn getRefresh(): bool;
    fn setRefresh(_: auto, refresh: bool): bool;
}

export trait CacheSizeControl {
    fn capacity(): usize;
    fn setMaxSize(_: auto, new_size: usize): usize ! SetMaxSizeError;
}

export class CacheVec {
    ptr: []T,
    len: usize,
    cap: usize,
    fn new(): CacheVec<T>;
    fn withCapacity(capacity: usize): CacheVec<T>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn asSlice(): &[]T;
    fn asMutSlice(_: auto): []T;
    fn reserve(_: auto, additional: usize): bool;
    fn push(_: auto, item: T): bool;
    fn pop(_: auto): T?;
    fn get(index: usize): T?;
    fn set(_: auto, index: usize, value: T): bool;
    fn swapRemove(_: auto, index: usize): T?;
    fn pushSlice(_: auto, items: &[]T): bool;
}

export class KeyValuePair {
    key: &[]u8,
    value: V,
    fn new(key: &[]u8, value: V): KeyValuePair<V>;
}

export class LookupResult {
    status: LookupStatus,
    value: V?,
    remaining_ttl_ns: i64?,
    fn hit(value: V, remaining_ttl_ns: i64?): LookupResult<V>;
    fn miss(): LookupResult<V>;
    fn expired(): LookupResult<V>;
    fn isHit(): bool;
    fn isMiss(): bool;
    fn isExpired(): bool;
}

export fn durationToNanos(dur: Duration): i64;
export fn secsToNanos(secs: u64): i64;
export fn millisToNanos(ms: u64): i64;
export fn nanosToMillis(ns: i64): i64;
export fn nanosToSecs(ns: i64): i64;
export class ListEntry {
    value: T?,
    next: usize,
    prev: usize,
    occupied: bool,
    fn sentinel(idx: usize): ListEntry<T>;
    fn vacant(): ListEntry<T>;
}

export class LRUList {
    entries: CacheVec<ListEntry<T>>,
    occupied_len: usize,
    fn new(): LRUList<T>;
    fn withCapacity(capacity: usize): LRUList<T>;
    fn tryWithCapacity(capacity: usize): LRUList<T> ! BuildError;
    fn deinit(_: auto);
    fn ensureInitialized(_: auto): bool;
    fn reserve(_: auto, additional: usize): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn slotCapacity(): usize;
    fn allocatedSlots(): usize;
    fn freeSlotCount(): usize;
    fn isValidSlot(index: usize): bool;
    fn unlink(_: auto, index: usize);
    fn linkAfter(_: auto, index: usize, prev_idx: usize);
    fn linkBefore(_: auto, index: usize, next_idx: usize);
    fn moveToFront(_: auto, index: usize);
    fn moveToBack(_: auto, index: usize);
    fn pushFront(_: auto, value: T): usize;
    fn pushBack(_: auto, value: T): usize;
    fn remove(_: auto, index: usize): T?;
    fn frontIndex(): usize?;
    fn backIndex(): usize?;
    fn back(): usize;
    fn front(): usize;
    fn peekFront(): T?;
    fn peekBack(): T?;
    fn popFront(_: auto): T?;
    fn popBack(_: auto): T?;
    fn get(index: usize): T?;
    fn set(_: auto, index: usize, value: T): T?;
    fn nextOccupied(index: usize): usize?;
    fn prevOccupied(index: usize): usize?;
    fn clear(_: auto);
    fn drainInto(_: auto, out: &mut CacheVec<T>);
    fn collectIndices(out: &mut CacheVec<usize>);
    fn collectIndicesReverse(out: &mut CacheVec<usize>);
    fn collectValues(out: &mut CacheVec<T>);
    fn indexIter(): LRUListIndexIterator;
    fn revIndexIter(): LRUListRevIndexIterator;
    fn validateInvariants(): bool;
}

export class LRUListIndexIterator {
    current: usize,
    remaining: usize,
    fn next(_: auto, list: &LRUList<T>): usize?;
    fn len(): usize;
    fn isDone(): bool;
}

export class LRUListRevIndexIterator {
    current: usize,
    remaining: usize,
    fn next(_: auto, list: &LRUList<T>): usize?;
    fn len(): usize;
    fn isDone(): bool;
}

export enum ClaimState {
    Unclaimed = 0,
    Claimed = 1,
    Completed = 2,
    Cancelled = 3,
    TimedOut = 4
}

export class ClaimStats {
    total_attempts: u64,
    acquired: u64,
    coalesced: u64,
    released: u64,
    expired_leases: u64,
    active_claims: usize,
    peak_claims: usize,
    fn new(): ClaimStats;
    fn coalesceRatio(): f64;
    fn reset(_: auto);
}

export class ClaimGuard {
    key: []u8,
    token_id: u64,
    acquired_at_ns: i64,
    lease_ns: i64,
    state: ClaimState,
    fn new(key: []u8, token_id: u64, acquired_at_ns: i64, lease_ns: i64): ClaimGuard;
    fn deinit(_: auto);
    fn keySlice(): &[]u8;
    fn isActive(): bool;
    fn isLeaseExpiredAt(now_ns: i64): bool;
    fn markCompleted(_: auto);
    fn markCancelled(_: auto);
}

export class ClaimRegistry {
    slots: []ClaimSlot,
    slot_cap: usize,
    active_len: usize,
    tombstone_len: usize,
    next_token_id: u64,
    default_lease_ns: i64,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: ClaimStats,
    fn new(): ClaimRegistry;
    fn withCapacity(capacity: usize): ClaimRegistry;
    fn withLeaseNs(lease_ns: i64): ClaimRegistry;
    fn withClock(clock: CacheClock): ClaimRegistry;
    fn deinit(_: auto);
    fn rehash(_: auto, new_cap: usize): bool;
    fn maybeGrow(_: auto): bool;
    fn findSlotIndex(key: &[]u8, hash: u64): usize?;
    fn isSlotLeaseExpired(idx: usize, now_ns: i64): bool;
    fn claim(_: auto, key: &[]u8): ClaimGuard?;
    fn tryClaim(_: auto, key: &[]u8): ClaimGuard?;
    fn claimWithLeaseNs(_: auto, key: &[]u8, lease_ns: i64): ClaimGuard?;
    fn isClaimed(key: &[]u8): bool;
    fn stateOf(key: &[]u8): ClaimState;
    fn release(_: auto, key: &[]u8): bool;
    fn releaseGuard(_: auto, guard: &mut ClaimGuard): bool;
    fn pruneExpiredLeases(_: auto): usize;
    fn len(): usize;
    fn claimCount(): usize;
    fn isEmpty(): bool;
    fn peakClaims(): usize;
    fn getStats(): ClaimStats;
}

export class ClaimTableU64 {
    slots: []ClaimSlotU64,
    slot_cap: usize,
    active_len: usize,
    tombstone_len: usize,
    next_token_id: u64,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: ClaimStats,
    fn new(): ClaimTableU64;
    fn withCapacity(capacity: usize): ClaimTableU64;
    fn deinit(_: auto);
    fn rehash(_: auto, new_cap: usize): bool;
    fn claim(_: auto, key: u64): u64?;
    fn isClaimed(key: u64): bool;
    fn release(_: auto, key: u64): bool;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class UnboundCache {
    slots: CacheVec<UnboundSlot<V>>,
    count: usize,
    tombstones: usize,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn new(): UnboundCache<V>;
    fn withCapacity(capacity: usize): UnboundCache<V>;
    fn withCapacityAndHasher(capacity: usize, hasher: KeyHasher): UnboundCache<V>;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn rehash(_: auto, new_cap: usize): bool;
    fn maybeGrow(_: auto): bool;
    fn findSlot(key: &[]u8, hash: u64): usize?;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn insert(_: auto, key: &[]u8, value: V): V?;
    fn setIfAbsent(_: auto, key: &[]u8, value: V): bool;
    fn replaceIfPresent(_: auto, key: &[]u8, value: V): V?;
    fn getOrSet(_: auto, key: &[]u8, fallback_val: V): Return<V>;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn take(_: auto, key: &[]u8): V?;
    fn clear(_: auto);
    fn flush(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn shrinkToFit(_: auto): bool;
    fn reserve(_: auto, additional: usize): bool;
    fn batchGet(_: auto, keys_in: &[]&[]u8, out: &mut CacheVec<V?>);
    fn batchRemove(_: auto, keys_in: &[]&[]u8): usize;
    fn collectKeys(out: &mut CacheVec<[]const u8>);
    fn collectValues(out: &mut CacheVec<V>);
    fn collectEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn iter(): UnboundCacheIter;
    fn len(): usize;
    fn isEmpty(): bool;
    fn bucketCapacity(): usize;
    fn tombstoneCount(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn metrics(): CacheMetrics;
    fn resetMetrics(_: auto);
}

export class UnboundCacheIter {
    index: usize,
    remaining: usize,
    fn next(_: auto, cache: &UnboundCache<V>): KeyValuePair<V>?;
    fn len(): usize;
}

export class UnboundCacheBuilder {
    initial_capacity: usize,
    hasher: KeyHasher,
    fn new(): UnboundCacheBuilder<V>;
    fn withInitialCapacity(_: auto, cap: usize): &mut UnboundCacheBuilder<V>;
    fn withHasher(_: auto, hasher: KeyHasher): &mut UnboundCacheBuilder<V>;
    fn withHashAlgorithm(_: auto, algo: KeyHashAlgorithm): &mut UnboundCacheBuilder<V>;
    fn build(): UnboundCache<V> ! BuildError;
}

export class UnboundCacheU64 {
    slots: CacheVec<UnboundSlotU64<V>>,
    count: usize,
    tombstones: usize,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn new(): UnboundCacheU64<V>;
    fn withCapacity(capacity: usize): UnboundCacheU64<V>;
    fn deinit(_: auto);
    fn rehash(_: auto, new_cap: usize): bool;
    fn findSlot(key: u64): usize?;
    fn get(_: auto, key: u64): V?;
    fn peek(key: u64): V?;
    fn containsKey(key: u64): bool;
    fn set(_: auto, key: u64, value: V): V?;
    fn getOrSetWith(_: auto, key: u64, producer: (u64) => V): V;
    fn remove(_: auto, key: u64): V?;
    fn clear(_: auto);
    fn flush(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn hits(): u64;
    fn misses(): u64;
    fn metrics(): CacheMetrics;
}

export class LruCache {
    list: LRUList<LruNode<V>>,
    index: CacheVec<LruIndexSlot>,
    tombstones: usize,
    max_size: usize,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn new(size: usize): LruCache<V>;
    fn withSize(size: usize): LruCache<V>;
    fn tryWithSize(size: usize): LruCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn maybeGrowIndex(_: auto): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn insertIndexEntry(_: auto, hash: u64, list_slot: usize): bool;
    fn removeIndexBySlot(_: auto, hash: u64, list_slot: usize);
    fn evictOldest(_: auto): V?;
    fn evict(_: auto): V?;
    fn evictN(_: auto, n: usize): usize;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn peekMru(): V?;
    fn peekLru(): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn insert(_: auto, key: &[]u8, value: V): V?;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn setSize(_: auto, new_size: usize): usize ! SetMaxSizeError;
    fn setMaxSize(_: auto, new_size: usize): usize ! SetMaxSizeError;
    fn resize(_: auto, new_size: usize): usize;
    fn clear(_: auto);
    fn flush(_: auto);
    fn clearWithOnEvict(_: auto, on_evict: (&[]u8, V) => void): usize;
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn collectMruKeys(out: &mut CacheVec<[]const u8>);
    fn collectLruKeys(out: &mut CacheVec<[]const u8>);
    fn collectEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn capacity(): usize;
    fn maxSize(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
    fn metrics(): CacheMetrics;
    fn resetMetrics(_: auto);
}

export class LruCacheBuilder {
    max_size: usize?,
    hasher: KeyHasher,
    fn new(): LruCacheBuilder<V>;
    fn withMaxSize(_: auto, size: usize): &mut LruCacheBuilder<V>;
    fn withSize(_: auto, size: usize): &mut LruCacheBuilder<V>;
    fn withHasher(_: auto, hasher: KeyHasher): &mut LruCacheBuilder<V>;
    fn build(): LruCache<V> ! BuildError;
}

export class LruCacheU64 {
    list: LRUList<LruNodeU64<V>>,
    index: CacheVec<LruIndexSlot>,
    tombstones: usize,
    max_size: usize,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn withSize(size: usize): LruCacheU64<V>;
    fn deinit(_: auto);
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: u64, hash: u64): usize?;
    fn evictOldest(_: auto): V?;
    fn get(_: auto, key: u64): V?;
    fn peek(key: u64): V?;
    fn set(_: auto, key: u64, value: V): V?;
    fn remove(_: auto, key: u64): V?;
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
}

export class TtlCache {
    slots: CacheVec<TtlSlot<V>>,
    count: usize,
    tombstones: usize,
    lifespan_ns: i64,
    refresh: bool,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withLifespan(lifespan_secs: u64): TtlCache<V>;
    fn withLifespanDuration(dur: Duration): TtlCache<V>;
    fn withLifespanNs(lifespan_ns: i64): TtlCache<V>;
    fn withLifespanAndRefresh(lifespan_secs: u64, refresh: bool): TtlCache<V>;
    fn withLifespanAndCapacity(lifespan_ns: i64, capacity: usize): TtlCache<V>;
    fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlCache<V>;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn rehash(_: auto, new_cap: usize): bool;
    fn maybeGrow(_: auto): bool;
    fn findSlot(key: &[]u8, hash: u64): usize?;
    fn evictSlotExpired(_: auto, idx: usize);
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn setWithLifespan(_: auto, key: &[]u8, value: V, lifespan_secs: u64): V?;
    fn setWithLifespanNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn touch(_: auto, key: &[]u8): bool;
    fn extendTtlNs(_: auto, key: &[]u8, extra_ns: i64): bool;
    fn getRemainingTtlNs(key: &[]u8): i64?;
    fn getRemainingTtl(key: &[]u8): Duration?;
    fn pruneExpired(_: auto): usize;
    fn pruneUpTo(_: auto, limit: usize): usize;
    fn setLifespanNs(_: auto, new_lifespan_ns: i64): i64 ! SetTtlError;
    fn setLifespan(_: auto, lifespan_secs: u64): i64 ! SetTtlError;
    fn setTtl(_: auto, dur: Duration): i64 ! SetTtlError;
    fn getLifespanNs(): i64;
    fn setRefresh(_: auto, refresh: bool): bool;
    fn getRefresh(): bool;
    fn clear(_: auto);
    fn flush(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn collectLiveEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn len(): usize;
    fn liveLen(): usize;
    fn expiredLen(): usize;
    fn isEmpty(): bool;
    fn hits(): u64;
    fn misses(): u64;
    fn expirations(): u64;
    fn metrics(): CacheMetrics;
    fn resetMetrics(_: auto);
}

export class TtlCacheBuilder {
    lifespan_ns: i64?,
    refresh: bool,
    initial_capacity: usize,
    hasher: KeyHasher,
    clock: CacheClock,
    fn new(): TtlCacheBuilder<V>;
    fn withLifespanSecs(_: auto, secs: u64): &mut TtlCacheBuilder<V>;
    fn withLifespanNs(_: auto, ns: i64): &mut TtlCacheBuilder<V>;
    fn withTtl(_: auto, dur: Duration): &mut TtlCacheBuilder<V>;
    fn withRefresh(_: auto, refresh: bool): &mut TtlCacheBuilder<V>;
    fn withInitialCapacity(_: auto, cap: usize): &mut TtlCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut TtlCacheBuilder<V>;
    fn build(): TtlCache<V> ! BuildError;
}

export class LruTtlCache {
    list: LRUList<LruTtlNode<V>>,
    index: CacheVec<LruTtlIndexSlot>,
    tombstones: usize,
    max_size: usize,
    lifespan_ns: i64,
    refresh: bool,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withSizeAndLifespan(size: usize, lifespan_secs: u64): LruTtlCache<V>;
    fn withSizeAndLifespanNs(size: usize, lifespan_ns: i64): LruTtlCache<V>;
    fn withVirtualClock(size: usize, lifespan_ns: i64, start_ns: i64): LruTtlCache<V>;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn maybeGrowIndex(_: auto): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn insertIndexEntry(_: auto, hash: u64, list_slot: usize): bool;
    fn removeIndexBySlot(_: auto, hash: u64, list_slot: usize);
    fn evictBackSlot(_: auto, now_ns: i64): V?;
    fn evictOldest(_: auto): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn setWithLifespan(_: auto, key: &[]u8, value: V, lifespan_secs: u64): V?;
    fn setWithLifespanNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn touch(_: auto, key: &[]u8): bool;
    fn getRemainingTtlNs(key: &[]u8): i64?;
    fn pruneExpired(_: auto): usize;
    fn pruneExpiredLimit(_: auto, limit: usize): usize;
    fn setSize(_: auto, new_size: usize): usize ! SetMaxSizeError;
    fn setLifespanNs(_: auto, new_lifespan_ns: i64): i64 ! SetTtlError;
    fn setLifespan(_: auto, lifespan_secs: u64): i64 ! SetTtlError;
    fn setRefresh(_: auto, refresh: bool): bool;
    fn getRefresh(): bool;
    fn getLifespanNs(): i64;
    fn clear(_: auto);
    fn flush(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn collectLiveEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn len(): usize;
    fn liveLen(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
    fn expirations(): u64;
    fn metrics(): CacheMetrics;
    fn resetMetrics(_: auto);
}

export class LruTtlCacheBuilder {
    max_size: usize?,
    lifespan_ns: i64?,
    refresh: bool,
    hasher: KeyHasher,
    clock: CacheClock,
    fn new(): LruTtlCacheBuilder<V>;
    fn withMaxSize(_: auto, size: usize): &mut LruTtlCacheBuilder<V>;
    fn withLifespanSecs(_: auto, secs: u64): &mut LruTtlCacheBuilder<V>;
    fn withLifespanNs(_: auto, ns: i64): &mut LruTtlCacheBuilder<V>;
    fn withTtl(_: auto, dur: Duration): &mut LruTtlCacheBuilder<V>;
    fn withRefresh(_: auto, refresh: bool): &mut LruTtlCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut LruTtlCacheBuilder<V>;
    fn build(): LruTtlCache<V> ! BuildError;
}

export class ExpiringCache {
    slots: CacheVec<ExpSlot<V>>,
    count: usize,
    tombstones: usize,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn new(): ExpiringCache<V>;
    fn withCapacity(capacity: usize): ExpiringCache<V>;
    fn withVirtualClock(start_ns: i64): ExpiringCache<V>;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn rehash(_: auto, new_cap: usize): bool;
    fn maybeGrow(_: auto): bool;
    fn findSlot(key: &[]u8, hash: u64): usize?;
    fn evictExpiredSlot(_: auto, idx: usize);
    fn setWithExpiry(_: auto, key: &[]u8, value: V, expires_at_ns: i64): V?;
    fn setWithTtlNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn setWithDuration(_: auto, key: &[]u8, value: V, dur: Duration): V?;
    fn setExpiringItem(_: auto, key: &[]u8, item: ExpiringItem<V>): V?;
    fn setNeverExpires(_: auto, key: &[]u8, value: V): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn ttl(key: &[]u8): i64?;
    fn expiresAt(key: &[]u8): i64?;
    fn updateExpiry(_: auto, key: &[]u8, new_expires_at_ns: i64): bool;
    fn remove(_: auto, key: &[]u8): V?;
    fn pruneExpired(_: auto): usize;
    fn clear(_: auto);
    fn flush(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn collectLiveEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn len(): usize;
    fn liveLen(): usize;
    fn isEmpty(): bool;
    fn hits(): u64;
    fn misses(): u64;
    fn expirations(): u64;
    fn metrics(): CacheMetrics;
    fn resetMetrics(_: auto);
}

export class ExpiringCacheBuilder {
    initial_capacity: usize,
    hasher: KeyHasher,
    clock: CacheClock,
    fn new(): ExpiringCacheBuilder<V>;
    fn withInitialCapacity(_: auto, cap: usize): &mut ExpiringCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut ExpiringCacheBuilder<V>;
    fn build(): ExpiringCache<V> ! BuildError;
}

export class ExpiringLruCache {
    list: LRUList<ExpLruNode<V>>,
    index: CacheVec<ExpLruIndexSlot>,
    tombstones: usize,
    max_size: usize,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withSize(size: usize): ExpiringLruCache<V>;
    fn withVirtualClock(size: usize, start_ns: i64): ExpiringLruCache<V>;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn maybeGrowIndex(_: auto): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn insertIndexEntry(_: auto, hash: u64, list_slot: usize): bool;
    fn removeIndexBySlot(_: auto, hash: u64, list_slot: usize);
    fn evictBackSlot(_: auto, now_ns: i64): V?;
    fn evictOldest(_: auto): V?;
    fn setWithExpiry(_: auto, key: &[]u8, value: V, expires_at_ns: i64): V?;
    fn setWithTtlNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn setWithDuration(_: auto, key: &[]u8, value: V, dur: Duration): V?;
    fn setExpiringItem(_: auto, key: &[]u8, item: ExpiringItem<V>): V?;
    fn setNeverExpires(_: auto, key: &[]u8, value: V): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn ttl(key: &[]u8): i64?;
    fn expiresAt(key: &[]u8): i64?;
    fn remove(_: auto, key: &[]u8): V?;
    fn pruneExpired(_: auto): usize;
    fn pruneExpiredLimit(_: auto, limit: usize): usize;
    fn setSize(_: auto, new_size: usize): usize ! SetMaxSizeError;
    fn clear(_: auto);
    fn flush(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn len(): usize;
    fn liveLen(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
    fn expirations(): u64;
    fn metrics(): CacheMetrics;
    fn resetMetrics(_: auto);
}

export class ExpiringLruCacheBuilder {
    max_size: usize?,
    hasher: KeyHasher,
    clock: CacheClock,
    fn new(): ExpiringLruCacheBuilder<V>;
    fn withMaxSize(_: auto, size: usize): &mut ExpiringLruCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut ExpiringLruCacheBuilder<V>;
    fn build(): ExpiringLruCache<V> ! BuildError;
}

export class TtlHeapEntry {
    expires_at_ns: i64,
    slot_id: usize,
    generation: u64,
    fn new(expires_at_ns: i64, slot_id: usize, generation: u64): TtlHeapEntry;
}

export class TtlMinHeap {
    items: CacheVec<TtlHeapEntry>,
    fn new(): TtlMinHeap;
    fn withCapacity(cap: usize): TtlMinHeap;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn peekMin(): TtlHeapEntry?;
    fn push(_: auto, entry: TtlHeapEntry): bool;
    fn popMin(_: auto): TtlHeapEntry?;
    fn siftUp(_: auto, start_idx: usize);
    fn siftDown(_: auto, start_idx: usize);
}

export class TtlSortedCache {
    arena: CacheVec<SortedEntry<V>>,
    free_ids: CacheVec<usize>,
    index: CacheVec<SortedIndexSlot>,
    heap: TtlMinHeap,
    count: usize,
    tombstones: usize,
    lifespan_ns: i64,
    max_size: usize,
    refresh: bool,
    next_gen: u64,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withLifespan(lifespan_secs: u64): TtlSortedCache<V>;
    fn withLifespanNs(lifespan_ns: i64): TtlSortedCache<V>;
    fn withConfig(lifespan_ns: i64, max_size: usize, initial_cap: usize): TtlSortedCache<V>;
    fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlSortedCache<V>;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn allocArenaSlot(_: auto): usize;
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn maybeGrowIndex(_: auto): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn removeIndexByArenaId(_: auto, hash: u64, arena_id: usize);
    fn insertIndexEntry(_: auto, hash: u64, arena_id: usize): bool;
    fn releaseArenaSlot(_: auto, aid: usize);
    fn discardStaleHeapTop(_: auto);
    fn compactHeapIfNeeded(_: auto);
    fn nextExpirationNs(_: auto): i64?;
    fn popEarliestExpired(_: auto): V?;
    fn evictEarliest(_: auto): V?;
    fn pruneExpired(_: auto): usize;
    fn pruneExpiredBudget(_: auto, budget: usize): usize;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn setWithLifespan(_: auto, key: &[]u8, value: V, lifespan_secs: u64): V?;
    fn setWithLifespanNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn remove(_: auto, key: &[]u8): V?;
    fn setLifespanNs(_: auto, new_lifespan_ns: i64): i64 ! SetTtlError;
    fn setRefresh(_: auto, refresh: bool): bool;
    fn setMaxSize(_: auto, new_size: usize): usize ! SetMaxSizeError;
    fn clear(_: auto);
    fn flush(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn expirations(): u64;
    fn evictions(): u64;
    fn metrics(): CacheMetrics;
}

export class TtlSortedCacheBuilder {
    lifespan_ns: i64?,
    max_size: usize,
    refresh: bool,
    initial_capacity: usize,
    hasher: KeyHasher,
    clock: CacheClock,
    fn new(): TtlSortedCacheBuilder<V>;
    fn withLifespanSecs(_: auto, secs: u64): &mut TtlSortedCacheBuilder<V>;
    fn withLifespanNs(_: auto, ns: i64): &mut TtlSortedCacheBuilder<V>;
    fn withTtl(_: auto, dur: Duration): &mut TtlSortedCacheBuilder<V>;
    fn withMaxSize(_: auto, size: usize): &mut TtlSortedCacheBuilder<V>;
    fn withRefresh(_: auto, refresh: bool): &mut TtlSortedCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut TtlSortedCacheBuilder<V>;
    fn build(): TtlSortedCache<V> ! BuildError;
}

export fn validateShardCount(shards: usize): usize ! BuildError;
export fn nextPowerOfTwoShards(shards: usize): usize;
export fn isPowerOfTwoShards(n: usize): bool;
export fn distributeShardCapacity(total_size: usize, shard_count: usize, shard_idx: usize, enforce_min_one: bool): usize;
export fn totalDistributedCapacity(total_size: usize, shard_count: usize, enforce_min_one: bool): usize;
export enum ShardRoutingMode {
    BitmaskOrMod = 0,
    FastRange = 1,
    UpperMix = 2
}

export class DefaultShardHasher {
    algorithm: KeyHashAlgorithm,
    seed: u64,
    routing: ShardRoutingMode,
    fn new(): DefaultShardHasher;
    fn withSeed(seed: u64): DefaultShardHasher;
    fn fnv1a(): DefaultShardHasher;
    fn xxhash3(seed: u64): DefaultShardHasher;
    fn hashBytes(key: &[]u8): u64;
    fn hashU64(key: u64): u64;
    fn indexForHash(hash: u64, shard_count: usize): usize;
    fn shardIndex(key: &[]u8, shard_count: usize): usize;
    fn shardIndexU64(key: u64, shard_count: usize): usize;
    fn innerHasherForShard(shard_idx: usize): KeyHasher;
}

export class ShardedCacheConfig {
    shard_count: usize,
    total_max_size: usize,
    initial_capacity_per_shard: usize,
    lifespan_ns: i64,
    refresh_on_hit: bool,
    round_shards_to_pow2: bool,
    shard_hasher: DefaultShardHasher,
    clock: CacheClock,
    fn defaultConfig(): ShardedCacheConfig;
    fn withShards(shards: usize): ShardedCacheConfig;
    fn withMaxSize(_: auto, total_size: usize): &mut ShardedCacheConfig;
    fn withLifespanNs(_: auto, ttl_ns: i64): &mut ShardedCacheConfig;
    fn withRefresh(_: auto, refresh: bool): &mut ShardedCacheConfig;
    fn withPow2Rounding(_: auto, enable: bool): &mut ShardedCacheConfig;
    fn withHasher(_: auto, hasher: DefaultShardHasher): &mut ShardedCacheConfig;
    fn withClock(_: auto, clock: CacheClock): &mut ShardedCacheConfig;
    fn resolvedShardCount(): usize ! BuildError;
}

export class ShardMetrics {
    shard_id: usize,
    metrics: CacheMetrics,
    fn new(shard_id: usize, metrics: CacheMetrics): ShardMetrics;
}

export class AggregatedShardedStats {
    shard_count: usize,
    total: CacheMetrics,
    min_shard_len: usize,
    max_shard_len: usize,
    empty_shards: usize,
    busiest_shard_id: usize,
    fn new(shard_count: usize): AggregatedShardedStats;
    fn addShard(_: auto, shard_id: usize, m: CacheMetrics, is_first: bool);
    fn meanShardLen(): f64;
    fn loadSkew(): f64;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn totalEvictions(): u64;
    fn totalExpirations(): u64;
    fn totalLen(): usize;
    fn totalCapacity(): usize;
}

export class PartitionedKey {
    batch_index: usize,
    shard_index: usize,
    key: &[]u8,
}

export fn partitionKeys(keys_in: &[]&[]u8, hasher: DefaultShardHasher, shard_count: usize, out: &mut CacheVec<PartitionedKey>);
export fn histogramKeyDistribution(keys_in: &[]&[]u8, hasher: DefaultShardHasher, shard_count: usize, counts_out: &mut CacheVec<usize>);
export fn shardIndex(key: &[]u8, shard_count: usize): usize;
export class ShardLock {
    locked: bool,
    acquisitions: u64,
    contentions: u64,
    fn init(): ShardLock;
    fn tryLock(_: auto): bool;
    fn unlock(_: auto);
    fn isLocked(): bool;
}

export class ShardedUnboundCache {
    shards: CacheVec<UnboundCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn new(): ShardedUnboundCache<V>;
    fn withShards(shard_count: usize): ShardedUnboundCache<V>;
    fn withShardsAndCapacity(shard_count: usize, cap_per_shard: usize): ShardedUnboundCache<V>;
    fn fromConfig(cfg: ShardedCacheConfig): ShardedUnboundCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn insert(_: auto, key: &[]u8, value: V): V?;
    fn setIfAbsent(_: auto, key: &[]u8, value: V): bool;
    fn replaceIfPresent(_: auto, key: &[]u8, value: V): V?;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn batchGet(_: auto, keys_in: &[]&[]u8, out: &mut CacheVec<V?>);
    fn batchRemove(_: auto, keys_in: &[]&[]u8): usize;
    fn flushAll(_: auto);
    fn clear(_: auto);
    fn clearShard(_: auto, shard_id: usize): bool;
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn shrinkAllToFit(_: auto);
    fn collectKeys(out: &mut CacheVec<[]const u8>);
    fn collectEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn shardLen(shard_id: usize): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn shardMetrics(shard_id: usize): ShardMetrics?;
    fn aggregatedStats(): AggregatedShardedStats;
    fn resetMetrics(_: auto);
}

export class ShardedUnboundCacheBuilder {
    config: ShardedCacheConfig,
    fn new(): ShardedUnboundCacheBuilder<V>;
    fn withShards(_: auto, shards: usize): &mut ShardedUnboundCacheBuilder<V>;
    fn withInitialCapacityPerShard(_: auto, cap: usize): &mut ShardedUnboundCacheBuilder<V>;
    fn withHasher(_: auto, hasher: DefaultShardHasher): &mut ShardedUnboundCacheBuilder<V>;
    fn build(): ShardedUnboundCache<V> ! BuildError;
}

export class ShardedUnboundCacheU64 {
    shards: CacheVec<UnboundCacheU64<V>>,
    hasher: DefaultShardHasher,
    fn withShards(shard_count: usize): ShardedUnboundCacheU64<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: u64): usize;
    fn get(_: auto, key: u64): V?;
    fn set(_: auto, key: u64, value: V): V?;
    fn remove(_: auto, key: u64): V?;
    fn flushAll(_: auto);
    fn len(): usize;
    fn totalHits(): u64;
    fn totalMisses(): u64;
}

export class ShardedLruCache {
    shards: CacheVec<LruCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withSize(total_size: usize): ShardedLruCache<V>;
    fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedLruCache<V>;
    fn fromConfig(cfg: ShardedCacheConfig): ShardedLruCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn insert(_: auto, key: &[]u8, value: V): V?;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn setMaxSize(_: auto, new_total_size: usize): usize ! SetMaxSizeError;
    fn resize(_: auto, new_total_size: usize): usize;
    fn flushAll(_: auto);
    fn clear(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn batchGet(_: auto, keys_in: &[]&[]u8, out: &mut CacheVec<V?>);
    fn batchRemove(_: auto, keys_in: &[]&[]u8): usize;
    fn collectEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn shardLen(shard_id: usize): usize;
    fn shardCapacity(shard_id: usize): usize;
    fn len(): usize;
    fn totalCapacity(): usize;
    fn isEmpty(): bool;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn totalEvictions(): u64;
    fn shardMetrics(shard_id: usize): ShardMetrics?;
    fn aggregatedStats(): AggregatedShardedStats;
    fn resetMetrics(_: auto);
}

export class ShardedLruCacheBuilder {
    config: ShardedCacheConfig,
    fn new(): ShardedLruCacheBuilder<V>;
    fn withShards(_: auto, shards: usize): &mut ShardedLruCacheBuilder<V>;
    fn withMaxSize(_: auto, total_size: usize): &mut ShardedLruCacheBuilder<V>;
    fn withHasher(_: auto, hasher: DefaultShardHasher): &mut ShardedLruCacheBuilder<V>;
    fn build(): ShardedLruCache<V> ! BuildError;
}

export class ShardedLruCacheU64 {
    shards: CacheVec<LruCacheU64<V>>,
    hasher: DefaultShardHasher,
    fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedLruCacheU64<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: u64): usize;
    fn get(_: auto, key: u64): V?;
    fn set(_: auto, key: u64, value: V): V?;
    fn remove(_: auto, key: u64): V?;
    fn len(): usize;
    fn totalEvictions(): u64;
}

export class ShardedTtlCache {
    shards: CacheVec<TtlCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withLifespan(lifespan_secs: u64): ShardedTtlCache<V>;
    fn withShardsAndLifespanNs(shard_count: usize, lifespan_ns: i64): ShardedTtlCache<V>;
    fn withVirtualClock(shard_count: usize, lifespan_ns: i64, start_ns: i64): ShardedTtlCache<V>;
    fn fromConfig(cfg: ShardedCacheConfig): ShardedTtlCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn advanceVirtualClockNs(_: auto, delta_ns: i64);
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn setWithLifespan(_: auto, key: &[]u8, value: V, lifespan_secs: u64): V?;
    fn setWithLifespanNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn touch(_: auto, key: &[]u8): bool;
    fn extendTtlNs(_: auto, key: &[]u8, extra_ns: i64): bool;
    fn getRemainingTtlNs(key: &[]u8): i64?;
    fn setLifespanNs(_: auto, new_lifespan_ns: i64): void ! SetTtlError;
    fn setLifespan(_: auto, lifespan_secs: u64): void ! SetTtlError;
    fn setRefresh(_: auto, refresh: bool);
    fn pruneAll(_: auto): usize;
    fn pruneShard(_: auto, shard_id: usize): usize;
    fn flushAll(_: auto);
    fn clear(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn collectLiveEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn len(): usize;
    fn liveLen(): usize;
    fn isEmpty(): bool;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn totalExpirations(): u64;
    fn shardMetrics(shard_id: usize): ShardMetrics?;
    fn aggregatedStats(): AggregatedShardedStats;
    fn resetMetrics(_: auto);
}

export class ShardedTtlCacheBuilder {
    config: ShardedCacheConfig,
    fn new(): ShardedTtlCacheBuilder<V>;
    fn withShards(_: auto, shards: usize): &mut ShardedTtlCacheBuilder<V>;
    fn withLifespanSecs(_: auto, secs: u64): &mut ShardedTtlCacheBuilder<V>;
    fn withLifespanNs(_: auto, ns: i64): &mut ShardedTtlCacheBuilder<V>;
    fn withTtl(_: auto, dur: Duration): &mut ShardedTtlCacheBuilder<V>;
    fn withRefresh(_: auto, refresh: bool): &mut ShardedTtlCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut ShardedTtlCacheBuilder<V>;
    fn build(): ShardedTtlCache<V> ! BuildError;
}

export class ShardedLruTtlCache {
    shards: CacheVec<LruTtlCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withSizeAndLifespan(total_size: usize, lifespan_secs: u64): ShardedLruTtlCache<V>;
    fn withShardsSizeAndLifespanNs(shard_count: usize, total_size: usize, lifespan_ns: i64): ShardedLruTtlCache<V>;
    fn withVirtualClock(shard_count: usize, total_size: usize, lifespan_ns: i64, start_ns: i64): ShardedLruTtlCache<V>;
    fn fromConfig(cfg: ShardedCacheConfig): ShardedLruTtlCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn advanceVirtualClockNs(_: auto, delta_ns: i64);
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn setWithLifespan(_: auto, key: &[]u8, value: V, lifespan_secs: u64): V?;
    fn setWithLifespanNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): V;
    fn getOrSetWithReturn(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): V?;
    fn touch(_: auto, key: &[]u8): bool;
    fn getRemainingTtlNs(key: &[]u8): i64?;
    fn setMaxSize(_: auto, new_total_size: usize): usize ! SetMaxSizeError;
    fn setLifespanNs(_: auto, new_lifespan_ns: i64): void ! SetTtlError;
    fn setRefresh(_: auto, refresh: bool);
    fn pruneAll(_: auto): usize;
    fn flushAll(_: auto);
    fn clear(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn collectLiveEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn len(): usize;
    fn liveLen(): usize;
    fn totalCapacity(): usize;
    fn isEmpty(): bool;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn totalEvictions(): u64;
    fn totalExpirations(): u64;
    fn shardMetrics(shard_id: usize): ShardMetrics?;
    fn aggregatedStats(): AggregatedShardedStats;
    fn resetMetrics(_: auto);
}

export class ShardedLruTtlCacheBuilder {
    config: ShardedCacheConfig,
    fn new(): ShardedLruTtlCacheBuilder<V>;
    fn withShards(_: auto, shards: usize): &mut ShardedLruTtlCacheBuilder<V>;
    fn withMaxSize(_: auto, total_size: usize): &mut ShardedLruTtlCacheBuilder<V>;
    fn withLifespanSecs(_: auto, secs: u64): &mut ShardedLruTtlCacheBuilder<V>;
    fn withLifespanNs(_: auto, ns: i64): &mut ShardedLruTtlCacheBuilder<V>;
    fn withTtl(_: auto, dur: Duration): &mut ShardedLruTtlCacheBuilder<V>;
    fn withRefresh(_: auto, refresh: bool): &mut ShardedLruTtlCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut ShardedLruTtlCacheBuilder<V>;
    fn build(): ShardedLruTtlCache<V> ! BuildError;
}

export class ShardedExpiringCache {
    shards: CacheVec<ExpiringCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn new(): ShardedExpiringCache<V>;
    fn withShards(shard_count: usize): ShardedExpiringCache<V>;
    fn withVirtualClock(shard_count: usize, start_ns: i64): ShardedExpiringCache<V>;
    fn fromConfig(cfg: ShardedCacheConfig): ShardedExpiringCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn advanceVirtualClockNs(_: auto, delta_ns: i64);
    fn setWithExpiry(_: auto, key: &[]u8, value: V, expires_at_ns: i64): V?;
    fn setWithTtlNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn setWithDuration(_: auto, key: &[]u8, value: V, dur: Duration): V?;
    fn setExpiringItem(_: auto, key: &[]u8, item: ExpiringItem<V>): V?;
    fn setNeverExpires(_: auto, key: &[]u8, value: V): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn ttl(key: &[]u8): i64?;
    fn expiresAt(key: &[]u8): i64?;
    fn updateExpiry(_: auto, key: &[]u8, new_expires_at_ns: i64): bool;
    fn remove(_: auto, key: &[]u8): V?;
    fn pruneAll(_: auto): usize;
    fn flushAll(_: auto);
    fn clear(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn collectLiveEntries(out: &mut CacheVec<KeyValuePair<V>>);
    fn len(): usize;
    fn liveLen(): usize;
    fn isEmpty(): bool;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn totalExpirations(): u64;
    fn shardMetrics(shard_id: usize): ShardMetrics?;
    fn aggregatedStats(): AggregatedShardedStats;
    fn resetMetrics(_: auto);
}

export class ShardedExpiringCacheBuilder {
    config: ShardedCacheConfig,
    fn new(): ShardedExpiringCacheBuilder<V>;
    fn withShards(_: auto, shards: usize): &mut ShardedExpiringCacheBuilder<V>;
    fn withInitialCapacityPerShard(_: auto, cap: usize): &mut ShardedExpiringCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut ShardedExpiringCacheBuilder<V>;
    fn build(): ShardedExpiringCache<V> ! BuildError;
}

export class ShardedExpiringLruCache {
    shards: CacheVec<ExpiringLruCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withSize(total_size: usize): ShardedExpiringLruCache<V>;
    fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedExpiringLruCache<V>;
    fn withVirtualClock(shard_count: usize, total_size: usize, start_ns: i64): ShardedExpiringLruCache<V>;
    fn fromConfig(cfg: ShardedCacheConfig): ShardedExpiringLruCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn advanceVirtualClockNs(_: auto, delta_ns: i64);
    fn setWithExpiry(_: auto, key: &[]u8, value: V, expires_at_ns: i64): V?;
    fn setWithTtlNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn setWithDuration(_: auto, key: &[]u8, value: V, dur: Duration): V?;
    fn setExpiringItem(_: auto, key: &[]u8, item: ExpiringItem<V>): V?;
    fn setNeverExpires(_: auto, key: &[]u8, value: V): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn ttl(key: &[]u8): i64?;
    fn expiresAt(key: &[]u8): i64?;
    fn remove(_: auto, key: &[]u8): V?;
    fn setMaxSize(_: auto, new_total_size: usize): usize ! SetMaxSizeError;
    fn pruneAll(_: auto): usize;
    fn flushAll(_: auto);
    fn clear(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn len(): usize;
    fn liveLen(): usize;
    fn totalCapacity(): usize;
    fn isEmpty(): bool;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn totalEvictions(): u64;
    fn totalExpirations(): u64;
    fn shardMetrics(shard_id: usize): ShardMetrics?;
    fn aggregatedStats(): AggregatedShardedStats;
    fn resetMetrics(_: auto);
}

export class ShardedExpiringLruCacheBuilder {
    config: ShardedCacheConfig,
    fn new(): ShardedExpiringLruCacheBuilder<V>;
    fn withShards(_: auto, shards: usize): &mut ShardedExpiringLruCacheBuilder<V>;
    fn withMaxSize(_: auto, total_size: usize): &mut ShardedExpiringLruCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut ShardedExpiringLruCacheBuilder<V>;
    fn build(): ShardedExpiringLruCache<V> ! BuildError;
}

export enum CompressionKind {
    None = 0,
    Zlib = 1,
    Rle = 2,
    Zstd = 3
}

export class Compression {
    kind: CompressionKind,
    level: i32,
    fn none(): Compression;
    fn zlib(level: i32): Compression;
    fn rle(): Compression;
    fn zstd(level: i32): Compression;
    fn isEnabled(): bool;
}

export error CompressionError { OutOfMemory, InvalidHeader, UnsupportedCodec, ChecksumMismatch, DecompressionLimitExceeded, CorruptPayload, UnexpectedEof }

export fn shouldPreserveOnDecodeError(err_kind: CompressionError): bool;
export class CompressedFrameHeader {
    codec: CompressionKind,
    flags: u8,
    uncompressed_len: u32,
    checksum_crc32: u32,
    fn new(codec: CompressionKind, uncompressed_len: u32, checksum_crc32: u32): CompressedFrameHeader;
    fn encodeInto(buf: []u8);
    fn hasMagic(data: &[]u8): bool;
    fn decode(data: &[]u8): CompressedFrameHeader ! CompressionError;
}

export fn rleEncode(input: &[]u8): CacheVec<u8> ! CompressionError;
export fn rleDecode(input: &[]u8, max_output_size: usize): CacheVec<u8> ! CompressionError;
export class CompressionSettings {
    algorithm: Compression?,
    min_compress_size: usize,
    max_decompressed_size: usize,
    verify_checksum: bool,
    fn defaultSettings(): CompressionSettings;
}

export class CompressionStats {
    encoded_frames: u64,
    skipped_below_threshold: u64,
    skipped_incompressible: u64,
    decoded_frames: u64,
    passthrough_decodes: u64,
    total_raw_bytes: u64,
    total_compressed_bytes: u64,
    fn new(): CompressionStats;
    fn compressionRatio(): f64;
}

export class IoValueCompression {
    settings: CompressionSettings,
    stats: CompressionStats,
    fn new(): IoValueCompression;
    fn withAlgorithm(algorithm: Compression): IoValueCompression;
    fn setAlgorithm(_: auto, algorithm: Compression);
    fn disable(_: auto);
    fn setMinCompressSize(_: auto, size: usize);
    fn setMaxDecompressedSize(_: auto, size: usize);
    fn setVerifyChecksum(_: auto, verify: bool);
    fn isEnabled(): bool;
    fn copyToVec(data: &[]u8): CacheVec<u8> ! CompressionError;
    fn buildFramed(codec: CompressionKind, raw_data: &[]u8, payload: &[]u8): CacheVec<u8> ! CompressionError;
    fn encode(_: auto, bytes: &[]u8): CacheVec<u8> ! CompressionError;
    fn decode(_: auto, bytes: &[]u8): CacheVec<u8> ! CompressionError;
    fn inspectFrame(bytes: &[]u8): CompressedFrameHeader?;
}

export error DiskCacheBuildError { MissingName, InvalidCacheName, ZeroTtl, IoError, StorageError, CorruptFile, OutOfMemory }

export error DiskCacheError { IoError, StorageError, SerializationError, DeserializationError, CompressionError, CorruptRecord, ChecksumMismatch, OutOfMemory, InvalidConfig }

export class DiskCacheStats {
    live_entries: usize,
    total_records_on_disk: usize,
    file_size_bytes: usize,
    compactions: u64,
    flushes: u64,
    hits: u64,
    misses: u64,
    expirations: u64,
    corrupt_records_skipped: u64,
    fn new(): DiskCacheStats;
    fn wasteRatio(): f64;
}

export fn validateCacheName(name: &[]u8): bool;
export class DiskConnectionConfig {
    disk_dir: &[]u8,
    cache_name: &[]u8,
    ttl_ns: i64?,
    refresh: bool,
    durable: bool,
    strict_deserialization: bool,
    auto_compact_threshold: usize,
    compression: IoValueCompression,
    fn new(disk_dir: &[]u8, cache_name: &[]u8): DiskConnectionConfig;
}

export class DiskCache {
    file_path: []u8,
    dir_path: []u8,
    cache_name: []u8,
    prefix: []u8,
    slots: CacheVec<DiskIndexSlot>,
    count: usize,
    tombstones: usize,
    ttl_ns: i64?,
    refresh: bool,
    durable: bool,
    strict_deserialization: bool,
    compression: IoValueCompression,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: DiskCacheStats,
    fn buildFilePath(dir: &[]u8, name: &[]u8): []u8 ! DiskCacheBuildError;
    fn open(cfg: DiskConnectionConfig): DiskCache ! DiskCacheBuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn filePath(): &[]u8;
    fn connectionConfig(): DiskConnectionConfig;
    fn setPrefix(_: auto, prefix: &[]u8);
    fn formatPrefixedKey(key: &[]u8): CacheVec<u8>;
    fn rehash(_: auto, new_cap: usize): bool;
    fn maybeGrow(_: auto): bool;
    fn findSlotRaw(full_key: &[]u8, hash: u64): usize?;
    fn putInMemory(_: auto, full_key: &[]u8, val: &[]u8, created_at_ns: i64, expires_at_ns: i64): bool;
    fn deleteInMemory(_: auto, full_key: &[]u8): bool;
    fn clearInMemory(_: auto);
    fn compact(_: auto): void ! DiskCacheError;
    fn loadFromDisk(_: auto): void ! DiskCacheError;
    fn set(_: auto, key: &[]u8, value: &[]u8): void ! DiskCacheError;
    fn setWithTtlNs(_: auto, key: &[]u8, value: &[]u8, ttl_ns: i64): void ! DiskCacheError;
    fn get(_: auto, key: &[]u8): CacheVec<u8>?;
    fn containsKey(key: &[]u8): bool;
    fn remove(_: auto, key: &[]u8): bool ! DiskCacheError;
    fn pruneExpired(_: auto): usize ! DiskCacheError;
    fn clear(_: auto): void ! DiskCacheError;
    fn sync(_: auto): void ! DiskCacheError;
    fn deleteBackingFile(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn getStats(): DiskCacheStats;
}

export class DiskCacheBuilder {
    disk_dir: &[]u8,
    cache_name: (&[]u8)?,
    prefix: (&[]u8)?,
    ttl_ns: i64?,
    refresh: bool,
    durable: bool,
    strict_deserialization: bool,
    compression: IoValueCompression,
    clock: CacheClock,
    fn new(): DiskCacheBuilder;
    fn setDiskDirectory(_: auto, dir: &[]u8): &mut DiskCacheBuilder;
    fn name(_: auto, cache_name: &[]u8): &mut DiskCacheBuilder;
    fn setPrefix(_: auto, prefix: &[]u8): &mut DiskCacheBuilder;
    fn setLifespanSecs(_: auto, secs: u64): &mut DiskCacheBuilder;
    fn setLifespanNs(_: auto, ns: i64): &mut DiskCacheBuilder;
    fn setTtl(_: auto, dur: Duration): &mut DiskCacheBuilder;
    fn setRefresh(_: auto, refresh: bool): &mut DiskCacheBuilder;
    fn setDurable(_: auto, durable: bool): &mut DiskCacheBuilder;
    fn setStrictDeserialization(_: auto, strict: bool): &mut DiskCacheBuilder;
    fn setCompression(_: auto, algorithm: Compression): &mut DiskCacheBuilder;
    fn setMinCompressSize(_: auto, size: usize): &mut DiskCacheBuilder;
    fn setClock(_: auto, clock: CacheClock): &mut DiskCacheBuilder;
    fn build(): DiskCache ! DiskCacheBuildError;
}

export error RedisCacheBuildError { MissingPrefix, MissingConnectionString, InvalidConnectionString, ZeroTtl, Resp2DowngradeWithClientSideCaching, ConnectionError, PoolError, OutOfMemory }

export error RedisCacheError { InvalidTtl, ConnectionError, ProtocolError, ServerError, SerializationError, DeserializationError, CompressionError, UnexpectedEof, OutOfMemory }

export fn ttlMillis(ttl: Duration): u64 ! RedisCacheError;
export fn ttlMillisI64(ttl: Duration): i64 ! RedisCacheError;
export fn escapeKeyField(field: &[]u8): CacheVec<u8>;
export fn canonicalNamespace(namespace: &[]u8): &[]u8;
export fn generateRedisKey(namespace: &[]u8, prefix: &[]u8, key: &[]u8): CacheVec<u8>;
export fn clearMatchPattern(namespace: &[]u8, prefix: &[]u8): CacheVec<u8>;
export enum RedisScheme {
    Redis = 0,
    Rediss = 1,
    RedisUnix = 2
}

export class ParsedRedisUrl {
    scheme: RedisScheme,
    has_credentials: bool,
    host: &[]u8,
    port: u16,
    db: u32,
    is_resp2_pinned: bool,
    is_resp3_pinned: bool,
    fn parse(raw: &[]u8): ParsedRedisUrl ! RedisCacheBuildError;
}

export fn sanitizeConnectionString(raw: &[]u8): CacheVec<u8>;
export class ConnectionString {
    raw: []u8,
    fn new(raw_url: &[]u8): ConnectionString ! RedisCacheBuildError;
    fn deinit(_: auto);
    fn reveal(): &[]u8;
    fn displayRedacted(): string;
    fn sanitized(): CacheVec<u8>;
    fn equals(other: ConnectionString): bool;
}

export enum RespValueKind {
    SimpleString = 0,
    Error = 1,
    Integer = 2,
    BulkString = 3,
    NullBulkString = 4,
    Array = 5,
    NullArray = 6
}

export class RespValue {
    kind: RespValueKind,
    str_val: &[]u8,
    int_val: i64,
    array_len: usize,
    consumed_bytes: usize,
    fn isOk(): bool;
    fn isNull(): bool;
    fn isError(): bool;
}

export class RespCommandBuilder {
    fn encodeCommand(args: &[]&[]u8): CacheVec<u8>;
    fn cmdGet(key: &[]u8): CacheVec<u8>;
    fn cmdSet(key: &[]u8, value: &[]u8): CacheVec<u8>;
    fn cmdPsetex(key: &[]u8, ttl_ms: u64, value: &[]u8): CacheVec<u8>;
    fn cmdPexpire(key: &[]u8, ttl_ms: u64): CacheVec<u8>;
    fn cmdDel(key: &[]u8): CacheVec<u8>;
    fn cmdExists(key: &[]u8): CacheVec<u8>;
    fn cmdScanMatch(cursor: u64, pattern: &[]u8, count: u64): CacheVec<u8>;
    fn cmdPing(): CacheVec<u8>;
}

export class RespParser {
    fn findCrlf(data: &[]u8, start: usize): usize?;
    fn parseSignedInt(slice: &[]u8): i64 ! RedisCacheError;
    fn parse(data: &[]u8): RespValue ! RedisCacheError;
}

export class RedisCache {
    namespace: []u8,
    prefix: []u8,
    connection: ConnectionString,
    parsed_url: ParsedRedisUrl,
    ttl_ns: i64?,
    refresh: bool,
    strict_deserialization: bool,
    client_side_caching: bool,
    compression: IoValueCompression,
    slots: CacheVec<RedisLocalSlot>,
    count: usize,
    tombstones: usize,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn generateKey(key: &[]u8): CacheVec<u8>;
    fn clearPattern(): CacheVec<u8>;
    fn sanitizedConnection(): CacheVec<u8>;
    fn buildGetCommand(key: &[]u8): CacheVec<u8>;
    fn buildSetCommand(_: auto, key: &[]u8, value: &[]u8): CacheVec<u8> ! RedisCacheError;
    fn rehash(_: auto, new_cap: usize): bool;
    fn findSlotRaw(full_key: &[]u8, hash: u64): usize?;
    fn set(_: auto, key: &[]u8, value: &[]u8): void ! RedisCacheError;
    fn get(_: auto, key: &[]u8): CacheVec<u8>? ! RedisCacheError;
    fn remove(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn metrics(): CacheMetrics;
}

export class RedisCacheBuilder {
    namespace: &[]u8,
    prefix: (&[]u8)?,
    connection_string: (&[]u8)?,
    ttl_ns: i64?,
    refresh: bool,
    strict_deserialization: bool,
    client_side_caching: bool,
    pool_max_size: u32?,
    compression: IoValueCompression,
    clock: CacheClock,
    fn new(): RedisCacheBuilder;
    fn setNamespace(_: auto, ns: &[]u8): &mut RedisCacheBuilder;
    fn setPrefix(_: auto, prefix: &[]u8): &mut RedisCacheBuilder;
    fn setConnectionString(_: auto, conn: &[]u8): &mut RedisCacheBuilder;
    fn setLifespanSecs(_: auto, secs: u64): &mut RedisCacheBuilder;
    fn setLifespanNs(_: auto, ns: i64): &mut RedisCacheBuilder;
    fn setTtl(_: auto, dur: Duration): &mut RedisCacheBuilder;
    fn setRefresh(_: auto, refresh: bool): &mut RedisCacheBuilder;
    fn setClientSideCaching(_: auto, enabled: bool): &mut RedisCacheBuilder;
    fn setPoolMaxSize(_: auto, max_size: u32): &mut RedisCacheBuilder;
    fn setCompression(_: auto, algorithm: Compression): &mut RedisCacheBuilder;
    fn setClock(_: auto, clock: CacheClock): &mut RedisCacheBuilder;
    fn build(): RedisCache ! RedisCacheBuildError;
}

export class MemoStats {
    invocations: u64,
    cache_hits: u64,
    computations: u64,
    invalidations: u64,
    fn new(): MemoStats;
    fn hitRate(): f64;
    fn reset(_: auto);
}

export class OnceCache {
    value: V?,
    computed_at_ns: i64,
    ttl_ns: i64,
    clock: CacheClock,
    stats: MemoStats,
    fn new(): OnceCache<V>;
    fn withTtlSecs(ttl_secs: u64): OnceCache<V>;
    fn withTtlNs(ttl_ns: i64): OnceCache<V>;
    fn withVirtualClock(ttl_ns: i64, start_ns: i64): OnceCache<V>;
    fn isValid(): bool;
    fn getOrInit(_: auto, compute: () => V): Return<V>;
    fn refresh(_: auto, compute: () => V): V;
    fn peek(): V?;
    fn invalidate(_: auto);
    fn isInitialized(): bool;
}

export class Memoizer {
    store: UnboundCache<V>,
    stats: MemoStats,
    fn new(): Memoizer<V>;
    fn withCapacity(capacity: usize): Memoizer<V>;
    fn deinit(_: auto);
    fn call(_: auto, key: &[]u8, func: (&[]u8) => V): Return<V>;
    fn callValue(_: auto, key: &[]u8, func: (&[]u8) => V): V;
    fn callUncached(_: auto, key: &[]u8, func: (&[]u8) => V): V;
    fn invalidate(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn metrics(): CacheMetrics;
}

export class SizedMemoizer {
    store: LruCache<V>,
    stats: MemoStats,
    fn withSize(max_size: usize): SizedMemoizer<V>;
    fn deinit(_: auto);
    fn call(_: auto, key: &[]u8, func: (&[]u8) => V): Return<V>;
    fn callValue(_: auto, key: &[]u8, func: (&[]u8) => V): V;
    fn invalidate(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn metrics(): CacheMetrics;
}

export class TimedMemoizer {
    store: TtlCache<V>,
    stats: MemoStats,
    fn withLifespanSecs(secs: u64): TimedMemoizer<V>;
    fn withLifespanNs(ns: i64): TimedMemoizer<V>;
    fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TimedMemoizer<V>;
    fn deinit(_: auto);
    fn setRefresh(_: auto, refresh: bool);
    fn call(_: auto, key: &[]u8, func: (&[]u8) => V): Return<V>;
    fn callValue(_: auto, key: &[]u8, func: (&[]u8) => V): V;
    fn pruneExpired(_: auto): usize;
    fn invalidate(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn metrics(): CacheMetrics;
}

export class CachedFn {
    func: (&[]u8) => V,
    store: LruTtlCache<V>,
    stats: MemoStats,
    fn new(func: (&[]u8) => V, max_size: usize, lifespan_ns: i64): CachedFn<V>;
    fn withVirtualClock(func: (&[]u8) => V, max_size: usize, lifespan_ns: i64, start_ns: i64): CachedFn<V>;
    fn deinit(_: auto);
    fn invoke(_: auto, key: &[]u8): Return<V>;
    fn invokeValue(_: auto, key: &[]u8): V;
    fn prime(_: auto, key: &[]u8, value: V);
    fn invalidate(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn metrics(): CacheMetrics;
}

export class SingleFlightMemoizer {
    store: TtlCache<V>,
    claims: ClaimRegistry,
    stats: MemoStats,
    fn withLifespanNs(lifespan_ns: i64): SingleFlightMemoizer<V>;
    fn deinit(_: auto);
    fn tryClaimRefresh(_: auto, key: &[]u8): ClaimGuard?;
    fn completeRefresh(_: auto, guard: &mut ClaimGuard, value: V): bool;
    fn get(_: auto, key: &[]u8): V?;
    fn isRefreshInFlight(key: &[]u8): bool;
}

export class TtlCacheU64 {
    slots: CacheVec<TtlSlotU64<V>>,
    count: usize,
    tombstones: usize,
    lifespan_ns: i64,
    refresh: bool,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withLifespan(lifespan_secs: u64): TtlCacheU64<V>;
    fn withLifespanNs(lifespan_ns: i64): TtlCacheU64<V>;
    fn withLifespanAndCapacity(lifespan_ns: i64, capacity: usize): TtlCacheU64<V>;
    fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlCacheU64<V>;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn rehash(_: auto, new_cap: usize): bool;
    fn findSlot(key: u64): usize?;
    fn get(_: auto, key: u64): V?;
    fn peek(key: u64): V?;
    fn containsKey(key: u64): bool;
    fn set(_: auto, key: u64, value: V): V?;
    fn setWithLifespanNs(_: auto, key: u64, value: V, ttl_ns: i64): V?;
    fn remove(_: auto, key: u64): V?;
    fn touch(_: auto, key: u64): bool;
    fn getRemainingTtlNs(key: u64): i64?;
    fn pruneExpired(_: auto): usize;
    fn setLifespanNs(_: auto, new_ns: i64): i64 ! SetTtlError;
    fn setRefresh(_: auto, refresh: bool): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn hits(): u64;
    fn misses(): u64;
    fn expirations(): u64;
    fn metrics(): CacheMetrics;
}

export class LruTtlCacheU64 {
    list: LRUList<LruTtlNodeU64<V>>,
    index: CacheVec<NumIndexSlot>,
    tombstones: usize,
    max_size: usize,
    lifespan_ns: i64,
    refresh: bool,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withSizeAndLifespanNs(size: usize, lifespan_ns: i64): LruTtlCacheU64<V>;
    fn withVirtualClock(size: usize, lifespan_ns: i64, start_ns: i64): LruTtlCacheU64<V>;
    fn deinit(_: auto);
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: u64, hash: u64): usize?;
    fn removeIndexBySlot(_: auto, hash: u64, lslot: usize);
    fn evictBack(_: auto, now_ns: i64): V?;
    fn get(_: auto, key: u64): V?;
    fn set(_: auto, key: u64, value: V): V?;
    fn setWithLifespanNs(_: auto, key: u64, value: V, ttl_ns: i64): V?;
    fn remove(_: auto, key: u64): V?;
    fn pruneExpired(_: auto): usize;
    fn clear(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
    fn expirations(): u64;
    fn metrics(): CacheMetrics;
}

export class ExpiringCacheU64 {
    slots: CacheVec<ExpSlotU64<V>>,
    count: usize,
    tombstones: usize,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn new(): ExpiringCacheU64<V>;
    fn withCapacity(capacity: usize): ExpiringCacheU64<V>;
    fn withVirtualClock(start_ns: i64): ExpiringCacheU64<V>;
    fn deinit(_: auto);
    fn rehash(_: auto, new_cap: usize): bool;
    fn findSlot(key: u64): usize?;
    fn setWithExpiry(_: auto, key: u64, value: V, expires_at_ns: i64): V?;
    fn setWithTtlNs(_: auto, key: u64, value: V, ttl_ns: i64): V?;
    fn get(_: auto, key: u64): V?;
    fn remove(_: auto, key: u64): V?;
    fn pruneExpired(_: auto): usize;
    fn clear(_: auto);
    fn len(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn expirations(): u64;
    fn metrics(): CacheMetrics;
}

export class TtlSortedCacheU64 {
    arena: CacheVec<SortedEntryU64<V>>,
    free_ids: CacheVec<usize>,
    index: CacheVec<NumIndexSlot>,
    heap: TtlMinHeap,
    count: usize,
    tombstones: usize,
    lifespan_ns: i64,
    max_size: usize,
    next_gen: u64,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withLifespanNs(lifespan_ns: i64): TtlSortedCacheU64<V>;
    fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlSortedCacheU64<V>;
    fn deinit(_: auto);
    fn allocArena(_: auto): usize;
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: u64, hash: u64): usize?;
    fn removeIndexByAid(_: auto, hash: u64, aid: usize);
    fn discardStaleTop(_: auto);
    fn nextExpirationNs(_: auto): i64?;
    fn pruneExpired(_: auto): usize;
    fn set(_: auto, key: u64, value: V): V?;
    fn setWithLifespanNs(_: auto, key: u64, value: V, ttl_ns: i64): V?;
    fn get(_: auto, key: u64): V?;
    fn len(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn expirations(): u64;
}

export class ShardedTtlSortedCache {
    shards: CacheVec<TtlSortedCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withLifespan(lifespan_secs: u64): ShardedTtlSortedCache<V>;
    fn withShardsAndLifespanNs(shard_count: usize, lifespan_ns: i64, total_max_size: usize): ShardedTtlSortedCache<V>;
    fn withVirtualClock(shard_count: usize, lifespan_ns: i64, total_max_size: usize, start_ns: i64): ShardedTtlSortedCache<V>;
    fn fromConfig(cfg: ShardedCacheConfig): ShardedTtlSortedCache<V> ! BuildError;
    fn deinit(_: auto);
    fn capabilities(): CacheCapabilities;
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn advanceVirtualClockNs(_: auto, delta_ns: i64);
    fn get(_: auto, key: &[]u8): V?;
    fn getWithStatus(_: auto, key: &[]u8): LookupResult<V>;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn setWithLifespanNs(_: auto, key: &[]u8, value: V, ttl_ns: i64): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn nextExpirationNs(_: auto): i64?;
    fn pruneAll(_: auto): usize;
    fn pruneAllBudget(_: auto, budget_per_shard: usize): usize;
    fn setLifespanNs(_: auto, new_ns: i64): void ! SetTtlError;
    fn setMaxSize(_: auto, new_total_size: usize): usize ! SetMaxSizeError;
    fn flushAll(_: auto);
    fn retain(_: auto, pred: (&[]u8, V) => bool): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn totalHits(): u64;
    fn totalMisses(): u64;
    fn totalExpirations(): u64;
    fn aggregatedStats(): AggregatedShardedStats;
}

export class ShardedTtlSortedCacheBuilder {
    config: ShardedCacheConfig,
    fn new(): ShardedTtlSortedCacheBuilder<V>;
    fn withShards(_: auto, shards: usize): &mut ShardedTtlSortedCacheBuilder<V>;
    fn withLifespanSecs(_: auto, secs: u64): &mut ShardedTtlSortedCacheBuilder<V>;
    fn withLifespanNs(_: auto, ns: i64): &mut ShardedTtlSortedCacheBuilder<V>;
    fn withMaxSize(_: auto, total_size: usize): &mut ShardedTtlSortedCacheBuilder<V>;
    fn withRefresh(_: auto, refresh: bool): &mut ShardedTtlSortedCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut ShardedTtlSortedCacheBuilder<V>;
    fn build(): ShardedTtlSortedCache<V> ! BuildError;
}

export class ShardedTtlCacheU64 {
    shards: CacheVec<TtlCacheU64<V>>,
    hasher: DefaultShardHasher,
    fn withShardsAndLifespanNs(shard_count: usize, lifespan_ns: i64): ShardedTtlCacheU64<V>;
    fn withVirtualClock(shard_count: usize, lifespan_ns: i64, start_ns: i64): ShardedTtlCacheU64<V>;
    fn deinit(_: auto);
    fn advanceVirtualClockNs(_: auto, delta_ns: i64);
    fn shardCount(): usize;
    fn shardIndex(key: u64): usize;
    fn get(_: auto, key: u64): V?;
    fn set(_: auto, key: u64, value: V): V?;
    fn setWithLifespanNs(_: auto, key: u64, value: V, ttl_ns: i64): V?;
    fn remove(_: auto, key: u64): V?;
    fn pruneAll(_: auto): usize;
    fn flushAll(_: auto);
    fn len(): usize;
    fn totalHits(): u64;
    fn totalMisses(): u64;
}

export class ShardedLruTtlCacheU64 {
    shards: CacheVec<LruTtlCacheU64<V>>,
    hasher: DefaultShardHasher,
    fn withShardsSizeAndLifespanNs(shard_count: usize, total_size: usize, lifespan_ns: i64): ShardedLruTtlCacheU64<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: u64): usize;
    fn get(_: auto, key: u64): V?;
    fn set(_: auto, key: u64, value: V): V?;
    fn remove(_: auto, key: u64): V?;
    fn pruneAll(_: auto): usize;
    fn len(): usize;
    fn totalEvictions(): u64;
}

export class ShardedExpiringCacheU64 {
    shards: CacheVec<ExpiringCacheU64<V>>,
    hasher: DefaultShardHasher,
    fn withShards(shard_count: usize): ShardedExpiringCacheU64<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: u64): usize;
    fn setWithExpiry(_: auto, key: u64, value: V, exp_ns: i64): V?;
    fn get(_: auto, key: u64): V?;
    fn remove(_: auto, key: u64): V?;
    fn pruneAll(_: auto): usize;
    fn len(): usize;
}

export class RedisScript {
    source: &[]u8,
    digest_hex: [16]u8,
    fn new(source: &[]u8): RedisScript;
    fn selfHealConditionalDel(): RedisScript;
    fn buildEvalSingleKey(key: &[]u8, expected_val: &[]u8): CacheVec<u8>;
    fn buildEvalShaSingleKey(key: &[]u8, expected_val: &[]u8): CacheVec<u8>;
}

export class RedisPoolConfig {
    max_size: u32,
    min_idle: u32,
    max_lifetime_ns: i64?,
    idle_timeout_ns: i64?,
    connection_timeout_ns: i64,
    fn defaultConfig(): RedisPoolConfig;
    fn withMaxSize(_: auto, n: u32): &mut RedisPoolConfig;
    fn withMinIdle(_: auto, n: u32): &mut RedisPoolConfig;
    fn withConnectionTimeout(_: auto, dur: Duration): &mut RedisPoolConfig;
    fn withIdleTimeout(_: auto, dur: Duration): &mut RedisPoolConfig;
    fn withMaxLifetime(_: auto, dur: Duration): &mut RedisPoolConfig;
    fn isValid(): bool;
}

export class RedisPipeline {
    buffer: CacheVec<u8>,
    command_count: usize,
    fn new(): RedisPipeline;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn pushRawFrame(_: auto, frame: &[]u8);
    fn pushGet(_: auto, key: &[]u8);
    fn pushSet(_: auto, key: &[]u8, value: &[]u8);
    fn pushPsetex(_: auto, key: &[]u8, ttl_ms: u64, value: &[]u8);
    fn pushDel(_: auto, key: &[]u8);
    fn pushPing(_: auto);
    fn asWireBytes(): &[]u8;
    fn len(): usize;
    fn parseResponses(wire_resp: &[]u8, out: &mut CacheVec<RespValue>): usize ! RedisCacheError;
}

export enum TrackingMode {
    Default = 0,
    Broadcast = 1,
    OptIn = 2
}

export class ClientSideCacheStats {
    l1_hits: u64,
    l1_misses: u64,
    invalidations_received: u64,
    flush_invalidations: u64,
    reconnect_flushes: u64,
    fn new(): ClientSideCacheStats;
    fn l1HitRate(): f64;
}

export class ClientSideCacheTracker {
    local: LruCache<[]u8>,
    mode: TrackingMode,
    enabled: bool,
    connected: bool,
    stats: ClientSideCacheStats,
    fn new(max_entries: usize, mode: TrackingMode): ClientSideCacheTracker;
    fn deinit(_: auto);
    fn clearLocal(_: auto);
    fn validateUrl(parsed: ParsedRedisUrl): void ! RedisCacheBuildError;
    fn buildHello3Command(): CacheVec<u8>;
    fn buildTrackingOnCommand(prefix: &[]u8): CacheVec<u8>;
    fn putLocal(_: auto, full_key: &[]u8, value: &[]u8): bool;
    fn getLocal(_: auto, full_key: &[]u8): (&[]u8)?;
    fn onInvalidateKey(_: auto, full_key: &[]u8): bool;
    fn onInvalidateAll(_: auto);
    fn onReconnect(_: auto);
    fn localLen(): usize;
}

export enum PayloadFormatTag {
    RawBytes = 0,
    JsonObject = 1,
    JsonArray = 2,
    CompressedFrame = 3
}

export fn detectRedisPayloadFormat(payload: &[]u8): PayloadFormatTag;
export class CompactionPolicy {
    min_dead_records: usize,
    max_waste_ratio: f64,
    max_file_size_bytes: usize,
    fn defaultPolicy(): CompactionPolicy;
    fn aggressive(): CompactionPolicy;
    fn shouldCompact(stats: DiskCacheStats): bool;
}

export class CompactionReport {
    before_bytes: usize,
    after_bytes: usize,
    before_records: usize,
    after_records: usize,
    bytes_reclaimed: usize,
    fn savingsPercent(): f64;
}

export fn runDiskCompaction(cache: &mut DiskCache, policy: CompactionPolicy, force: bool): CompactionReport ! DiskCacheError;
export class DiskPrefixScanner {
    fn collectKeysWithPrefix(cache: &DiskCache, key_prefix: &[]u8, out: &mut CacheVec<[]const u8>): usize;
    fn countKeysWithPrefix(cache: &DiskCache, key_prefix: &[]u8): usize;
    fn removeKeysWithPrefix(cache: &mut DiskCache, key_prefix: &[]u8): usize ! DiskCacheError;
}

export class DiskCacheSnapshot {
    fn exportBytes(cache: &DiskCache): CacheVec<u8> ! DiskCacheError;
    fn exportToFile(cache: &DiskCache, path: &[]u8): usize ! DiskCacheError;
    fn importBytes(cache: &mut DiskCache, data: &[]u8): usize ! DiskCacheError;
    fn importFromFile(cache: &mut DiskCache, path: &[]u8): usize ! DiskCacheError;
}

export class TypedDiskCacheI64 {
    inner: DiskCache,
    fn open(cfg: DiskConnectionConfig): TypedDiskCacheI64 ! DiskCacheBuildError;
    fn deinit(_: auto);
    fn set(_: auto, key: &[]u8, value: i64): void ! DiskCacheError;
    fn get(_: auto, key: &[]u8): i64?;
    fn remove(_: auto, key: &[]u8): bool ! DiskCacheError;
    fn len(): usize;
}

export enum TieredWritePolicy {
    WriteThrough = 0,
    WriteAroundL2OnEvict = 1,
    WriteL2ReadPromoteL1 = 2
}

export class TieredCacheStats {
    l1_hits: u64,
    l2_hits: u64,
    total_misses: u64,
    promotions: u64,
    writes: u64,
    removals: u64,
    l1_len: usize,
    l2_len: usize,
    fn new(): TieredCacheStats;
    fn totalLookups(): u64;
    fn combinedHitRatio(): f64;
    fn l1HitShare(): f64;
}

export enum TierHitSource {
    Miss = 0,
    L1 = 1,
    L2 = 2
}

export class TieredLookup {
    source: TierHitSource,
    value: V?,
    fn fromL1(v: V): TieredLookup<V>;
    fn fromL2(v: V): TieredLookup<V>;
    fn miss(): TieredLookup<V>;
    fn isHit(): bool;
}

export class TieredCache {
    l1: LruTtlCache<V>,
    l2: ShardedLruCache<V>,
    write_policy: TieredWritePolicy,
    promote_on_l2_hit: bool,
    stats: TieredCacheStats,
    fn new(l1_size: usize, l1_lifespan_ns: i64, l2_shards: usize, l2_size: usize): TieredCache<V>;
    fn withVirtualClock(l1_size: usize, l1_lifespan_ns: i64, l2_shards: usize, l2_size: usize, start_ns: i64): TieredCache<V>;
    fn deinit(_: auto);
    fn advanceL1ClockNs(_: auto, delta_ns: i64);
    fn setWritePolicy(_: auto, policy: TieredWritePolicy);
    fn setPromoteOnL2Hit(_: auto, promote: bool);
    fn getDetailed(_: auto, key: &[]u8): TieredLookup<V>;
    fn get(_: auto, key: &[]u8): V?;
    fn peek(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V);
    fn getOrSetWith(_: auto, key: &[]u8, producer: (&[]u8) => V): Return<V>;
    fn remove(_: auto, key: &[]u8): bool;
    fn invalidateL1(_: auto, key: &[]u8): bool;
    fn pruneL1(_: auto): usize;
    fn clear(_: auto);
    fn l1Len(): usize;
    fn l2Len(): usize;
    fn getStats(): TieredCacheStats;
}

export class TieredCacheBuilder {
    l1_size: usize,
    l1_lifespan_ns: i64,
    l2_shards: usize,
    l2_size: usize,
    write_policy: TieredWritePolicy,
    promote_on_l2_hit: bool,
    clock: CacheClock,
    fn new(): TieredCacheBuilder<V>;
    fn withL1Size(_: auto, size: usize): &mut TieredCacheBuilder<V>;
    fn withL1LifespanSecs(_: auto, secs: u64): &mut TieredCacheBuilder<V>;
    fn withL1LifespanNs(_: auto, ns: i64): &mut TieredCacheBuilder<V>;
    fn withL2Shards(_: auto, shards: usize): &mut TieredCacheBuilder<V>;
    fn withL2Size(_: auto, size: usize): &mut TieredCacheBuilder<V>;
    fn withWritePolicy(_: auto, policy: TieredWritePolicy): &mut TieredCacheBuilder<V>;
    fn withPromoteOnL2Hit(_: auto, promote: bool): &mut TieredCacheBuilder<V>;
    fn withClock(_: auto, clock: CacheClock): &mut TieredCacheBuilder<V>;
    fn build(): TieredCache<V> ! BuildError;
}

export class EvictionLog {
    records: CacheVec<EvictionRecord>,
    max_records: usize,
    write_pos: usize,
    total_recorded: u64,
    fn withCapacity(max_records: usize): EvictionLog;
    fn deinit(_: auto);
    fn record(_: auto, key_hash: u64, reason: EvictionReason, now_ns: i64);
    fn len(): usize;
    fn totalRecorded(): u64;
    fn countByReason(reason: EvictionReason): usize;
    fn clear(_: auto);
}

export class MetricsBucket {
    hits: u64,
    misses: u64,
    evictions: u64,
    expirations: u64,
    fn zero(): MetricsBucket;
}

export class MetricsWindow {
    buckets: CacheVec<MetricsBucket>,
    current_idx: usize,
    bucket_count: usize,
    fn new(bucket_count: usize): MetricsWindow;
    fn deinit(_: auto);
    fn rotate(_: auto);
    fn recordHit(_: auto);
    fn recordMiss(_: auto);
    fn recordEviction(_: auto);
    fn recordExpiration(_: auto);
    fn summarize(): MetricsBucket;
    fn windowHitRatio(): f64;
    fn reset(_: auto);
}

export enum CacheHealthGrade {
    Healthy = 0,
    Degraded = 1,
    Critical = 2,
    ColdStart = 3
}

export class CacheHealthThresholds {
    min_lookups_for_eval: u64,
    warn_hit_ratio: f64,
    critical_hit_ratio: f64,
    warn_fill_ratio: f64,
    fn defaultThresholds(): CacheHealthThresholds;
}

export class CacheHealthReport {
    grade: CacheHealthGrade,
    hit_ratio: f64,
    fill_ratio: f64,
    total_lookups: u64,
    high_pressure: bool,
    fn evaluate(m: CacheMetrics, thresholds: CacheHealthThresholds): CacheHealthReport;
    fn isHealthy(): bool;
}

export class CacheMetricsRegistry {
    entries: CacheVec<RegisteredCacheSnapshot>,
    fn new(): CacheMetricsRegistry;
    fn deinit(_: auto);
    fn report(_: auto, name: &[]u8, metrics: CacheMetrics, caps: CacheCapabilities): bool;
    fn get(name: &[]u8): CacheMetrics?;
    fn remove(_: auto, name: &[]u8): bool;
    fn totalMetrics(): CacheMetrics;
    fn len(): usize;
}

export class MemoKeyBuilder {
    buf: CacheVec<u8>,
    field_count: usize,
    fn new(): MemoKeyBuilder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn appendLenPrefixed(_: auto, tag: u8, bytes: &[]u8);
    fn pushStr(_: auto, s: &[]u8);
    fn pushBytes(_: auto, b: &[]u8);
    fn pushI64(_: auto, v: i64);
    fn pushU64(_: auto, v: u64);
    fn pushBool(_: auto, b: bool);
    fn asKey(): &[]u8;
}

export class MemoizerU64 {
    store: UnboundCacheU64<V>,
    stats: MemoStats,
    fn new(): MemoizerU64<V>;
    fn deinit(_: auto);
    fn call(_: auto, key: u64, func: (u64) => V): Return<V>;
    fn callValue(_: auto, key: u64, func: (u64) => V): V;
    fn invalidate(_: auto, key: u64): bool;
    fn clear(_: auto);
    fn len(): usize;
}

export class SizedMemoizerU64 {
    store: LruCacheU64<V>,
    stats: MemoStats,
    fn withSize(max_size: usize): SizedMemoizerU64<V>;
    fn deinit(_: auto);
    fn call(_: auto, key: u64, func: (u64) => V): Return<V>;
    fn invalidate(_: auto, key: u64): bool;
    fn len(): usize;
    fn capacity(): usize;
}

export class TimedMemoizerU64 {
    store: TtlCacheU64<V>,
    stats: MemoStats,
    fn withLifespanNs(lifespan_ns: i64): TimedMemoizerU64<V>;
    fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TimedMemoizerU64<V>;
    fn deinit(_: auto);
    fn call(_: auto, key: u64, func: (u64) => V): Return<V>;
    fn len(): usize;
}

export class ShardedMemoizer {
    store: ShardedLruCache<V>,
    stats: MemoStats,
    fn new(shard_count: usize, total_size: usize): ShardedMemoizer<V>;
    fn deinit(_: auto);
    fn call(_: auto, key: &[]u8, func: (&[]u8) => V): Return<V>;
    fn invalidate(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
}

export enum SwrDecision {
    FreshHit = 0,
    StaleRefreshWinner = 1,
    StaleServedCoalesced = 2,
    ColdMiss = 3
}

export class SwrEntry {
    value: V,
    fresh_until_ns: i64,
    stale_until_ns: i64,
}

export class SwrReadResult {
    decision: SwrDecision,
    value: V?,
    claim: ClaimGuard?,
    fn isHit(): bool;
    fn shouldRefresh(): bool;
}

export class StaleWhileRevalidateCache {
    store: ShardedLruCache<SwrEntry<V>>,
    claims: ClaimRegistry,
    fresh_ttl_ns: i64,
    stale_grace_ns: i64,
    clock: CacheClock,
    fresh_hits: u64,
    stale_hits: u64,
    coalesced_refreshes: u64,
    cold_misses: u64,
    fn new(shard_count: usize, total_size: usize, fresh_ttl_ns: i64, stale_grace_ns: i64): StaleWhileRevalidateCache<V>;
    fn withVirtualClock(shard_count: usize, total_size: usize, fresh_ttl_ns: i64, stale_grace_ns: i64, start_ns: i64): StaleWhileRevalidateCache<V>;
    fn deinit(_: auto);
    fn advanceClockNs(_: auto, delta_ns: i64);
    fn set(_: auto, key: &[]u8, value: V);
    fn read(_: auto, key: &[]u8): SwrReadResult<V>;
    fn finishRefresh(_: auto, guard: &mut ClaimGuard, new_value: V): bool;
    fn len(): usize;
}

export class CountMinSketch4 {
    table: CacheVec<u8>,
    width: usize,
    mask: usize,
    additions: u64,
    reset_threshold: u64,
    resets: u64,
    fn withCapacity(expected_items: usize): CountMinSketch4;
    fn deinit(_: auto);
    fn rowOffset(row: usize): usize;
    fn hashRow(key_hash: u64, row: usize): usize;
    fn readCounter(row: usize, col: usize): u8;
    fn incCounter(_: auto, row: usize, col: usize): u8;
    fn resetAging(_: auto);
    fn increment(_: auto, key_hash: u64): u8;
    fn estimate(key_hash: u64): u8;
    fn clear(_: auto);
}

export class Doorkeeper {
    bits: CacheVec<u64>,
    bit_mask: usize,
    insertions: usize,
    max_insertions: usize,
    fn withCapacity(expected_items: usize): Doorkeeper;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn setBit(_: auto, bit_idx: usize): bool;
    fn testBit(bit_idx: usize): bool;
    fn insertAndCheck(_: auto, key_hash: u64): bool;
    fn contains(key_hash: u64): bool;
}

export class TinyLfuCache {
    list: LRUList<LfuNode<V>>,
    index: CacheVec<LfuIdxSlot>,
    sketch: CountMinSketch4,
    doorkeeper: Doorkeeper,
    tombstones: usize,
    max_size: usize,
    admissions_rejected: u64,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn withSize(size: usize): TinyLfuCache<V>;
    fn deinit(_: auto);
    fn recordFrequency(_: auto, hash: u64): u8;
    fn estimateFrequency(hash: u64): u8;
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn removeIndexBySlot(_: auto, hash: u64, lslot: usize);
    fn get(_: auto, key: &[]u8): V?;
    fn peek(key: &[]u8): V?;
    fn setAdmitted(_: auto, key: &[]u8, value: V): bool;
    fn remove(_: auto, key: &[]u8): V?;
    fn clear(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
    fn rejectedAdmissions(): u64;
    fn metrics(): CacheMetrics;
}

export class FifoCache {
    list: LRUList<FifoNode<V>>,
    index: CacheVec<QueueIdxSlot>,
    tombstones: usize,
    max_size: usize,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn withSize(size: usize): FifoCache<V>;
    fn deinit(_: auto);
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn removeIndexBySlot(_: auto, hash: u64, lslot: usize);
    fn evictOldest(_: auto): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn peek(key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn clear(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
}

export class SieveCache {
    list: LRUList<SieveNode<V>>,
    index: CacheVec<QueueIdxSlot>,
    hand: usize,
    tombstones: usize,
    max_size: usize,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn withSize(size: usize): SieveCache<V>;
    fn deinit(_: auto);
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn removeIndexBySlot(_: auto, hash: u64, lslot: usize);
    fn evictOne(_: auto): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn peek(key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn clear(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
}

export class WeightBudget {
    current_weight: u64,
    max_weight: u64,
    rejected_oversize: u64,
    fn new(max_weight: u64): WeightBudget;
    fn remaining(): u64;
    fn utilization(): f64;
    fn canFit(weight: u64): bool;
}

export class WeightedLruCache {
    list: LRUList<WeightedCacheNode<V>>,
    index: CacheVec<WeightedIdxSlot>,
    tombstones: usize,
    budget: WeightBudget,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn withMaxWeight(max_weight: u64): WeightedLruCache<V>;
    fn withVirtualClock(max_weight: u64, start_ns: i64): WeightedLruCache<V>;
    fn deinit(_: auto);
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn removeIndexBySlot(_: auto, hash: u64, lslot: usize);
    fn evictBack(_: auto, now_ns: i64): bool;
    fn setWeighted(_: auto, key: &[]u8, value: V, weight: u64): bool;
    fn setWeightedWithTtlNs(_: auto, key: &[]u8, value: V, weight: u64, ttl_ns: i64): bool;
    fn get(_: auto, key: &[]u8): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn setMaxWeight(_: auto, new_max_weight: u64): usize ! SetMaxSizeError;
    fn clear(_: auto);
    fn len(): usize;
    fn currentWeight(): u64;
    fn maxWeight(): u64;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
}

export error CodecError { UnexpectedEof, InvalidTag, BufferTooSmall, OutOfMemory }

export enum CodecValueTag {
    Null = 0,
    Bool = 1,
    I64 = 2,
    U64 = 3,
    F64 = 4,
    Bytes = 5,
    String = 6
}

export class BinaryCodecWriter {
    buf: CacheVec<u8>,
    fn new(): BinaryCodecWriter;
    fn withCapacity(cap: usize): BinaryCodecWriter;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn asBytes(): &[]u8;
    fn writeNull(_: auto): bool;
    fn writeBool(_: auto, v: bool): bool;
    fn writeU64(_: auto, v: u64): bool;
    fn writeI64(_: auto, v: i64): bool;
    fn writeF64(_: auto, v: f64): bool;
    fn writeBytes(_: auto, data: &[]u8): bool;
    fn writeString(_: auto, text: &[]u8): bool;
}

export class BinaryCodecReader {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): BinaryCodecReader;
    fn remaining(): usize;
    fn peekTag(): CodecValueTag ! CodecError;
    fn readBool(_: auto): bool ! CodecError;
    fn readU64(_: auto): u64 ! CodecError;
    fn readI64(_: auto): i64 ! CodecError;
    fn readF64(_: auto): f64 ! CodecError;
    fn readBytes(_: auto): &[]u8 ! CodecError;
}

export class KeyNamespace {
    prefix: []u8,
    separator: u8,
    fn new(prefix: &[]u8, separator: u8): KeyNamespace;
    fn colon(prefix: &[]u8): KeyNamespace;
    fn deinit(_: auto);
    fn formatKey(key: &[]u8): CacheVec<u8>;
    fn stripPrefix(full_key: &[]u8): (&[]u8)?;
    fn child(sub: &[]u8): KeyNamespace;
}

export class GhostHashSet {
    list: LRUList<u64>,
    index: CacheVec<GhostIdxSlot>,
    tombstones: usize,
    max_size: usize,
    fn withSize(max_size: usize): GhostHashSet;
    fn deinit(_: auto);
    fn rehash(_: auto, new_cap: usize): bool;
    fn findPos(hash: u64): usize?;
    fn contains(hash: u64): bool;
    fn remove(_: auto, hash: u64): bool;
    fn popLru(_: auto): u64?;
    fn insert(_: auto, hash: u64);
    fn clear(_: auto);
    fn len(): usize;
}

export class ArcStats {
    t1_len: usize,
    t2_len: usize,
    b1_len: usize,
    b2_len: usize,
    target_t1_size: usize,
    b1_ghost_hits: u64,
    b2_ghost_hits: u64,
    promotions_to_t2: u64,
    metrics: CacheMetrics,
}

export class ArcCache {
    t1: LRUList<ArcNode<V>>,
    t2: LRUList<ArcNode<V>>,
    b1: GhostHashSet,
    b2: GhostHashSet,
    index: CacheVec<ArcIndexSlot>,
    tombstones: usize,
    max_size: usize,
    target_p: usize,
    b1_ghost_hits: u64,
    b2_ghost_hits: u64,
    promotions_to_t2: u64,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn withSize(size: usize): ArcCache<V>;
    fn deinit(_: auto);
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn removeIndexBySlot(_: auto, hash: u64, kind: ArcListKind, lslot: usize);
    fn insertIndex(_: auto, hash: u64, kind: ArcListKind, lslot: usize): bool;
    fn replace(_: auto, in_b2: bool);
    fn get(_: auto, key: &[]u8): V?;
    fn peek(key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn clear(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn arcStats(): ArcStats;
}

export enum NegativeEntryKind {
    Positive = 0,
    Negative = 1
}

export class NegativeEntry {
    kind: NegativeEntryKind,
    value: V?,
}

export enum NegativeLookupStatus {
    PositiveHit = 0,
    NegativeHit = 1,
    CacheMiss = 2
}

export class NegativeLookup {
    status: NegativeLookupStatus,
    value: V?,
    fn positive(v: V): NegativeLookup<V>;
    fn negative(): NegativeLookup<V>;
    fn miss(): NegativeLookup<V>;
    fn isHit(): bool;
    fn isNegativeHit(): bool;
    fn isPositiveHit(): bool;
}

export class NegativeCacheStats {
    positive_hits: u64,
    negative_hits: u64,
    misses: u64,
    positive_inserts: u64,
    negative_inserts: u64,
    current_len: usize,
    fn new(): NegativeCacheStats;
    fn totalHitRatio(): f64;
}

export class NegativeCache {
    store: LruTtlCache<NegativeEntry<V>>,
    positive_ttl_ns: i64,
    negative_ttl_ns: i64,
    stats: NegativeCacheStats,
    fn new(max_size: usize, positive_ttl_ns: i64, negative_ttl_ns: i64): NegativeCache<V>;
    fn withVirtualClock(max_size: usize, positive_ttl_ns: i64, negative_ttl_ns: i64, start_ns: i64): NegativeCache<V>;
    fn deinit(_: auto);
    fn advanceClockNs(_: auto, delta_ns: i64);
    fn setPositive(_: auto, key: &[]u8, value: V);
    fn setNegative(_: auto, key: &[]u8);
    fn setOptional(_: auto, key: &[]u8, opt: V?);
    fn get(_: auto, key: &[]u8): NegativeLookup<V>;
    fn remove(_: auto, key: &[]u8): bool;
    fn pruneExpired(_: auto): usize;
    fn clear(_: auto);
    fn len(): usize;
    fn getStats(): NegativeCacheStats;
}

export enum WriteBehindOpKind {
    Put = 0,
    Delete = 1
}

export class WriteBehindOp {
    kind: WriteBehindOpKind,
    value: V?,
}

export class WriteBehindBuffer {
    pending: UnboundCache<WriteBehindOp<V>>,
    max_batch_size: usize,
    total_enqueued: u64,
    total_coalesced: u64,
    total_flushed: u64,
    fn new(max_batch_size: usize): WriteBehindBuffer<V>;
    fn deinit(_: auto);
    fn put(_: auto, key: &[]u8, value: V): bool;
    fn delete(_: auto, key: &[]u8): bool;
    fn peekPending(key: &[]u8): WriteBehindOp<V>?;
    fn flushWith(_: auto, sink: (&[]u8, WriteBehindOp<V>) => void): usize;
    fn pendingLen(): usize;
    fn isReadyToFlush(): bool;
}

export class ShardedWeightedLruCache {
    shards: CacheVec<WeightedLruCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withShardsAndWeight(shard_count: usize, total_max_weight: u64): ShardedWeightedLruCache<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn setWeighted(_: auto, key: &[]u8, value: V, weight: u64): bool;
    fn get(_: auto, key: &[]u8): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn flushAll(_: auto);
    fn len(): usize;
    fn totalWeight(): u64;
}

export class ShardedSieveCache {
    shards: CacheVec<SieveCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedSieveCache<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn get(_: auto, key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn flushAll(_: auto);
    fn len(): usize;
    fn totalHits(): u64;
    fn totalEvictions(): u64;
}

export class ShardedTinyLfuCache {
    shards: CacheVec<TinyLfuCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedTinyLfuCache<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn get(_: auto, key: &[]u8): V?;
    fn setAdmitted(_: auto, key: &[]u8, value: V): bool;
    fn remove(_: auto, key: &[]u8): V?;
    fn flushAll(_: auto);
    fn len(): usize;
    fn totalRejectedAdmissions(): u64;
}

export class ShardedFifoCache {
    shards: CacheVec<FifoCache<V>>,
    locks: CacheVec<ShardLock>,
    hasher: DefaultShardHasher,
    fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedFifoCache<V>;
    fn deinit(_: auto);
    fn shardCount(): usize;
    fn shardIndex(key: &[]u8): usize;
    fn get(_: auto, key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn flushAll(_: auto);
    fn len(): usize;
}

export class SlruStats {
    probationary_len: usize,
    protected_len: usize,
    probationary_cap: usize,
    protected_cap: usize,
    promotions: u64,
    demotions: u64,
    metrics: CacheMetrics,
}

export class SlruCache {
    probationary: LRUList<SlruNode<V>>,
    protected: LRUList<SlruNode<V>>,
    index: CacheVec<SlruIdxSlot>,
    tombstones: usize,
    probationary_cap: usize,
    protected_cap: usize,
    promotions: u64,
    demotions: u64,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn withCapacities(probationary_cap: usize, protected_cap: usize): SlruCache<V>;
    fn withSize(total_size: usize): SlruCache<V>;
    fn deinit(_: auto);
    fn rehashIndex(_: auto, new_cap: usize): bool;
    fn findIndexPos(key: &[]u8, hash: u64): usize?;
    fn findIndexBySlot(hash: u64, seg: SlruSegment, lslot: usize): usize?;
    fn evictProbationaryLru(_: auto);
    fn demoteProtectedLru(_: auto);
    fn get(_: auto, key: &[]u8): V?;
    fn peek(key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn slruStats(): SlruStats;
}

export class ClockCache {
    ring: CacheVec<ClockSlot<V>>,
    hand: usize,
    count: usize,
    max_size: usize,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn withSize(size: usize): ClockCache<V>;
    fn deinit(_: auto);
    fn findSlot(key: &[]u8, hash: u64): usize?;
    fn get(_: auto, key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn len(): usize;
    fn capacity(): usize;
    fn hits(): u64;
    fn misses(): u64;
    fn evictions(): u64;
}

export enum RefreshAheadStatus {
    FreshHit = 0,
    RefreshedHit = 1,
    LoadedMiss = 2
}

export class RefreshAheadResult {
    status: RefreshAheadStatus,
    value: V,
    fn wasCached(): bool;
    fn triggeredRefresh(): bool;
}

export class RefreshAheadCache {
    store: LruTtlCache<V>,
    refresh_window_ns: i64,
    loader: (&[]u8) => V,
    proactive_refreshes: u64,
    cold_loads: u64,
    fn new(max_size: usize, lifespan_ns: i64, refresh_window_ns: i64, loader: (&[]u8) => V): RefreshAheadCache<V>;
    fn withVirtualClock(max_size: usize, lifespan_ns: i64, refresh_window_ns: i64, loader: (&[]u8) => V, start_ns: i64): RefreshAheadCache<V>;
    fn deinit(_: auto);
    fn advanceClockNs(_: auto, delta_ns: i64);
    fn get(_: auto, key: &[]u8): RefreshAheadResult<V>;
    fn warmKeys(_: auto, keys_in: &[]&[]u8): usize;
    fn invalidate(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn metrics(): CacheMetrics;
}

export class BatchWarmReport {
    total_keys: usize,
    loaded: usize,
    already_present: usize,
    fn new(total: usize, loaded: usize): BatchWarmReport;
    fn loadedRatio(): f64;
}

export class TaggedCacheStats {
    tag_invalidations: u64,
    entries_invalidated_by_tag: u64,
    metrics: CacheMetrics,
}

export class TaggedCache {
    slots: CacheVec<TaggedSlot<V>>,
    count: usize,
    tombstones: usize,
    tag_invalidations: u64,
    entries_invalidated_by_tag: u64,
    hasher: KeyHasher,
    clock: CacheClock,
    stats: CacheMetrics,
    fn new(): TaggedCache<V>;
    fn withCapacity(capacity: usize): TaggedCache<V>;
    fn withVirtualClock(start_ns: i64): TaggedCache<V>;
    fn deinit(_: auto);
    fn rehash(_: auto, new_cap: usize): bool;
    fn findSlot(key: &[]u8, hash: u64): usize?;
    fn setWithTags(_: auto, key: &[]u8, value: V, tags: &[]&[]u8, ttl_ns: i64): V?;
    fn addTag(_: auto, key: &[]u8, tag: &[]u8): bool;
    fn get(_: auto, key: &[]u8): V?;
    fn remove(_: auto, key: &[]u8): V?;
    fn invalidateTag(_: auto, tag: &[]u8): usize;
    fn invalidateAnyTag(_: auto, tags: &[]&[]u8): usize;
    fn countByTag(tag: &[]u8): usize;
    fn clear(_: auto);
    fn len(): usize;
    fn taggedStats(): TaggedCacheStats;
}

export class VersionedValue {
    value: V,
    version: u64,
    epoch: u64,
}

export class VersionedCache {
    slots: CacheVec<VersionedSlot<V>>,
    count: usize,
    tombstones: usize,
    current_epoch: u64,
    cas_successes: u64,
    cas_failures: u64,
    hasher: KeyHasher,
    stats: CacheMetrics,
    fn new(): VersionedCache<V>;
    fn deinit(_: auto);
    fn rehash(_: auto, new_cap: usize): bool;
    fn findSlot(key: &[]u8, hash: u64): usize?;
    fn bumpEpoch(_: auto): u64;
    fn set(_: auto, key: &[]u8, value: V): u64;
    fn get(_: auto, key: &[]u8): VersionedValue<V>?;
    fn compareAndSwap(_: auto, key: &[]u8, expected_version: u64, new_value: V): u64?;
    fn epoch(): u64;
}

export class CacheRng {
    state: u64,
    fn seeded(seed: u64): CacheRng;
    fn nextU64(_: auto): u64;
    fn nextUnitF64(_: auto): f64;
    fn nextBounded(_: auto, bound: u64): u64;
}

export enum JitterMode {
    None = 0,
    Additive = 1,
    Symmetric = 2,
    Percentage = 3
}

export class TtlJitter {
    mode: JitterMode,
    max_jitter_ns: i64,
    jitter_ratio: f64,
    rng: CacheRng,
    fn none(): TtlJitter;
    fn additive(max_jitter_ns: i64, seed: u64): TtlJitter;
    fn symmetric(max_jitter_ns: i64, seed: u64): TtlJitter;
    fn percentage(ratio: f64, seed: u64): TtlJitter;
    fn apply(_: auto, base_ttl_ns: i64): i64;
}

export class XFetchEntry {
    value: V,
    compute_delta_ns: i64,
    expires_at_ns: i64,
}

export enum XFetchDecision {
    ServeCached = 0,
    EarlyRecompute = 1,
    ColdMiss = 2
}

export class XFetchCache {
    store: TtlCache<XFetchEntry<V>>,
    beta: f64,
    jitter: TtlJitter,
    rng: CacheRng,
    early_recomputes: u64,
    cold_misses: u64,
    served_hits: u64,
    fn new(lifespan_ns: i64, beta: f64): XFetchCache<V>;
    fn withVirtualClock(lifespan_ns: i64, beta: f64, start_ns: i64): XFetchCache<V>;
    fn deinit(_: auto);
    fn advanceClockNs(_: auto, delta_ns: i64);
    fn setJitter(_: auto, jitter: TtlJitter);
    fn shouldEarlyRefresh(_: auto, entry: XFetchEntry<V>, now_ns: i64): bool;
    fn setMeasured(_: auto, key: &[]u8, value: V, compute_delta_ns: i64);
    fn check(_: auto, key: &[]u8): XFetchDecision;
    fn peekValue(key: &[]u8): V?;
    fn len(): usize;
    fn metrics(): CacheMetrics;
}

