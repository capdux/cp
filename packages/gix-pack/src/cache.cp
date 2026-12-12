// Pack decode LRU caches, object LRU caches, and delta tree acceleration structure (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Ordering } from "gix-hash";
import { ObjectKind } from "gix-object";
import {
    Offset,
    PackId,
    PackList,
    PackError,
    PackErrorKind,
    InterruptFlag,
    ProgressCounter,
    metadataAllocLimit,
    compareObjectIds,
    dupBytes,
    freeBytes,
} from "./types.cp";

/// Telemetry counters for LRU caches (`gix_pack::cache::lru` / `cache::object`).
pub struct CacheStats {
    pub hits: u64,
    pub misses: u64,
    pub puts: u64,
    pub evictions: u64,
    pub mem_used: usize,
    pub mem_limit: usize,
    pub entry_count: usize,

    pub static fn zero(mem_limit: usize): CacheStats {
        return CacheStats{
            hits: 0,
            misses: 0,
            puts: 0,
            evictions: 0,
            mem_used: 0,
            mem_limit: mem_limit,
            entry_count: 0,
        };
    }

    pub fn hitRate(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) return 0.0;
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(total));
    }
}

/// Result returned when fetching a decoded pack entry from a `DecodeEntry` cache.
pub struct DecodeCacheHit {
    pub kind: ObjectKind,
    pub compressed_size: usize,
}

/// A cache that stores nothing and retrieves nothing (`gix_pack::cache::Never`).
pub struct NeverCache {
    pub dummy: u8,

    pub static fn new(): NeverCache {
        return NeverCache{ dummy: 0 };
    }

    pub fn put(*_, pack_id: PackId, offset: Offset, data: []const u8, kind: ObjectKind, compressed_size: usize) {
        * = pack_id;
        * = offset;
        * = data;
        * = kind;
        * = compressed_size;
    }

    pub fn get(*_, pack_id: PackId, offset: Offset, out: *PackList<u8>): DecodeCacheHit? {
        * = pack_id;
        * = offset;
        * = out;
        return null;
    }

    pub fn deinit(*_) {}
}

/// Internal entry stored inside `StaticLinkedListCache` and `MemoryCappedDecodeCache`.
struct DecodeEntrySlot {
    pack_id: PackId,
    offset: Offset,
    data: []u8,
    kind: ObjectKind,
    compressed_size: usize,
    last_used_tick: u64,

    static fn create(pack_id: PackId, offset: Offset, data: []const u8, kind: ObjectKind, compressed_size: usize, tick: u64): DecodeEntrySlot {
        return DecodeEntrySlot{
            pack_id: pack_id,
            offset: offset,
            data: dupBytes(data),
            kind: kind,
            compressed_size: compressed_size,
            last_used_tick: tick,
        };
    }

    fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// Fixed-size LRU cache for decoded pack entries (`gix_pack::cache::lru::StaticLinkedList`).
/// Best suited for small capacities (e.g. 64 entries) with an optional byte memory cap.
pub struct StaticLinkedListCache {
    entries: PackList<DecodeEntrySlot>,
    max_entries: usize,
    mem_used: usize,
    mem_limit: usize,
    tick: u64,
    pub stats: CacheStats,

    /// Create a cache holding at most `max_entries` items and at most `mem_limit` bytes.
    /// Passing `mem_limit == 0` disables the byte cap (mirrors upstream `StaticLinkedList::new(0)`).
    pub static fn new(max_entries: usize, mem_limit: usize): StaticLinkedListCache {
        const eff_entries = if (max_entries == 0) 64 else max_entries;
        const eff_limit = if (mem_limit == 0) std.math.maxInt(usize) else mem_limit;
        return StaticLinkedListCache{
            entries: PackList<DecodeEntrySlot>.initCapacity(eff_entries),
            max_entries: eff_entries,
            mem_used: 0,
            mem_limit: eff_limit,
            tick: 0,
            stats: CacheStats.zero(eff_limit),
        };
    }

