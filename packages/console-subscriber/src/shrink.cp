// Periodic memory shrinking containers for console-subscriber (src/aggregator/shrink.rs).

const std = @import("std");

/// Default minimum interval between shrink operations (60 seconds in nanoseconds).
pub const DEFAULT_SHRINK_INTERVAL_NS: u64 = 60 * 1_000_000_000;

/// Default minimum wasted capacity in bytes before shrinking (4 KiB).
pub const DEFAULT_MIN_SIZE_BYTES: usize = 4096;

/// Policy governing when a container should release unused heap capacity.
pub struct ShrinkPolicy {
    last_shrunk_ns: u64 = 0,
    shrink_interval_ns: u64 = DEFAULT_SHRINK_INTERVAL_NS,
    min_size_bytes: usize = DEFAULT_MIN_SIZE_BYTES,
    shrink_count: u64 = 0,

    pub static fn init(): ShrinkPolicy {
        return ShrinkPolicy{};
    }

    pub static fn withParams(interval_ns: u64, min_size_bytes: usize): ShrinkPolicy {
        return ShrinkPolicy{
            last_shrunk_ns: 0,
            shrink_interval_ns: interval_ns,
            min_size_bytes: min_size_bytes,
            shrink_count: 0,
        };
    }

    /// Determine whether a container of `len` elements and `capacity` slots
    /// (with `elem_size` bytes per element) should shrink at timestamp `now_ns`.
    pub fn shouldShrink(now_ns: u64, len: usize, capacity: usize, elem_size: usize): bool {
        if (capacity <= len) return false;
        if (now_ns < _.last_shrunk_ns) return false;
        if (now_ns - _.last_shrunk_ns < _.shrink_interval_ns) return false;
        const wasted_bytes = (capacity - len) * elem_size;
        if (wasted_bytes < _.min_size_bytes) return false;
        // Shrink when occupancy drops below half of capacity
        return len * 2 <= capacity;
    }

    pub fn recordShrink(*_, now_ns: u64) {
        _.last_shrunk_ns = now_ns;
        _.shrink_count += 1;
    }

    pub fn shrinkCount(): u64 {
        return _.shrink_count;
    }
}

/// Generic key-value entry stored inside `ShrinkIdTable`.
pub struct ShrinkIdEntry {
    id: u64 = 0,
    dirty: bool = true,
    closed_at_ns: u64? = null,
    payload_index: usize = 0,
}

/// Self-shrinking vector of `u64` IDs with periodic excess-capacity release.
pub struct ShrinkVec {
    items_list: std.ArrayList(u64) = std.ArrayList(u64).empty,
    policy: ShrinkPolicy = ShrinkPolicy.init(),

    pub static fn init(): ShrinkVec {
        return ShrinkVec{};
    }

    pub static fn withPolicy(policy: ShrinkPolicy): ShrinkVec {
        return ShrinkVec{ policy: policy };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.items_list.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, value: u64): !void {
        _.items_list.append(alloc, value)?;
    }

    pub fn len(): usize {
        return _.items_list.items.len;
    }

    pub fn capacity(): usize {
        return _.items_list.capacity;
    }

    pub fn items(): []const u64 {
        return _.items_list.items;
    }

    pub fn clear(*_) {
        _.items_list.clearRetainingCapacity();
    }

    /// Attempt to shrink excess heap capacity according to the configured policy.
    /// Returns `true` if a shrink occurred.
    pub fn tryShrink(*_, alloc: std.mem.Allocator, now_ns: u64): bool {
        if (_.policy.shouldShrink(now_ns, _.items_list.items.len, _.items_list.capacity, @sizeOf(u64))) {
            _.items_list.shrinkAndFree(alloc, _.items_list.items.len);
            _.policy.recordShrink(now_ns);
            return true;
        }
        return false;
    }

    /// Retain only elements satisfying `pred` and attempt to shrink afterward.
    pub fn retainAndShrink(*_, alloc: std.mem.Allocator, now_ns: u64, pred: *const fn (u64) bool): usize {
        let write_idx: usize = 0;
        let removed: usize = 0;
        for (i of 0.._.items_list.items.len) {
            const v = _.items_list.items[i];
            if (pred(v)) {
                _.items_list.items[write_idx] = v;
                write_idx += 1;
            } else {
                removed += 1;
            }
        }
        _.items_list.items.len = write_idx;
        * = _.tryShrink(alloc, now_ns);
        return removed;
    }
}

/// Self-shrinking map from `u64` entity IDs to `u64` values/indices,
/// mirroring `ShrinkMap<K, V>` in upstream `console-subscriber`.
pub struct ShrinkMapEntry {
    key: u64 = 0,
    value: u64 = 0,
}

pub struct ShrinkMap {
    entries: std.ArrayList(ShrinkMapEntry) = std.ArrayList(ShrinkMapEntry).empty,
    policy: ShrinkPolicy = ShrinkPolicy.init(),

    pub static fn init(): ShrinkMap {
        return ShrinkMap{};
    }

    pub static fn withPolicy(policy: ShrinkPolicy): ShrinkMap {
        return ShrinkMap{ policy: policy };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn get(key: u64): u64? {
        for (e of _.entries.items) {
            if (e.key == key) return e.value;
        }
        return null;
    }

    pub fn contains(key: u64): bool {
        return _.get(key) != null;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, key: u64, value: u64): u64?! {
        for (*e of _.entries.items) {
            if (e.key == key) {
                const prev = e.value;
                e.value = value;
                return prev;
            }
        }
        _.entries.append(alloc, ShrinkMapEntry{ key: key, value: value })?;
        return null;
    }

    pub fn remove(*_, key: u64): u64? {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].key == key) {
                const removed = _.entries.swapRemove(i);
                return removed.value;
            }
        }
        return null;
    }

    pub fn tryShrink(*_, alloc: std.mem.Allocator, now_ns: u64): bool {
        if (_.policy.shouldShrink(now_ns, _.entries.items.len, _.entries.capacity, @sizeOf(ShrinkMapEntry))) {
            _.entries.shrinkAndFree(alloc, _.entries.items.len);
            _.policy.recordShrink(now_ns);
            return true;
        }
        return false;
    }
}
