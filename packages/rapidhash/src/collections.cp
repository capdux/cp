// RapidHashMap and RapidHashSet collections backed by RapidHasher.
// 1:1 port of `rapidhash/src/collections.rs` (`RapidHashMap`, `RapidHashSet`, `HashMapExt`, `HashSetExt`).

const std = @import("std");
import { CpVec } from "cap:col";
import { SeedableState } from "./hasher.cp";

/// Entry state for open-addressed linear-probing `RapidHashMap` / `RapidHashSet`.
enum SlotState {
    Empty,
    Occupied,
    Tombstone,
}

/// Slot storing a string-keyed value in `RapidHashMap<V>`.
struct MapSlot<V> {
    state: SlotState = SlotState.Empty;
    hash: u64 = 0;
    key: []const u8 = "";
    value: V = undefined;
}

/// Slot storing a `u64`-keyed value in `RapidHashMapU64<V>`.
struct U64MapSlot<V> {
    state: SlotState = SlotState.Empty;
    hash: u64 = 0;
    key: u64 = 0;
    value: V = undefined;
}

/// Fast Rapidhash-backed open-addressed string map mirroring `RapidHashMap<String, V>` + `HashMapExt`.
pub struct RapidHashMap<V> {
    pub slots: CpVec<MapSlot<V> > = CpVec<MapSlot<V> >.new();
    pub count: usize = 0;
    pub tombstones: usize = 0;
    pub hasher_state: SeedableState = SeedableState.fixedFast();

    /// Create a new empty `RapidHashMap` (`HashMapExt::new`).
    pub static fn init(allocator: std.mem.Allocator): RapidHashMap<V> {
        * = allocator;
        return RapidHashMap<V> {
            slots: CpVec<MapSlot<V> >.new(),
            count: 0,
            tombstones: 0,
            hasher_state: SeedableState.fixedFast(),
        };
    }

    /// Create a new `RapidHashMap` with a custom `SeedableState`.
    pub static fn withHasher(state: SeedableState): RapidHashMap<V> {
        return RapidHashMap<V> {
            slots: CpVec<MapSlot<V> >.new(),
            count: 0,
            tombstones: 0,
            hasher_state: state,
        };
    }