    /// Default 64-entry, 96 MiB static LRU cache.
    pub static fn defaultCache(): StaticLinkedListCache {
        return StaticLinkedListCache.new(64, 96 * 1024 * 1024);
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len()) {
            if (p := _.entries.getPtr(i)) {
                p.deinit();
            }
            i += 1;
        }
        _.entries.deinit();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.len()) {
            if (p := _.entries.getPtr(i)) {
                p.deinit();
            }
            i += 1;
        }
        _.entries.clear();
        _.mem_used = 0;
        _.stats.mem_used = 0;
        _.stats.entry_count = 0;
    }

    pub fn len(): usize {
        return _.entries.len();
    }

    pub fn memoryUsed(): usize {
        return _.mem_used;
    }

    pub fn memoryLimit(): usize {
        return _.mem_limit;
    }

    fn evictLru(*_): bool {
        if (_.entries.len() == 0) return false;
        let lru_idx: usize = 0;
        let lru_tick: u64 = std.math.maxInt(u64);
        let i: usize = 0;
        while (i < _.entries.len()) {
            if (e := _.entries.get(i)) {
                if (e.last_used_tick < lru_tick) {
                    lru_tick = e.last_used_tick;
                    lru_idx = i;
                }
            }
            i += 1;
        }
        if (removed := _.entries.swapRemove(lru_idx)) {
            let rem = removed;
            if (_.mem_used >= rem.data.len) {
                _.mem_used -= rem.data.len;
            } else {
                _.mem_used = 0;
            }
            rem.deinit();
            _.stats.evictions += 1;
            _.stats.mem_used = _.mem_used;
            _.stats.entry_count = _.entries.len();
            return true;
        }
        return false;
    }

    pub fn put(*_, pack_id: PackId, offset: Offset, data: []const u8, kind: ObjectKind, compressed_size: usize) {
        _.stats.puts += 1;
        if (data.len > _.mem_limit) return;

        _.tick += 1;
        // Update existing entry in place if present
        let i: usize = 0;
        while (i < _.entries.len()) {
            if (p := _.entries.getPtr(i)) {
                if (p.pack_id == pack_id && p.offset == offset) {
                    if (_.mem_used >= p.data.len) {
                        _.mem_used -= p.data.len;
                    } else {
                        _.mem_used = 0;
                    }
                    freeBytes(p.data);
                    p.data = dupBytes(data);
                    p.kind = kind;
                    p.compressed_size = compressed_size;
                    p.last_used_tick = _.tick;
                    _.mem_used += data.len;
                    while (_.mem_used > _.mem_limit && _.entries.len() > 1) {
                        if (!_.evictLru()) break;
                    }
                    _.stats.mem_used = _.mem_used;
                    _.stats.entry_count = _.entries.len();
                    return;
                }
            }
            i += 1;
        }

        while (_.entries.len() >= _.max_entries || (_.mem_used + data.len > _.mem_limit && _.entries.len() > 0)) {
            if (!_.evictLru()) break;
        }
        if (_.mem_used + data.len > _.mem_limit) return;

        _.entries.push(DecodeEntrySlot.create(pack_id, offset, data, kind, compressed_size, _.tick));
        _.mem_used += data.len;
        _.stats.mem_used = _.mem_used;
        _.stats.entry_count = _.entries.len();
    }

    pub fn get(*_, pack_id: PackId, offset: Offset, out: *PackList<u8>): DecodeCacheHit? {
        let i: usize = 0;
        while (i < _.entries.len()) {
            if (p := _.entries.getPtr(i)) {
                if (p.pack_id == pack_id && p.offset == offset) {
                    _.tick += 1;
                    p.last_used_tick = _.tick;
                    out.clear();
                    out.pushSlice(p.data);
                    _.stats.hits += 1;
                    return DecodeCacheHit{ kind: p.kind, compressed_size: p.compressed_size };
                }
            }
            i += 1;
        }
        _.stats.misses += 1;
        return null;
    }
}

