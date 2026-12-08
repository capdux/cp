// packages/im/src/hash/builder.cp
// Builders (`HashMapBuilder`, `HashSetBuilder`), O(1) persistent snapshot history
// (`HashMapHistory`, `HashSetHistory`), and 3-way persistent merge (`HashMapMerger`)
// for `ImHashMap<K, V>` and `ImHashSet<A>`.
const std = @import("std");
import { ImError } from "../config.cp";
import { KeyOps, KeyValue } from "../util.cp";
import { ImHashMap } from "./map.cp";
import { ImHashSet } from "./set.cp";

/// Fluent builder for constructing an `ImHashMap<K, V>`.
pub struct HashMapBuilder<K, V> {
    pub map: ImHashMap<K, V>,

    pub static fn new(): HashMapBuilder<K, V> {
        return HashMapBuilder<K, V> {
            map: ImHashMap<K, V>.new(),
        };
    }

    pub static fn withAllocator(allocator: std.mem.Allocator): HashMapBuilder<K, V> {
        return HashMapBuilder<K, V> {
            map: ImHashMap<K, V>.withAllocator(allocator),
        };
    }

    pub fn len(): usize {
        return _.map.len();
    }

    pub fn isEmpty(): bool {
        return _.map.isEmpty();
    }

    pub fn put(*_, key: K, value: V): !void {
        * = try _.map.insert(key, value);
    }

    pub fn putSlice(*_, pairs: []const KeyValue<K, V>): !void {
        let i: usize = 0;
        while (i < pairs.len) {
            * = try _.map.insert(pairs[i].key, pairs[i].value);
            i += 1;
        }
    }

    pub fn remove(*_, key: K): !void {
        * = try _.map.remove(key);
    }

    pub fn build(*_): ImHashMap<K, V> {
        const out = _.map;
        _.map = ImHashMap<K, V>.withAllocator(out.allocator);
        return out;
    }

    pub fn deinit(*_) {
        _.map.deinit();
    }
}

/// Fluent builder for constructing an `ImHashSet<A>`.
pub struct HashSetBuilder<A> {
    pub set: ImHashSet<A>,

    pub static fn new(): HashSetBuilder<A> {
        return HashSetBuilder<A> {
            set: ImHashSet<A>.new(),
        };
    }

    pub static fn withAllocator(allocator: std.mem.Allocator): HashSetBuilder<A> {
        return HashSetBuilder<A> {
            set: ImHashSet<A>.withAllocator(allocator),
        };
    }

    pub fn len(): usize {
        return _.set.len();
    }

    pub fn isEmpty(): bool {
        return _.set.isEmpty();
    }

    pub fn add(*_, value: A): !void {
        * = try _.set.insert(value);
    }

    pub fn addSlice(*_, items: []const A): !void {
        let i: usize = 0;
        while (i < items.len) {
            * = try _.set.insert(items[i]);
            i += 1;
        }
    }

    pub fn remove(*_, value: A): !void {
        * = try _.set.remove(value);
    }

    pub fn build(*_): ImHashSet<A> {
        const out = _.set;
        _.set = ImHashSet<A>.withAllocator(out.map.allocator);
        return out;
    }

    pub fn deinit(*_) {
        _.set.deinit();
    }
}

/// O(1) persistent version history (undo/redo stack) over `ImHashMap<K, V>` snapshots.
pub struct HashMapHistory<K, V> {
    pub versions: std.ArrayListUnmanaged(ImHashMap<K, V>),
    pub cursor: usize,
    pub allocator: std.mem.Allocator,

    pub static fn new(allocator: std.mem.Allocator, initial: ImHashMap<K, V>): !HashMapHistory<K, V> {
        let list: std.ArrayListUnmanaged(ImHashMap<K, V>) = .empty;
        list.append(allocator, initial) catch return ImError.OutOfMemory;
        return HashMapHistory<K, V> {
            versions: list,
            cursor: 0,
            allocator: allocator,
        };
    }

    pub fn current(*_): *ImHashMap<K, V> {
        return &_.versions.items[_.cursor];
    }

    pub fn version(): usize {
        return _.cursor;
    }

    pub fn versionCount(): usize {
        return _.versions.items.len;
    }

    pub fn commit(*_, snapshot: ImHashMap<K, V>): !void {
        while (_.versions.items.len > _.cursor + 1) {
            if (popped := _.versions.pop()) {
                let mut_m = popped;
                mut_m.deinit();
            }
        }
        _.versions.append(_.allocator, snapshot) catch return ImError.OutOfMemory;
        _.cursor = _.versions.items.len - 1;
    }

    pub fn undo(*_): bool {
        if (_.cursor == 0) return false;
        _.cursor -= 1;
        return true;
    }

