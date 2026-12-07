// Fixed-capacity stack-allocated linear-search map (`Map(K, V, N)`).
// Ported 1:1 from Rust `micromap` 0.3.0 (`src/map.rs`, `ctors.rs`, `methods.rs`,
// `eq.rs`, `clone.rs`, `index.rs`, `from.rs`, `debug.rs`, `display.rs`, `serialization.rs`).

const std = @import("std");
import {
    KeyValue,
    KeyValueMut,
    KeyValueRef,
    MicroMapError,
    appendDebugValue,
    appendDisplayValue,
    appendEscapedQuoted,
    keyEql,
    valEql,
} from "./common.cp";
import {
    MapDrainIter,
    MapIntoIter,
    MapIntoKeysIter,
    MapIntoValuesIter,
    MapIter,
    MapIterMut,
    MapKeysIter,
    MapValuesIter,
    MapValuesMutIter,
} from "./map_iter.cp";
import { MapEntry, OccupiedEntry, VacantEntry } from "./map_entry.cp";

/// A fast, stack-allocated, fixed-capacity key-value map using linear search.
/// Requires zero heap allocations and no hash function — ideal for small maps (`N <= 64`).
/// Mirrors Rust `micromap::Map<K, V, N>`.
pub fn Map(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    const Ref = KeyValueRef(K, V);
    const MutRef = KeyValueMut(K, V);
    const EntryT = MapEntry(K, V, N);
    const OccT = OccupiedEntry(K, V, N);
    const VacT = VacantEntry(K, V, N);

    return struct {
        const Self = @This();

        pairs: [N]Pair,
        count: usize,

        /// Creates a new empty `Map(K, V, N)`.
        pub static fn new(): Self {
            return Self{
                pairs: undefined,
                count: 0,
            };
        }

        /// Creates a new empty `Map(K, V, N)` (`Default` trait equivalent).
        pub static fn default(): Self {
            return Self.new();
        }

        /// Builds a `Map(K, V, N)` from a fixed-size array of `KeyValue(K, V)` pairs.
        /// Mirrors `impl<K, V, const N: usize> From<[(K, V); N]> for Map<K, V, N>`.
        pub static fn fromArray(comptime M: usize, items: [M]Pair): Self {
            let m = Self.new();
            for (pair of items) {
                * = m.insert(pair.key, pair.value);
            }
            return m;
        }

        /// Builds a `Map(K, V, N)` from a slice of `KeyValue(K, V)` pairs, asserting capacity.
        pub static fn fromSlice(items: []const Pair): Self {
            let m = Self.new();
            for (pair of items) {
                * = m.insert(pair.key, pair.value);
            }
            return m;
        }

        /// Builds a `Map(K, V, N)` from a slice, returning `CapacityExceeded` if unique keys exceed `N`.
        pub static fn fromSliceChecked(items: []const Pair): MicroMapError!Self {
            let m = Self.new();
            for (pair of items) {
                * = try m.insertChecked(pair.key, pair.value);
            }
            return m;
        }

        /// Returns a value copy of this map (`Clone` trait equivalent).
        pub fn clone(): Self {
            let out = Self.new();
            for (i of 0.._.count) {
                out.pairs[i] = _.pairs[i];
            }
            out.count = _.count;
            return out;
        }

        /// Returns the number of key-value pairs stored in the map.
        pub fn len(): usize {
            return _.count;
        }

        /// Returns the compile-time fixed capacity `N` of the map.
        pub fn capacity(): usize {
            * = _;
            return N;
        }

        /// Returns `true` if the map contains no entries.
        pub fn isEmpty(): bool {
            return _.count == 0;
        }

        /// Returns `true` if the map has reached its fixed capacity `N`.
        pub fn isFull(): bool {
            return _.count == N;
        }

        /// Returns how many additional unique keys can still be inserted.
        pub fn remainingCapacity(): usize {
            return N - _.count;
        }

        /// Removes all key-value pairs from the map.
        pub fn clear(*_) {
            _.count = 0;
        }

        /// Returns the active slice of stored `KeyValue(K, V)` pairs.
        pub fn asSlice(): []const Pair {
            return _.pairs[0.._.count];
        }

        /// Returns a mutable slice of stored `KeyValue(K, V)` pairs.
        pub fn asMutSlice(*_): []Pair {
            return _.pairs[0.._.count];
        }

        /// Linearly searches for `k` and returns its slot index, or `null` if absent.
        pub fn findIndex(k: K): usize? {
            for (i of 0.._.count) {
                if (keyEql(K, _.pairs[i].key, k)) {
                    return i;
                }
            }
            return null;
        }

        /// Returns `true` if the map contains a value for the specified key `k`.
        pub fn containsKey(k: K): bool {
            return _.findIndex(k) != null;
        }

        /// Returns an immutable pointer to the value corresponding to key `k`, or `null`.
        pub fn get(k: K): (*const V)? {
            if (idx := _.findIndex(k)) {
                return &_.pairs[idx].value;
            }
            return null;
        }

        /// Returns a copy of the value corresponding to key `k`, or `null`.
        pub fn getVal(k: K): V? {
            if (idx := _.findIndex(k)) {
                return _.pairs[idx].value;
            }
            return null;
        }

        /// Returns a mutable pointer to the value corresponding to key `k`, or `null`.
        pub fn getMut(*_, k: K): (*V)? {
            if (idx := _.findIndex(k)) {
                return &_.pairs[idx].value;
            }
            return null;
        }

        /// Returns an immutable `(&K, &V)` reference pair for key `k`, or `null`.
        pub fn getKeyValue(k: K): Ref? {
            if (idx := _.findIndex(k)) {
                return Ref{
                    key: &_.pairs[idx].key,
                    value: &_.pairs[idx].value,
                };
            }
            return null;
        }

        /// Returns a `(&K, &mut V)` pair for key `k`, or `null`.
        pub fn getKeyValueMut(*_, k: K): MutRef? {
            if (idx := _.findIndex(k)) {
                return MutRef{
                    key: &_.pairs[idx].key,
                    value: &_.pairs[idx].value,
                };
            }
            return null;
        }

        /// Indexing operator equivalent: returns pointer to value for `k` or `KeyNotFound`.
        pub fn at(k: K): MicroMapError!*const V {
            if (idx := _.findIndex(k)) {
                return &_.pairs[idx].value;
            }
            return MicroMapError.KeyNotFound;
        }

        /// Mutable indexing operator equivalent: returns mutable pointer for `k` or `KeyNotFound`.
        pub fn atMut(*_, k: K): MicroMapError!*V {
            if (idx := _.findIndex(k)) {
                return &_.pairs[idx].value;
            }
            return MicroMapError.KeyNotFound;
        }

        /// Attempts to get mutable references to `J` values in the map at once.
        /// Returns `DuplicateDisjointKey` if any two keys in `ks` are equal.
        /// Mirrors Rust `Map::get_disjoint_mut`.
        pub fn getDisjointMut(*_, comptime J: usize, ks: [J]K): MicroMapError![J]((*V)?) {
            // Check all pairs for duplicate keys first.
            for (i of 0..J) {
                for (j of (i + 1)..J) {
                    if (keyEql(K, ks[i], ks[j])) {
                        return MicroMapError.DuplicateDisjointKey;
                    }
                }
            }
            return _.getDisjointUncheckedMut(J, ks);
        }

        /// Unchecked variant of `getDisjointMut` (caller guarantees all keys in `ks` are distinct).
        pub fn getDisjointUncheckedMut(*_, comptime J: usize, ks: [J]K): [J]((*V)?) {
            let out: [J]((*V)?) = undefined;
            for (i of 0..J) {
                if (idx := _.findIndex(ks[i])) {
                    out[i] = &_.pairs[idx].value;
                } else {
                    out[i] = null;
                }
            }
            return out;
        }

        /// Attempts to get immutable references to `J` values at once, rejecting duplicate keys.
        pub fn getDisjoint(comptime J: usize, ks: [J]K): MicroMapError![J]((*const V)?) {
            for (i of 0..J) {
                for (j of (i + 1)..J) {
                    if (keyEql(K, ks[i], ks[j])) {
                        return MicroMapError.DuplicateDisjointKey;
                    }
                }
            }
            return _.getDisjointUnchecked(J, ks);
        }

        /// Unchecked immutable multi-key lookup.
        pub fn getDisjointUnchecked(comptime J: usize, ks: [J]K): [J]((*const V)?) {
            let out: [J]((*const V)?) = undefined;
            for (i of 0..J) {
                if (idx := _.findIndex(ks[i])) {
                    out[i] = &_.pairs[idx].value;
                } else {
                    out[i] = null;
                }
            }
            return out;
        }

        /// Gets a mutable pointer to the value for `k`, inserting `default_val` if absent.
        pub fn getOrInsert(*_, k: K, default_val: V): MicroMapError!*V {
            if (idx := _.findIndex(k)) {
                return &_.pairs[idx].value;
            }
            if (_.count >= N) {
                return MicroMapError.CapacityExceeded;
            }
            const pos = _.count;
            _.pairs[pos] = Pair{ key: k, value: default_val };
            _.count += 1;
            return &_.pairs[pos].value;
        }

        /// Gets a mutable pointer to the value for `k`, computing it lazily via `factory()` if absent.
        pub fn getOrInsertWith(*_, k: K, factory: fn() V): MicroMapError!*V {
            if (idx := _.findIndex(k)) {
                return &_.pairs[idx].value;
            }
            if (_.count >= N) {
                return MicroMapError.CapacityExceeded;
            }
            const pos = _.count;
            _.pairs[pos] = Pair{ key: k, value: factory() };
            _.count += 1;
            return &_.pairs[pos].value;
        }

        /// Swaps the values stored under keys `k1` and `k2` if both exist; returns `true` if swapped.
        pub fn swapValues(*_, k1: K, k2: K): bool {
            const idx1 = _.findIndex(k1) ?? return false;
            const idx2 = _.findIndex(k2) ?? return false;
            if (idx1 != idx2) {
                const tmp = _.pairs[idx1].value;
                _.pairs[idx1].value = _.pairs[idx2].value;
                _.pairs[idx2].value = tmp;
            }
            return true;
        }

        /// Renames `old_key` to `new_key` in place if `old_key` exists and `new_key` does not.
        /// Returns `true` if the rename succeeded.
        pub fn renameKey(*_, old_key: K, new_key: K): bool {
            const old_idx = _.findIndex(old_key) ?? return false;
            if (keyEql(K, old_key, new_key)) return true;
            if (_.findIndex(new_key) != null) return false;
            _.pairs[old_idx].key = new_key;
            return true;
        }

        /// Copies all entries satisfying `predicate(key, value)` into a new `Map(K, V, N)`.
        pub fn filter(predicate: fn(*const K, *const V) bool): Self {
            let out = Self.new();
            for (i of 0.._.count) {
                if (predicate(&_.pairs[i].key, &_.pairs[i].value)) {
                    out.insertUnchecked(_.pairs[i].key, _.pairs[i].value);
                }
            }
            return out;
        }

        /// Copies keys into `dest` and returns the number of keys written.
        pub fn copyKeysToSlice(dest: []K): usize {
            const n = @min(_.count, dest.len);
            for (i of 0..n) {
                dest[i] = _.pairs[i].key;
            }
            return n;
        }

        /// Copies values into `dest` and returns the number of values written.
        pub fn copyValuesToSlice(dest: []V): usize {
            const n = @min(_.count, dest.len);
            for (i of 0..n) {
                dest[i] = _.pairs[i].value;
            }
            return n;
        }

        /// Inserts a key-value pair into the map.
        /// If the key was already present, updates its value and returns the previous value.
        /// Asserts that `len() < N` when inserting a new key.
        pub fn insert(*_, k: K, v: V): V? {
            if (idx := _.findIndex(k)) {
                const prev = _.pairs[idx].value;
                _.pairs[idx].value = v;
                return prev;
            }
            std.debug.assert(_.count < N);
            _.pairs[_.count] = Pair{ key: k, value: v };
            _.count += 1;
            return null;
        }

        /// Inserts a key-value pair without panicking on overflow.
        /// Returns `null` if the map is full and `k` is not already present;
        /// otherwise returns `prev_val` wrapped in `V?` (so `V??`: `null` = full, `some(null)` = newly inserted, `some(old)` = replaced).
        /// Mirrors Rust `Map::checked_insert`.
        pub fn checkedInsert(*_, k: K, v: V): (V?)? {
            if (idx := _.findIndex(k)) {
                const prev = _.pairs[idx].value;
                _.pairs[idx].value = v;
                return prev;
            }
            if (_.count >= N) {
                return null;
            }
            _.pairs[_.count] = Pair{ key: k, value: v };
            _.count += 1;
            const none_v: V? = null;
            return none_v;
        }

        /// Error-returning checked insert: returns `CapacityExceeded` if full and `k` is new.
        pub fn insertChecked(*_, k: K, v: V): MicroMapError!(V?) {
            if (idx := _.findIndex(k)) {
                const prev = _.pairs[idx].value;
                _.pairs[idx].value = v;
                return prev;
            }
            if (_.count >= N) {
                return MicroMapError.CapacityExceeded;
            }
            _.pairs[_.count] = Pair{ key: k, value: v };
            _.count += 1;
            return null;
        }

        /// Inserts `(k, v)` and returns the previous `(K, V)` pair if `k` already existed.
        /// Mirrors Rust `Map::insert_key_value`.
        pub fn insertKeyValue(*_, k: K, v: V): Pair? {
            if (idx := _.findIndex(k)) {
                const prev = _.pairs[idx];
                _.pairs[idx] = Pair{ key: k, value: v };
                return prev;
            }
            std.debug.assert(_.count < N);
            _.pairs[_.count] = Pair{ key: k, value: v };
            _.count += 1;
            return null;
        }

        /// Inserts `(k, v)` assuming `k` is not already present, without scanning for duplicates.
        /// Mirrors Rust `Map::insert_unchecked`.
        pub fn insertUnchecked(*_, k: K, v: V) {
            std.debug.assert(_.count < N);
            _.pairs[_.count] = Pair{ key: k, value: v };
            _.count += 1;
        }

        /// Removes a key from the map via O(1) swap-remove, returning its value if present.
        pub fn remove(*_, k: K): V? {
            if (pair := _.removeEntry(k)) {
                return pair.value;
            }
            return null;
        }

        /// Removes a key from the map via O(1) swap-remove, returning the stored `(K, V)` pair if present.
        /// Mirrors Rust `Map::remove_entry`.
        pub fn removeEntry(*_, k: K): Pair? {
            const idx = _.findIndex(k) ?? return null;
            return _.swapRemoveIndex(idx);
        }

        /// Removes and returns the pair at slot `idx` by swapping in the last element.
        pub fn swapRemoveIndex(*_, idx: usize): Pair {
            std.debug.assert(idx < _.count);
            const removed = _.pairs[idx];
            const last_idx = _.count - 1;
            if (idx != last_idx) {
                _.pairs[idx] = _.pairs[last_idx];
            }
            _.count = last_idx;
            return removed;
        }

        /// Retains only the entries specified by `predicate(key, value_mut)`.
        /// Mirrors Rust `Map::retain`.
        pub fn retain(*_, predicate: fn(*const K, *V) bool) {
            let i: usize = 0;
            while (i < _.count) {
                if (predicate(&_.pairs[i].key, &_.pairs[i].value)) {
                    i += 1;
                } else {
                    const last_idx = _.count - 1;
                    if (i != last_idx) {
                        _.pairs[i] = _.pairs[last_idx];
                    }
                    _.count = last_idx;
                }
            }
        }

        /// Context-carrying variant of `retain`.
        pub fn retainCtx(*_, comptime Ctx: type, ctx: *Ctx, predicate: fn(*Ctx, *const K, *V) bool) {
            let i: usize = 0;
            while (i < _.count) {
                if (predicate(ctx, &_.pairs[i].key, &_.pairs[i].value)) {
                    i += 1;
                } else {
                    const last_idx = _.count - 1;
                    if (i != last_idx) {
                        _.pairs[i] = _.pairs[last_idx];
                    }
                    _.count = last_idx;
                }
            }
        }

        /// Extends this map with all pairs from `items`.
        pub fn extendFromSlice(*_, items: []const Pair): MicroMapError!void {
            for (pair of items) {
                * = try _.insertChecked(pair.key, pair.value);
            }
        }

        /// Extends this map with all entries from another `Map(K, V, M)`.
        pub fn extendFromMap(*_, comptime M: usize, other: *const Map(K, V, M)): MicroMapError!void {
            for (i of 0..other.count) {
                * = try _.insertChecked(other.pairs[i].key, other.pairs[i].value);
            }
        }

        /// Gets the given key's corresponding entry in the map for in-place manipulation.
        /// Mirrors Rust `Map::entry`.
        pub fn entry(*_, k: K): EntryT {
            if (idx := _.findIndex(k)) {
                return EntryT.fromOccupied(OccT.init(&_.pairs, &_.count, idx));
            }
            return EntryT.fromVacant(VacT.init(&_.pairs, &_.count, k));
        }

        /// Returns an immutable double-ended iterator visiting all `(&K, &V)` pairs.
        pub fn iter(): MapIter(K, V, N) {
            return MapIter(K, V, N).init(&_.pairs, _.count);
        }

        /// Returns a mutable double-ended iterator visiting all `(&K, &mut V)` pairs.
        pub fn iterMut(*_): MapIterMut(K, V, N) {
            return MapIterMut(K, V, N).init(&_.pairs, _.count);
        }

        /// Converts this map into an owning double-ended iterator over `(K, V)`.
        pub fn intoIter(): MapIntoIter(K, V, N) {
            return MapIntoIter(K, V, N).init(_.pairs, _.count);
        }

        /// Returns an immutable iterator visiting all keys.
        pub fn keys(): MapKeysIter(K, V, N) {
            return MapKeysIter(K, V, N).init(&_.pairs, _.count);
        }

        /// Converts this map into an owning iterator over keys.
        pub fn intoKeys(): MapIntoKeysIter(K, V, N) {
            return MapIntoKeysIter(K, V, N).init(_.pairs, _.count);
        }

        /// Returns an immutable iterator visiting all values.
        pub fn values(): MapValuesIter(K, V, N) {
            return MapValuesIter(K, V, N).init(&_.pairs, _.count);
        }

        /// Returns a mutable iterator visiting all values.
        pub fn valuesMut(*_): MapValuesMutIter(K, V, N) {
            return MapValuesMutIter(K, V, N).init(&_.pairs, _.count);
        }

        /// Converts this map into an owning iterator over values.
        pub fn intoValues(): MapIntoValuesIter(K, V, N) {
            return MapIntoValuesIter(K, V, N).init(_.pairs, _.count);
        }

        /// Clears the map, returning all `(K, V)` pairs as a draining iterator.
        pub fn drain(*_): MapDrainIter(K, V, N) {
            return MapDrainIter(K, V, N).init(&_.pairs, &_.count);
        }

        /// Order-independent equality check against another `Map(K, V, M)`.
        /// Mirrors Rust `impl<K: PartialEq, V: PartialEq, const N: usize, const M: usize> PartialEq<Map<K, V, M>> for Map<K, V, N>`.
        pub fn eql(comptime M: usize, other: *const Map(K, V, M)): bool {
            if (_.count != other.count) {
                return false;
            }
            for (i of 0.._.count) {
                const pair = _.pairs[i];
                if (other_val := other.get(pair.key)) {
                    if (!valEql(V, pair.value, other_val.*)) {
                        return false;
                    }
                } else {
                    return false;
                }
            }
            return true;
        }

        /// Formats the map in Rust Display style: `{k1: v1, k2: v2}`.
        pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            try out.append(alloc, '{');
            for (i of 0.._.count) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try appendDisplayValue(K, alloc, &out, _.pairs[i].key);
                try out.appendSlice(alloc, ": ");
                try appendDisplayValue(V, alloc, &out, _.pairs[i].value);
            }
            try out.append(alloc, '}');
            return try out.toOwnedSlice(alloc);
        }

        /// Formats the map in Rust Debug style: `{k1: v1, k2: v2}` with quoted strings.
        pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            try out.append(alloc, '{');
            for (i of 0.._.count) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try appendDebugValue(K, alloc, &out, _.pairs[i].key);
                try out.appendSlice(alloc, ": ");
                try appendDebugValue(V, alloc, &out, _.pairs[i].value);
            }
            try out.append(alloc, '}');
            return try out.toOwnedSlice(alloc);
        }

        /// Serializes the map as a JSON object `{"k1": v1, ...}`.
        /// Mirrors Rust `serde::Serialize` for `Map<K, V, N>`.
        pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            try out.append(alloc, '{');
            for (i of 0.._.count) {
                if (i > 0) try out.append(alloc, ',');
                let key_buf: std.ArrayListUnmanaged(u8) = .empty;
                defer key_buf.deinit(alloc);
                try appendDisplayValue(K, alloc, &key_buf, _.pairs[i].key);
                try appendEscapedQuoted(alloc, &out, key_buf.items);
                try out.append(alloc, ':');
                try appendDebugValue(V, alloc, &out, _.pairs[i].value);
            }
            try out.append(alloc, '}');
            return try out.toOwnedSlice(alloc);
        }
    };
}