/// Hash-backed LRU cache with byte-budgeted eviction (`gix_pack::cache::lru::MemoryCappedHashmap`).
pub struct MemoryCappedDecodeCache {
    slots: PackList<DecodeEntrySlot>,
    mem_used: usize,
    mem_limit: usize,
    tick: u64,
    pub stats: CacheStats,

    pub static fn new(memory_cap_in_bytes: usize): MemoryCappedDecodeCache {
        const cap = if (memory_cap_in_bytes == 0) 1 else memory_cap_in_bytes;
        return MemoryCappedDecodeCache{
            slots: PackList<DecodeEntrySlot>.initCapacity(64),
            mem_used: 0,
            mem_limit: cap,
            tick: 0,
            stats: CacheStats.zero(cap),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (p := _.slots.getPtr(i)) {
                p.deinit();
            }
            i += 1;
        }
        _.slots.deinit();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (p := _.slots.getPtr(i)) {
                p.deinit();
            }
            i += 1;
        }
        _.slots.clear();
        _.mem_used = 0;
        _.stats.mem_used = 0;
        _.stats.entry_count = 0;
    }

    pub fn capacity(): usize {
        return _.mem_limit;
    }

    pub fn memoryUsed(): usize {
        return _.mem_used;
    }

    pub fn len(): usize {
        return _.slots.len();
    }

    fn evictOldest(*_): bool {
        if (_.slots.len() == 0) return false;
        let oldest_idx: usize = 0;
        let oldest_tick: u64 = std.math.maxInt(u64);
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (e := _.slots.get(i)) {
                if (e.last_used_tick < oldest_tick) {
                    oldest_tick = e.last_used_tick;
                    oldest_idx = i;
                }
            }
            i += 1;
        }
        if (removed := _.slots.swapRemove(oldest_idx)) {
            let rem = removed;
            if (_.mem_used >= rem.data.len) {
                _.mem_used -= rem.data.len;
            } else {
                _.mem_used = 0;
            }
            rem.deinit();
            _.stats.evictions += 1;
            _.stats.mem_used = _.mem_used;
            _.stats.entry_count = _.slots.len();
            return true;
        }
        return false;
    }

    pub fn put(*_, pack_id: PackId, offset: Offset, data: []const u8, kind: ObjectKind, compressed_size: usize) {
        _.stats.puts += 1;
        if (data.len > _.mem_limit) return;

        _.tick += 1;
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (p := _.slots.getPtr(i)) {
                if (p.pack_id == pack_id && p.offset == offset) {
                    if (_.mem_used >= p.data.len) {
                        _.mem_used -= p.data.len;
                    } else {
                        _.mem_used = 0;
                    }
                    freeBytes(p.data);
                    p.data = dupBytes(data);
                    p.kind = kind;
                    p.compressed_size = compressed_size;
                    p.last_used_tick = _.tick;
                    _.mem_used += data.len;
                    while (_.mem_used > _.mem_limit && _.slots.len() > 1) {
                        if (!_.evictOldest()) break;
                    }
                    _.stats.mem_used = _.mem_used;
                    _.stats.entry_count = _.slots.len();
                    return;
                }
            }
            i += 1;
        }

        while (_.mem_used + data.len > _.mem_limit && _.slots.len() > 0) {
            if (!_.evictOldest()) break;
        }
        if (_.mem_used + data.len > _.mem_limit) return;

        _.slots.push(DecodeEntrySlot.create(pack_id, offset, data, kind, compressed_size, _.tick));
        _.mem_used += data.len;
        _.stats.mem_used = _.mem_used;
        _.stats.entry_count = _.slots.len();
    }

    pub fn get(*_, pack_id: PackId, offset: Offset, out: *PackList<u8>): DecodeCacheHit? {
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (p := _.slots.getPtr(i)) {
                if (p.pack_id == pack_id && p.offset == offset) {
                    _.tick += 1;
                    p.last_used_tick = _.tick;
                    out.clear();
                    out.pushSlice(p.data);
                    _.stats.hits += 1;
                    return DecodeCacheHit{ kind: p.kind, compressed_size: p.compressed_size };
                }
            }
            i += 1;
        }
        _.stats.misses += 1;
        return null;
    }
}