    pub fn redo(*_): bool {
        if (_.cursor + 1 >= _.versions.items.len) return false;
        _.cursor += 1;
        return true;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.versions.items.len) {
            _.versions.items[i].deinit();
            i += 1;
        }
        _.versions.deinit(_.allocator);
    }
}

/// O(1) persistent version history (undo/redo stack) over `ImHashSet<A>` snapshots.
pub struct HashSetHistory<A> {
    pub versions: std.ArrayListUnmanaged(ImHashSet<A>),
    pub cursor: usize,
    pub allocator: std.mem.Allocator,

    pub static fn new(allocator: std.mem.Allocator, initial: ImHashSet<A>): !HashSetHistory<A> {
        let list: std.ArrayListUnmanaged(ImHashSet<A>) = .empty;
        list.append(allocator, initial) catch return ImError.OutOfMemory;
        return HashSetHistory<A> {
            versions: list,
            cursor: 0,
            allocator: allocator,
        };
    }

    pub fn current(*_): *ImHashSet<A> {
        return &_.versions.items[_.cursor];
    }

    pub fn version(): usize {
        return _.cursor;
    }

    pub fn versionCount(): usize {
        return _.versions.items.len;
    }

    pub fn commit(*_, snapshot: ImHashSet<A>): !void {
        while (_.versions.items.len > _.cursor + 1) {
            if (popped := _.versions.pop()) {
                let mut_s = popped;
                mut_s.deinit();
            }
        }
        _.versions.append(_.allocator, snapshot) catch return ImError.OutOfMemory;
        _.cursor = _.versions.items.len - 1;
    }

    pub fn undo(*_): bool {
        if (_.cursor == 0) return false;
        _.cursor -= 1;
        return true;
    }

    pub fn redo(*_): bool {
        if (_.cursor + 1 >= _.versions.items.len) return false;
        _.cursor += 1;
        return true;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.versions.items.len) {
            _.versions.items[i].deinit();
            i += 1;
        }
        _.versions.deinit(_.allocator);
    }
}

/// Result of a 3-way persistent merge of `ImHashMap<K, V>` (`base`, `ours`, `theirs`).
pub struct HashMapMerge3Result<K, V> {
    pub merged: ImHashMap<K, V>,
    pub conflict_count: usize,
}

/// Three-way persistent merge utility for `ImHashMap<K, V>`.
/// Combines independent edits from `ours` and `theirs` relative to `base`,
/// invoking `resolve(key, ours_val, theirs_val)` when both sides modified the same key differently.
pub struct HashMapMerger<K, V> {
    pub static fn merge3(
        base: *const ImHashMap<K, V>,
        ours: *const ImHashMap<K, V>,
        theirs: *const ImHashMap<K, V>,
        resolve: fn(K, V, V): V,
    ): !HashMapMerge3Result<K, V> {
        let out = ours.clone();
        errdefer out.deinit();
        let conflicts: usize = 0;

        // Apply changes from `theirs` relative to `base`
        let it_theirs = theirs.iter();
        while (kv := it_theirs.next()) {
            const base_v = base.get(kv.key);
            const ours_v = ours.get(kv.key);
            const theirs_changed = if (bv := base_v) !KeyOps<V>.eql(bv.*, kv.value) else true;
            if (!theirs_changed) continue;

            if (ov := ours_v) {
                const ours_changed = if (bv := base_v) !KeyOps<V>.eql(bv.*, ov.*) else true;
                if (!ours_changed) {
                    * = try out.insert(kv.key, kv.value);
                } else if (!KeyOps<V>.eql(ov.*, kv.value)) {
                    conflicts += 1;
                    * = try out.insert(kv.key, resolve(kv.key, ov.*, kv.value));
                }
            } else {
                // `ours` either deleted it or never had it
                if (base_v == null) {
                    * = try out.insert(kv.key, kv.value);
                } else {
                    // `ours` deleted, `theirs` modified -> conflict, keep theirs
                    conflicts += 1;
                    * = try out.insert(kv.key, kv.value);
                }
            }
        }

        // Apply deletions from `theirs` relative to `base`
        let it_base = base.iter();
        while (kv := it_base.next()) {
            if (!theirs.containsKey(kv.key)) {
                if (ov := ours.get(kv.key)) {
                    if (KeyOps<V>.eql(ov.*, kv.value)) {
                        * = try out.remove(kv.key);
                    } else {
                        // `ours` modified, `theirs` deleted -> conflict, keep ours
                        conflicts += 1;
                    }
                }
            }
        }

        return HashMapMerge3Result<K, V> {
            merged: out,
            conflict_count: conflicts,
        };
    }
}