    /// Create a new `RapidHashMap` pre-allocated for at least `cap` entries (`HashMapExt::with_capacity`).
    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): RapidHashMap<V> {
        let m = RapidHashMap<V>.init(allocator);
        if (cap > 0) {
            m.growTo(nextPowerOfTwo(cap * 2));
        }
        return m;
    }

    pub fn deinit(*_) {
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn capacity(): usize {
        return _.slots.len;
    }

    fn growTo(*_, new_cap: usize) {
        const cap = if (new_cap < 16) @as(usize, 16) else new_cap;
        let new_slots = CpVec<MapSlot<V> >.new();
        let i: usize = 0;
        while (i < cap) {
            new_slots.push(MapSlot<V> {
                state: SlotState.Empty,
                hash: 0,
                key: "",
                value: undefined,
            });
            i += 1;
        }

        const mask = cap - 1;
        const old_slice = _.slots.asSlice();
        let new_slice = new_slots.asMutSlice();
        let old_i: usize = 0;
        while (old_i < old_slice.len) {
            if (old_slice[old_i].state == SlotState.Occupied) {
                let idx = @as(usize, @truncate(old_slice[old_i].hash)) & mask;
                while (new_slice[idx].state == SlotState.Occupied) {
                    idx = (idx + 1) & mask;
                }
                new_slice[idx] = old_slice[old_i];
            }
            old_i += 1;
        }

        _.slots.deinit();
        _.slots = new_slots;
        _.tombstones = 0;
    }

    /// Insert or update `key -> val`, returning `true` if `key` was newly inserted.
    pub fn insert(*_, key: []const u8, val: V): bool {
        if (_.slots.len == 0 || (_.count + _.tombstones + 1) * 10 >= _.slots.len * 7) {
            const target = if (_.slots.len == 0) @as(usize, 16) else _.slots.len * 2;
            _.growTo(target);
        }

        const h = _.hasher_state.hashBytes(key);
        const mask = _.slots.len - 1;
        let slice = _.slots.asMutSlice();
        let idx = @as(usize, @truncate(h)) & mask;
        let first_tombstone: usize? = null;

        while (true) {
            const st = slice[idx].state;
            if (st == SlotState.Empty) {
                const target_idx = if (first_tombstone != null) first_tombstone.? else idx;
                if (first_tombstone != null) {
                    _.tombstones -= 1;
                }
                slice[target_idx].state = SlotState.Occupied;
                slice[target_idx].hash = h;
                slice[target_idx].key = key;
                slice[target_idx].value = val;
                _.count += 1;
                return true;
            }
            if (st == SlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (slice[idx].hash == h && std.mem.eql(u8, slice[idx].key, key)) {
                slice[idx].value = val;
                return false;
            }
            idx = (idx + 1) & mask;
        }
    }

    /// Look up `key` and return its value if present.
    pub fn get(key: []const u8): V? {
        if (_.slots.len == 0 || _.count == 0) return null;
        const h = _.hasher_state.hashBytes(key);
        const slice = _.slots.asSlice();
        const mask = slice.len - 1;
        let idx = @as(usize, @truncate(h)) & mask;
        let probes: usize = 0;

        while (probes < slice.len) {
            const st = slice[idx].state;
            if (st == SlotState.Empty) return null;
            if (st == SlotState.Occupied && slice[idx].hash == h && std.mem.eql(u8, slice[idx].key, key)) {
                return slice[idx].value;
            }
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return null;
    }

    /// Returns `true` if `key` is present in the map.
    pub fn containsKey(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Remove `key` and return its previous value if present.
    pub fn remove(*_, key: []const u8): V? {
        if (_.slots.len == 0 || _.count == 0) return null;
        const h = _.hasher_state.hashBytes(key);
        let slice = _.slots.asMutSlice();
        const mask = slice.len - 1;
        let idx = @as(usize, @truncate(h)) & mask;
        let probes: usize = 0;

        while (probes < slice.len) {
            const st = slice[idx].state;
            if (st == SlotState.Empty) return null;
            if (st == SlotState.Occupied && slice[idx].hash == h && std.mem.eql(u8, slice[idx].key, key)) {
                const old_val = slice[idx].value;
                slice[idx].state = SlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                return old_val;
            }
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return null;
    }

    /// Clear all entries without freeing capacity.
    pub fn clear(*_) {
        let slice = _.slots.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) {
            slice[i].state = SlotState.Empty;
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
    }
}

/// Fast Rapidhash-backed string set mirroring `RapidHashSet<String>` + `HashSetExt`.
pub struct RapidHashSet {
    pub inner: RapidHashMap<u8>;

    pub static fn init(allocator: std.mem.Allocator): RapidHashSet {
        return RapidHashSet { inner: RapidHashMap<u8>.init(allocator) };
    }

    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): RapidHashSet {
        return RapidHashSet { inner: RapidHashMap<u8>.withCapacity(allocator, cap) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn insert(*_, key: []const u8): bool {
        return _.inner.insert(key, 1);
    }

    pub fn contains(key: []const u8): bool {
        return _.inner.containsKey(key);
    }

    pub fn remove(*_, key: []const u8): bool {
        return _.inner.remove(key) != null;
    }

    pub fn clear(*_) {
        _.inner.clear();
    }
}

/// Fast Rapidhash-backed integer-keyed map mirroring `RapidHashMap<u64, V>` + `HashMapExt`.
pub struct RapidHashMapU64<V> {
    pub slots: CpVec<U64MapSlot<V> > = CpVec<U64MapSlot<V> >.new();
    pub count: usize = 0;
    pub tombstones: usize = 0;
    pub hasher_state: SeedableState = SeedableState.fixedFast();

    pub static fn init(): RapidHashMapU64<V> {
        return RapidHashMapU64<V> {
            slots: CpVec<U64MapSlot<V> >.new(),
            count: 0,
            tombstones: 0,
            hasher_state: SeedableState.fixedFast(),
        };
    }

    pub static fn withHasher(state: SeedableState): RapidHashMapU64<V> {
        return RapidHashMapU64<V> {
            slots: CpVec<U64MapSlot<V> >.new(),
            count: 0,
            tombstones: 0,
            hasher_state: state,
        };
    }

    pub static fn withCapacity(cap: usize): RapidHashMapU64<V> {
        let m = RapidHashMapU64<V>.new();
        if (cap > 0) {
            m.growTo(nextPowerOfTwo(cap * 2));
        }
        return m;
    }

    pub fn deinit(*_) {
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn capacity(): usize {
        return _.slots.len;
    }

    fn growTo(*_, new_cap: usize) {
        const cap = if (new_cap < 16) @as(usize, 16) else new_cap;
        let new_slots = CpVec<U64MapSlot<V> >.new();
        let i: usize = 0;
        while (i < cap) {
            new_slots.push(U64MapSlot<V> {
                state: SlotState.Empty,
                hash: 0,
                key: 0,
                value: undefined,
            });
            i += 1;
        }

        const mask = cap - 1;
        const old_slice = _.slots.asSlice();
        let new_slice = new_slots.asMutSlice();
        let old_i: usize = 0;
        while (old_i < old_slice.len) {
            if (old_slice[old_i].state == SlotState.Occupied) {
                let idx = @as(usize, @truncate(old_slice[old_i].hash)) & mask;
                while (new_slice[idx].state == SlotState.Occupied) {
                    idx = (idx + 1) & mask;
                }
                new_slice[idx] = old_slice[old_i];
            }
            old_i += 1;
        }

        _.slots.deinit();
        _.slots = new_slots;
        _.tombstones = 0;
    }

    pub fn insert(*_, key: u64, val: V): bool {
        if (_.slots.len == 0 || (_.count + _.tombstones + 1) * 10 >= _.slots.len * 7) {
            const target = if (_.slots.len == 0) @as(usize, 16) else _.slots.len * 2;
            _.growTo(target);
        }

        const h = _.hasher_state.hashU64(key);
        const mask = _.slots.len - 1;
        let slice = _.slots.asMutSlice();
        let idx = @as(usize, @truncate(h)) & mask;
        let first_tombstone: usize? = null;

        while (true) {
            const st = slice[idx].state;
            if (st == SlotState.Empty) {
                const target_idx = if (first_tombstone != null) first_tombstone.? else idx;
                if (first_tombstone != null) {
                    _.tombstones -= 1;
                }
                slice[target_idx].state = SlotState.Occupied;
                slice[target_idx].hash = h;
                slice[target_idx].key = key;
                slice[target_idx].value = val;
                _.count += 1;
                return true;
            }
            if (st == SlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (slice[idx].key == key) {
                slice[idx].value = val;
                return false;
            }
            idx = (idx + 1) & mask;
        }
    }

    pub fn get(key: u64): V? {
        if (_.slots.len == 0 || _.count == 0) return null;
        const h = _.hasher_state.hashU64(key);
        const slice = _.slots.asSlice();
        const mask = slice.len - 1;
        let idx = @as(usize, @truncate(h)) & mask;
        let probes: usize = 0;

        while (probes < slice.len) {
            const st = slice[idx].state;
            if (st == SlotState.Empty) return null;
            if (st == SlotState.Occupied && slice[idx].key == key) {
                return slice[idx].value;
            }
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return null;
    }

    pub fn containsKey(key: u64): bool {
        return _.get(key) != null;
    }

    pub fn remove(*_, key: u64): V? {
        if (_.slots.len == 0 || _.count == 0) return null;
        const h = _.hasher_state.hashU64(key);
        let slice = _.slots.asMutSlice();
        const mask = slice.len - 1;
        let idx = @as(usize, @truncate(h)) & mask;
        let probes: usize = 0;

        while (probes < slice.len) {
            const st = slice[idx].state;
            if (st == SlotState.Empty) return null;
            if (st == SlotState.Occupied && slice[idx].key == key) {
                const old_val = slice[idx].value;
                slice[idx].state = SlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                return old_val;
            }
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return null;
    }

    pub fn clear(*_) {
        let slice = _.slots.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) {
            slice[i].state = SlotState.Empty;
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
    }
}

/// Fast Rapidhash-backed integer set mirroring `RapidHashSet<u64>` + `HashSetExt`.
pub struct RapidHashSetU64 {
    pub inner: RapidHashMapU64<u8>;

    pub static fn init(): RapidHashSetU64 {
        return RapidHashSetU64 { inner: RapidHashMapU64<u8>.new() };
    }

    pub static fn withCapacity(cap: usize): RapidHashSetU64 {
        return RapidHashSetU64 { inner: RapidHashMapU64<u8>.withCapacity(cap) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn insert(*_, key: u64): bool {
        return _.inner.insert(key, 1);
    }

    pub fn contains(key: u64): bool {
        return _.inner.containsKey(key);
    }

    pub fn remove(*_, key: u64): bool {
        return _.inner.remove(key) != null;
    }

    pub fn clear(*_) {
        _.inner.clear();
    }
}

fn nextPowerOfTwo(n: usize): usize {
    let p: usize = 16;
    while (p < n) {
        p *= 2;
    }
    return p;
}