/// Polymorphic pack entry decode cache dispatching to `Never`, `StaticLinkedList`, or `MemoryCapped`.
pub enum DecodeCacheMode {
    Never,
    StaticLinkedList,
    MemoryCapped,
}

/// Unified decode cache handle passed to `DataFile.decodeEntry`, `Bundle.findCached`, and `IndexFile.traverse`.
pub struct DecodeCache {
    pub mode: DecodeCacheMode,
    static_cache: StaticLinkedListCache,
    dynamic_cache: MemoryCappedDecodeCache,

    pub static fn never(): DecodeCache {
        return DecodeCache{
            mode: DecodeCacheMode.Never,
            static_cache: StaticLinkedListCache.new(1, 1),
            dynamic_cache: MemoryCappedDecodeCache.new(1),
        };
    }

    pub static fn staticLru(max_entries: usize, mem_limit: usize): DecodeCache {
        return DecodeCache{
            mode: DecodeCacheMode.StaticLinkedList,
            static_cache: StaticLinkedListCache.new(max_entries, mem_limit),
            dynamic_cache: MemoryCappedDecodeCache.new(1),
        };
    }

    pub static fn memoryCapped(mem_limit_bytes: usize): DecodeCache {
        return DecodeCache{
            mode: DecodeCacheMode.MemoryCapped,
            static_cache: StaticLinkedListCache.new(1, 1),
            dynamic_cache: MemoryCappedDecodeCache.new(mem_limit_bytes),
        };
    }

    pub fn deinit(*_) {
        _.static_cache.deinit();
        _.dynamic_cache.deinit();
    }

    pub fn put(*_, pack_id: PackId, offset: Offset, data: []const u8, kind: ObjectKind, compressed_size: usize) {
        if (_.mode == DecodeCacheMode.StaticLinkedList) {
            _.static_cache.put(pack_id, offset, data, kind, compressed_size);
        } else if (_.mode == DecodeCacheMode.MemoryCapped) {
            _.dynamic_cache.put(pack_id, offset, data, kind, compressed_size);
        }
    }

    pub fn get(*_, pack_id: PackId, offset: Offset, out: *PackList<u8>): DecodeCacheHit? {
        if (_.mode == DecodeCacheMode.StaticLinkedList) {
            return _.static_cache.get(pack_id, offset, out);
        } else if (_.mode == DecodeCacheMode.MemoryCapped) {
            return _.dynamic_cache.get(pack_id, offset, out);
        }
        return null;
    }

    pub fn stats(): CacheStats {
        if (_.mode == DecodeCacheMode.StaticLinkedList) return _.static_cache.stats;
        if (_.mode == DecodeCacheMode.MemoryCapped) return _.dynamic_cache.stats;
        return CacheStats.zero(0);
    }
}

// =============================================================================
// Full Object LRU Caches (`gix_pack::cache::object`)
// =============================================================================

/// Object cache that stores nothing (`gix_pack::cache::object::Never`).
pub struct NeverObjectCache {
    pub dummy: u8,

    pub static fn new(): NeverObjectCache {
        return NeverObjectCache{ dummy: 0 };
    }

    pub fn put(*_, id: ObjectId, kind: ObjectKind, data: []const u8) {
        * = id;
        * = kind;
        * = data;
    }

    pub fn get(*_, id: ObjectId, out: *PackList<u8>): ObjectKind? {
        * = id;
        * = out;
        return null;
    }

    pub fn deinit(*_) {}
}

struct ObjectCacheSlot {
    id: ObjectId,
    kind: ObjectKind,
    data: []u8,
    last_used_tick: u64,

