// packages/im/src/ord/builder.cp
// Builders (`OrdMapBuilder`, `OrdSetBuilder`), ordered navigable cursors (`OrdMapCursor`,
// `OrdSetCursor`), O(1) persistent snapshot history (`OrdMapHistory`, `OrdSetHistory`),
// and 3-way persistent merge (`OrdMapMerger`) for `OrdMap<K, V>` and `OrdSet<A>`.
const std = @import("std");
import { Ordering } from "sized-chunks";
import { ImError } from "../config.cp";
import { KeyOps, KeyValue, KeyRange } from "../util.cp";
import { OrdMap } from "./map.cp";
import { OrdSet } from "./set.cp";

/// Fluent builder for constructing an `OrdMap<K, V>`.
pub struct OrdMapBuilder<K, V> {
    pub map: OrdMap<K, V>,

    pub static fn new(): OrdMapBuilder<K, V> {
        return OrdMapBuilder<K, V> {
            map: OrdMap<K, V>.new(),
        };
    }

    pub static fn withAllocator(allocator: std.mem.Allocator): OrdMapBuilder<K, V> {
        return OrdMapBuilder<K, V> {
            map: OrdMap<K, V>.withAllocator(allocator),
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

    pub fn build(*_): OrdMap<K, V> {
        const out = _.map;
        _.map = OrdMap<K, V>.withAllocator(out.allocator);
        return out;
    }

    pub fn deinit(*_) {
        _.map.deinit();
    }
}

/// Fluent builder for constructing an `OrdSet<A>`.
pub struct OrdSetBuilder<A> {
    pub set: OrdSet<A>,

    pub static fn new(): OrdSetBuilder<A> {
        return OrdSetBuilder<A> {
            set: OrdSet<A>.new(),
        };
    }

    pub static fn withAllocator(allocator: std.mem.Allocator): OrdSetBuilder<A> {
        return OrdSetBuilder<A> {
            set: OrdSet<A>.withAllocator(allocator),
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

    pub fn build(*_): OrdSet<A> {
        const out = _.set;
        _.set = OrdSet<A>.withAllocator(out.map.allocator);
        return out;
    }

    pub fn deinit(*_) {
        _.set.deinit();
    }
}

/// Ordered key-seeking cursor over an `OrdMap<K, V>`.
/// Supports `seekFirst`, `seekLast`, `seekGe`, `seekLe`, `stepForward`, and `stepBackward`.
pub struct OrdMapCursor<K, V> {
    pub map: *const OrdMap<K, V>,
    pub cur_entry: (*const KeyValue<K, V>)?,

    /// Construct a cursor positioned at the minimum key (or invalid if empty).
    pub static fn atFirst(map: *const OrdMap<K, V>): OrdMapCursor<K, V> {
        return OrdMapCursor<K, V> {
            map: map,
            cur_entry: map.getMin(),
        };
    }

    /// Construct a cursor positioned at the maximum key (or invalid if empty).
    pub static fn atLast(map: *const OrdMap<K, V>): OrdMapCursor<K, V> {
        return OrdMapCursor<K, V> {
            map: map,
            cur_entry: map.getMax(),
        };
    }

    /// Return true if the cursor currently points to an entry.
    pub fn isValid(): bool {
        return _.cur_entry != null;
    }

    /// Return the current entry pointer, or `null` if invalid.
    pub fn current(): (*const KeyValue<K, V>)? {
        return _.cur_entry;
    }

    /// Position at the minimum key.
    pub fn seekFirst(*_) {
        _.cur_entry = _.map.getMin();
    }

    /// Position at the maximum key.
    pub fn seekLast(*_) {
        _.cur_entry = _.map.getMax();
    }

    /// Position at the smallest key `>= key`.
    pub fn seekGe(*_, key: K) {
        _.cur_entry = _.map.getNext(key);
    }

    /// Position at the greatest key `<= key`.
    pub fn seekLe(*_, key: K) {
        _.cur_entry = _.map.getPrev(key);
    }

    /// Advance to the strictly next larger key in sorted order.
    pub fn stepForward(*_): bool {
        const cur = _.cur_entry ?? return false;
        let it = _.map.range(KeyRange<K> {
            start: .{ .kind = .Excluded, .key = cur.key },
            end: .{ .kind = .Unbounded, .key = null },
        });
        _.cur_entry = it.next();
        return _.cur_entry != null;
    }

    /// Move to the strictly previous smaller key in sorted order.
    pub fn stepBackward(*_): bool {
        const cur = _.cur_entry ?? return false;
        let it = _.map.range(KeyRange<K> {
            start: .{ .kind = .Unbounded, .key = null },
            end: .{ .kind = .Excluded, .key = cur.key },
        });
        _.cur_entry = it.nextBack();
        return _.cur_entry != null;
    }
}

/// Ordered element-seeking cursor over an `OrdSet<A>`.
pub struct OrdSetCursor<A> {
    pub inner: OrdMapCursor<A, u8>,

    pub static fn atFirst(set: *const OrdSet<A>): OrdSetCursor<A> {
        return OrdSetCursor<A> {
            inner: OrdMapCursor<A, u8>.atFirst(&set.map),
        };
    }

    pub static fn atLast(set: *const OrdSet<A>): OrdSetCursor<A> {
        return OrdSetCursor<A> {
            inner: OrdMapCursor<A, u8>.atLast(&set.map),
        };
    }

    pub fn isValid(): bool {
        return _.inner.isValid();
    }

    pub fn current(): (*const A)? {
        if (kv := _.inner.current()) {
            return &kv.key;
        }
        return null;
    }

    pub fn seekFirst(*_) {
        _.inner.seekFirst();
    }

    pub fn seekLast(*_) {
        _.inner.seekLast();
    }

    pub fn seekGe(*_, value: A) {
        _.inner.seekGe(value);
    }

    pub fn seekLe(*_, value: A) {
        _.inner.seekLe(value);
    }

    pub fn stepForward(*_): bool {
        return _.inner.stepForward();
    }

    pub fn stepBackward(*_): bool {
        return _.inner.stepBackward();
    }
}

/// O(1) persistent version history (undo/redo stack) over `OrdMap<K, V>` snapshots.
pub struct OrdMapHistory<K, V> {
    pub versions: std.ArrayListUnmanaged(OrdMap<K, V>),
    pub cursor: usize,
    pub allocator: std.mem.Allocator,

    pub static fn new(allocator: std.mem.Allocator, initial: OrdMap<K, V>): !OrdMapHistory<K, V> {
        let list: std.ArrayListUnmanaged(OrdMap<K, V>) = .empty;
        list.append(allocator, initial) catch return ImError.OutOfMemory;
        return OrdMapHistory<K, V> {
            versions: list,
            cursor: 0,
            allocator: allocator,
        };
    }

    pub fn current(*_): *OrdMap<K, V> {
        return &_.versions.items[_.cursor];
    }

    pub fn version(): usize {
        return _.cursor;
    }

    pub fn versionCount(): usize {
        return _.versions.items.len;
    }

    pub fn commit(*_, snapshot: OrdMap<K, V>): !void {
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

/// O(1) persistent version history (undo/redo stack) over `OrdSet<A>` snapshots.
pub struct OrdSetHistory<A> {
    pub versions: std.ArrayListUnmanaged(OrdSet<A>),
    pub cursor: usize,
    pub allocator: std.mem.Allocator,

    pub static fn new(allocator: std.mem.Allocator, initial: OrdSet<A>): !OrdSetHistory<A> {
        let list: std.ArrayListUnmanaged(OrdSet<A>) = .empty;
        list.append(allocator, initial) catch return ImError.OutOfMemory;
        return OrdSetHistory<A> {
            versions: list,
            cursor: 0,
            allocator: allocator,
        };
    }

    pub fn current(*_): *OrdSet<A> {
        return &_.versions.items[_.cursor];
    }

    pub fn version(): usize {
        return _.cursor;
    }

    pub fn versionCount(): usize {
        return _.versions.items.len;
    }

    pub fn commit(*_, snapshot: OrdSet<A>): !void {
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

/// Result of a 3-way persistent merge of `OrdMap<K, V>`.
pub struct OrdMapMerge3Result<K, V> {
    pub merged: OrdMap<K, V>,
    pub conflict_count: usize,
}

/// Three-way persistent merge utility for `OrdMap<K, V>`.
pub struct OrdMapMerger<K, V> {
    pub static fn merge3(
        base: *const OrdMap<K, V>,
        ours: *const OrdMap<K, V>,
        theirs: *const OrdMap<K, V>,
        resolve: fn(K, V, V): V,
    ): !OrdMapMerge3Result<K, V> {
        let out = ours.clone();
        errdefer out.deinit();
        let conflicts: usize = 0;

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
                if (base_v == null) {
                    * = try out.insert(kv.key, kv.value);
                } else {
                    conflicts += 1;
                    * = try out.insert(kv.key, kv.value);
                }
            }
        }

        let it_base = base.iter();
        while (kv := it_base.next()) {
            if (!theirs.containsKey(kv.key)) {
                if (ov := ours.get(kv.key)) {
                    if (KeyOps<V>.eql(ov.*, kv.value)) {
                        * = try out.remove(kv.key);
                    } else {
                        conflicts += 1;
                    }
                }
            }
        }

        return OrdMapMerge3Result<K, V> {
            merged: out,
            conflict_count: conflicts,
        };
    }
}