    static fn create(id: ObjectId, kind: ObjectKind, data: []const u8, tick: u64): ObjectCacheSlot {
        return ObjectCacheSlot{
            id: id,
            kind: kind,
            data: dupBytes(data),
            last_used_tick: tick,
        };
    }

    fn weight(): usize {
        return _.data.len + _.id.kind().lenInBytes() + 32;
    }

    fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// OID-keyed byte-budgeted LRU object cache (`gix_pack::cache::object::MemoryCappedHashmap`).
pub struct MemoryCappedObjectCache {
    slots: PackList<ObjectCacheSlot>,
    mem_used: usize,
    mem_limit: usize,
    tick: u64,
    pub stats: CacheStats,

    pub static fn new(memory_cap_in_bytes: usize): MemoryCappedObjectCache {
        const cap = if (memory_cap_in_bytes == 0) 1 else memory_cap_in_bytes;
        return MemoryCappedObjectCache{
            slots: PackList<ObjectCacheSlot>.initCapacity(64),
            mem_used: 0,
            mem_limit: cap,
            tick: 0,
            stats: CacheStats.zero(cap),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (p := _.slots.getPtr(i)) {
                p.deinit();
            }
            i += 1;
        }
        _.slots.deinit();
    }

    pub fn capacity(): usize {
        return _.mem_limit;
    }

    pub fn memoryUsed(): usize {
        return _.mem_used;
    }

    pub fn len(): usize {
        return _.slots.len();
    }

    fn evictOldest(*_): bool {
        if (_.slots.len() == 0) return false;
        let oldest_idx: usize = 0;
        let oldest_tick: u64 = std.math.maxInt(u64);
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (e := _.slots.get(i)) {
                if (e.last_used_tick < oldest_tick) {
                    oldest_tick = e.last_used_tick;
                    oldest_idx = i;
                }
            }
            i += 1;
        }
        if (removed := _.slots.swapRemove(oldest_idx)) {
            let rem = removed;
            const w = rem.weight();
            if (_.mem_used >= w) {
                _.mem_used -= w;
            } else {
                _.mem_used = 0;
            }
            rem.deinit();
            _.stats.evictions += 1;
            _.stats.mem_used = _.mem_used;
            _.stats.entry_count = _.slots.len();
            return true;
        }
        return false;
    }

    pub fn put(*_, id: ObjectId, kind: ObjectKind, data: []const u8) {
        _.stats.puts += 1;
        const new_weight = data.len + id.kind().lenInBytes() + 32;
        if (new_weight > _.mem_limit) return;

        _.tick += 1;
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (p := _.slots.getPtr(i)) {
                if (p.id.eql(id)) {
                    const old_w = p.weight();
                    if (_.mem_used >= old_w) {
                        _.mem_used -= old_w;
                    } else {
                        _.mem_used = 0;
                    }
                    freeBytes(p.data);
                    p.data = dupBytes(data);
                    p.kind = kind;
                    p.last_used_tick = _.tick;
                    _.mem_used += p.weight();
                    while (_.mem_used > _.mem_limit && _.slots.len() > 1) {
                        if (!_.evictOldest()) break;
                    }
                    _.stats.mem_used = _.mem_used;
                    _.stats.entry_count = _.slots.len();
                    return;
                }
            }
            i += 1;
        }

        while (_.mem_used + new_weight > _.mem_limit && _.slots.len() > 0) {
            if (!_.evictOldest()) break;
        }
        if (_.mem_used + new_weight > _.mem_limit) return;

        _.slots.push(ObjectCacheSlot.create(id, kind, data, _.tick));
        _.mem_used += new_weight;
        _.stats.mem_used = _.mem_used;
        _.stats.entry_count = _.slots.len();
    }

    pub fn get(*_, id: ObjectId, out: *PackList<u8>): ObjectKind? {
        let i: usize = 0;
        while (i < _.slots.len()) {
            if (p := _.slots.getPtr(i)) {
                if (p.id.eql(id)) {
                    _.tick += 1;
                    p.last_used_tick = _.tick;
                    out.clear();
                    out.pushSlice(p.data);
                    _.stats.hits += 1;
                    return p.kind;
                }
            }
            i += 1;
        }
        _.stats.misses += 1;
        return null;
    }
}

// =============================================================================
// Delta Tree Acceleration Structure (`gix_pack::cache::delta::Tree`)
// =============================================================================

/// Identifies whether the last inserted node in `DeltaTree` was a root or a child.
pub enum DeltaTreeNodeKind {
    None,
    Root,
    Child,
}

/// An item stored inside `DeltaTree` representing either a base root or a delta child
/// in a packfile (`gix_pack::cache::delta::Item`).
pub struct DeltaTreeItem {
    /// Byte offset of this entry in the pack file.
    pub offset: Offset,
    /// Byte offset of the immediately following entry in the pack file (or `pack_end`).
    pub next_offset: Offset,
    /// Optional index entry ID or user metadata associated with this pack entry.
    pub index_entry_id: u32,
    /// Expected CRC32 if loaded from a `.idx` v2 file (0 if unknown).
    pub expected_crc32: u32,
    /// Indices into `DeltaTree.child_items` of delta entries that directly depend on this item.
    pub children: PackList<u32>,

    pub static fn init(offset: Offset, index_entry_id: u32, expected_crc32: u32): DeltaTreeItem {
        return DeltaTreeItem{
            offset: offset,
            next_offset: 0,
            index_entry_id: index_entry_id,
            expected_crc32: expected_crc32,
            children: PackList<u32>.init(),
        };
    }

    pub fn deinit(*_) {
        _.children.deinit();
    }

    pub fn entrySize(): u64 {
        if (_.next_offset <= _.offset) return 0;
        return _.next_offset - _.offset;
    }
}

/// Deferred parent-offset -> child-index link for forward-referencing delta entries.
pub struct FutureChildOffset {
    pub parent_offset: Offset,
    pub child_index: u32,
}

/// Bucket mapping a base `ObjectId` to indices in `DeltaTree.child_items` of REF_DELTA entries waiting on it.
pub struct RefDeltaBucket {
    pub base_id: ObjectId,
    pub child_indices: PackList<u32>,

    pub static fn init(base_id: ObjectId): RefDeltaBucket {
        return RefDeltaBucket{
            base_id: base_id,
            child_indices: PackList<u32>.init(),
        };
    }

    pub fn deinit(*_) {
        _.child_indices.deinit();
    }
}

/// Single step in a flattened DFS traversal order of a `DeltaTree`.
pub struct DeltaTraversalStep {
    /// `true` if `item_index` indexes `root_items`, `false` if it indexes `child_items`.
    pub is_root: bool,
    /// Index into `root_items` or `child_items`.
    pub item_index: u32,
    /// Depth in the delta chain (0 for root base objects, >= 1 for delta children).
    pub depth: u32,
    /// Parent step index in the traversal list (or `std.math.maxInt(u32)` for roots).
    pub parent_step: u32,
}

struct DeltaStackFrame {
    is_root: bool,
    item_index: u32,
    depth: u32,
    parent_step: u32,
}

/// Acceleration structure mapping pack base objects to their dependent delta chains
/// so that pack traversal decompresses every base object at most once (`gix_pack::cache::delta::Tree`).
pub struct DeltaTree {
    pub root_items: PackList<DeltaTreeItem>,
    pub child_items: PackList<DeltaTreeItem>,
    last_seen: DeltaTreeNodeKind,
    future_child_offsets: PackList<FutureChildOffset>,
    pub ref_child_buckets: PackList<RefDeltaBucket>,
    pub item_alloc_limit_bytes: usize?,

    pub static fn withCapacity(num_objects: usize, alloc_limit_bytes: usize?): DeltaTree {
        const half = num_objects / 2;
        return DeltaTree{
            root_items: PackList<DeltaTreeItem>.initCapacity(half),
            child_items: PackList<DeltaTreeItem>.initCapacity(half),
            last_seen: DeltaTreeNodeKind.None,
            future_child_offsets: PackList<FutureChildOffset>.init(),
            ref_child_buckets: PackList<RefDeltaBucket>.init(),
            item_alloc_limit_bytes: metadataAllocLimit(alloc_limit_bytes),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.root_items.len()) {
            if (p := _.root_items.getPtr(i)) p.deinit();
            i += 1;
        }
        _.root_items.deinit();

        i = 0;
        while (i < _.child_items.len()) {
            if (p := _.child_items.getPtr(i)) p.deinit();
            i += 1;
        }
        _.child_items.deinit();

        _.future_child_offsets.deinit();

        i = 0;
        while (i < _.ref_child_buckets.len()) {
            if (p := _.ref_child_buckets.getPtr(i)) p.deinit();
            i += 1;
        }
        _.ref_child_buckets.deinit();
    }

    pub fn numItems(): usize {
        return _.root_items.len() + _.child_items.len();
    }

    pub fn numRoots(): usize {
        return _.root_items.len();
    }

    pub fn numChildren(): usize {
        return _.child_items.len();
    }

    fn updatePreviousNextOffset(*_, offset: Offset): PackError {
        if (_.last_seen == DeltaTreeNodeKind.None) return PackError.ok();
        if (_.last_seen == DeltaTreeNodeKind.Root) {
            if (last := _.root_items.lastPtr()) {
                if (offset <= last.offset) {
                    return PackError.atOffset(PackErrorKind.CorruptEntry, "Pack offsets must strictly increment in DeltaTree", offset);
                }
                last.next_offset = offset;
            }
        } else {
            if (last := _.child_items.lastPtr()) {
                if (offset <= last.offset) {
                    return PackError.atOffset(PackErrorKind.CorruptEntry, "Pack offsets must strictly increment in DeltaTree", offset);
                }
                last.next_offset = offset;
            }
        }
        return PackError.ok();
    }

    /// Binary search `root_items` by pack offset.
    pub fn findRootByOffset(offset: Offset): usize? {
        let lo: usize = 0;
        let hi: usize = _.root_items.len();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.root_items.items.items[mid].offset;
            if (cur == offset) return mid;
            if (cur < offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Binary search `child_items` by pack offset.
    pub fn findChildByOffset(offset: Offset): usize? {
        let lo: usize = 0;
        let hi: usize = _.child_items.len();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.child_items.items.items[mid].offset;
            if (cur == offset) return mid;
            if (cur < offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Add a root (non-delta base) object at `offset`.
    pub fn addRoot(*_, offset: Offset, index_entry_id: u32, expected_crc32: u32): PackError {
        const err = _.updatePreviousNextOffset(offset);
        if (err.isErr()) return err;
        _.root_items.push(DeltaTreeItem.init(offset, index_entry_id, expected_crc32));
        _.last_seen = DeltaTreeNodeKind.Root;
        return PackError.ok();
    }

    /// Add a delta child at `offset` whose base is located at `base_offset` within the same pack.
    pub fn addChildByOffset(*_, offset: Offset, base_offset: Offset, index_entry_id: u32, expected_crc32: u32): PackError {
        const err = _.updatePreviousNextOffset(offset);
        if (err.isErr()) return err;

        const child_idx: u32 = @as(u32, @intCast(_.child_items.len()));
        _.child_items.push(DeltaTreeItem.init(offset, index_entry_id, expected_crc32));
        _.last_seen = DeltaTreeNodeKind.Child;

        if (r_idx := _.findRootByOffset(base_offset)) {
            if (parent := _.root_items.getPtr(r_idx)) {
                parent.children.push(child_idx);
            }
        } else if (c_idx := _.findChildByOffset(base_offset)) {
            if (parent := _.child_items.getPtr(c_idx)) {
                parent.children.push(child_idx);
            }
        } else {
            _.future_child_offsets.push(FutureChildOffset{
                parent_offset: base_offset,
                child_index: child_idx,
            });
        }
        return PackError.ok();
    }

    /// Add a REF_DELTA child at `offset` whose base OID is not yet resolved to an in-pack offset
    /// (e.g. thin-pack external base or forward reference).
    pub fn addChildByRef(*_, offset: Offset, base_id: ObjectId, index_entry_id: u32, expected_crc32: u32): PackError {
        const err = _.updatePreviousNextOffset(offset);
        if (err.isErr()) return err;

        const child_idx: u32 = @as(u32, @intCast(_.child_items.len()));
        _.child_items.push(DeltaTreeItem.init(offset, index_entry_id, expected_crc32));
        _.last_seen = DeltaTreeNodeKind.Child;

        let i: usize = 0;
        while (i < _.ref_child_buckets.len()) {
            if (bucket := _.ref_child_buckets.getPtr(i)) {
                if (bucket.base_id.eql(base_id)) {
                    bucket.child_indices.push(child_idx);
                    return PackError.ok();
                }
            }
            i += 1;
        }
        let b = RefDeltaBucket.init(base_id);
        b.child_indices.push(child_idx);
        _.ref_child_buckets.push(b);
        return PackError.ok();
    }

    /// Finalize the tree by setting `next_offset = pack_entries_end` on the final item
    /// and resolving all deferred `future_child_offsets`.
    pub fn finish(*_, pack_entries_end: Offset): PackError {
        const err = _.updatePreviousNextOffset(pack_entries_end);
        if (err.isErr()) return err;

        let i: usize = 0;
        while (i < _.future_child_offsets.len()) {
            if (f := _.future_child_offsets.get(i)) {
                if (r_idx := _.findRootByOffset(f.parent_offset)) {
                    if (parent := _.root_items.getPtr(r_idx)) {
                        parent.children.push(f.child_index);
                    }
                } else if (c_idx := _.findChildByOffset(f.parent_offset)) {
                    if (parent := _.child_items.getPtr(c_idx)) {
                        parent.children.push(f.child_index);
                    }
                } else {
                    return PackError.atOffset(
                        PackErrorKind.DeltaBaseNotFound,
                        "DeltaTree could not resolve deferred base offset in pack",
                        f.parent_offset,
                    );
                }
            }
            i += 1;
        }
        _.future_child_offsets.clear();
        return PackError.ok();
    }

    /// Produce a deterministic depth-first traversal schedule starting from all roots.
    /// Every child appears strictly after its parent, enabling single-pass base reuse.
    pub fn buildTraversalSchedule(out: *PackList<DeltaTraversalStep>): PackError {
        out.clear();
        let stack = PackList<DeltaStackFrame>.init();
        defer stack.deinit();

        let ri: usize = 0;
        while (ri < _.root_items.len()) {
            stack.push(DeltaStackFrame{
                is_root: true,
                item_index: @as(u32, @intCast(ri)),
                depth: 0,
                parent_step: std.math.maxInt(u32),
            });
            while (frame := stack.pop()) {
                if (frame.depth > 512) {
                    return PackError.fail(PackErrorKind.DeltaDepthExceeded, "DeltaTree cycle or depth > 512 detected");
                }
                const step_idx: u32 = @as(u32, @intCast(out.len()));
                out.push(DeltaTraversalStep{
                    is_root: frame.is_root,
                    item_index: frame.item_index,
                    depth: frame.depth,
                    parent_step: frame.parent_step,
                });
                const children_slice: []const u32 = if (frame.is_root)
                    _.root_items.items.items[@as(usize, frame.item_index)].children.asSlice()
                else
                    _.child_items.items.items[@as(usize, frame.item_index)].children.asSlice();

                // Push children in reverse order so first child is popped first
                let ci = children_slice.len;
                while (ci > 0) {
                    ci -= 1;
                    stack.push(DeltaStackFrame{
                        is_root: false,
                        item_index: children_slice[ci],
                        depth: frame.depth + 1,
                        parent_step: step_idx,
                    });
                }
            }
            ri += 1;
        }
        return PackError.ok();
    }
}
