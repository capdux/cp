// packages/im/src/hash/set.cp
// Persistent immutable `ImHashSet<A>` backed by `ImHashMap<A, u8>`, with O(1) structural-sharing
// clones, set algebra (`unionSet`, `intersection`, `difference`, `symmetricDifference`), and `diff`.
// Ported from `im/src/hash/set.rs`.
const std = @import("std");
import { SizeHint } from "sized-chunks";
import { POOL_SIZE, ImError } from "../config.cp";
import { KeyOps } from "../util.cp";
import { ImHashMap, HashMapKeys, HashMapPool } from "./map.cp";

/// Memory pool for `ImHashSet<A>` HAMT nodes.
/// Mirrors `im::hashset::Pool<A>`.
pub struct HashSetPool<A> {
    pub inner: HashMapPool<A, u8>,

    pub static fn new(size: usize): HashSetPool<A> {
        return HashSetPool<A> {
            inner: HashMapPool<A, u8>.new(size),
        };
    }

    pub static fn default(): HashSetPool<A> {
        return HashSetPool<A>.new(POOL_SIZE);
    }

    pub fn fill(*_): !void {
        try _.inner.fill();
    }

    pub fn poolSize(): usize {
        return _.inner.poolSize();
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }
}

/// Tag classifying a difference between two `ImHashSet<A>` sets.
pub enum HashSetDiffKind {
    Insert,
    Remove,
}

/// A single difference item between two `ImHashSet<A>` sets.
pub struct HashSetDiffItem<A> {
    pub kind: HashSetDiffKind,
    pub value: A,
}

/// Iterator over differences between two `ImHashSet<A>` sets.
pub struct HashSetDiffIter<A> {
    pub items: std.ArrayListUnmanaged(HashSetDiffItem<A>),
    pub index: usize,
    pub allocator: std.mem.Allocator,

    pub fn next(*_): HashSetDiffItem<A>? {
        if (_.index >= _.items.items.len) return null;
        const item = _.items.items[_.index];
        _.index += 1;
        return item;
    }

    pub fn len(): usize {
        return _.items.items.len - _.index;
    }

    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }
}

/// Read-only iterator over elements of a `ImHashSet<A>`.
pub struct HashSetIter<A> {
    pub inner: HashMapKeys<A, u8>,

    pub fn next(*_): (*const A)? {
        return _.inner.next();
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn sizeHint(): SizeHint {
        return _.inner.sizeHint();
    }
}

/// Persistent immutable hash set backed by a 32-way HAMT (`ImHashMap<A, u8>`).
///
/// Mirrors `im::ImHashSet<A>`.
pub struct ImHashSet<A> {
    pub map: ImHashMap<A, u8>,

    /// Construct an empty `ImHashSet<A>`.
    pub static fn new(): ImHashSet<A> {
        return ImHashSet<A> {
            map: ImHashMap<A, u8>.new(),
        };
    }

    /// Construct an empty `ImHashSet<A>` with an explicit allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator): ImHashSet<A> {
        return ImHashSet<A> {
            map: ImHashMap<A, u8>.withAllocator(allocator),
        };
    }

    /// Default empty constructor.
    pub static fn default(): ImHashSet<A> {
        return ImHashSet<A>.new();
    }

    /// Construct a `ImHashSet<A>` containing a single element.
    pub static fn unit(value: A): !ImHashSet<A> {
        return ImHashSet<A> {
            map: try ImHashMap<A, u8>.unit(value, 0),
        };
    }

    /// Construct a `ImHashSet<A>` from a slice of elements.
    pub static fn fromSlice(items: []const A): !ImHashSet<A> {
        return ImHashSet<A>.fromSliceWithAllocator(std.heap.page_allocator, items);
    }

    /// Construct a `ImHashSet<A>` from a slice of elements using a custom allocator.
    pub static fn fromSliceWithAllocator(allocator: std.mem.Allocator, items: []const A): !ImHashSet<A> {
        let s = ImHashSet<A>.withAllocator(allocator);
        let i: usize = 0;
        while (i < items.len) {
            * = try s.insert(items[i]);
            i += 1;
        }
        return s;
    }

    /// Clone this `ImHashSet<A>` in O(1) time via structural sharing.
    pub fn clone(): ImHashSet<A> {
        return ImHashSet<A> {
            map: _.map.clone(),
        };
    }

    /// Release all heap-allocated nodes owned by this set.
    pub fn deinit(*_) {
        _.map.deinit();
    }

    /// Remove all elements from this set.
    pub fn clear(*_) {
        _.map.clear();
    }

    /// Return the number of elements in this set.
    pub fn len(): usize {
        return _.map.len();
    }

    /// Return true if this set contains zero elements.
    pub fn isEmpty(): bool {
        return _.map.isEmpty();
    }

    /// Pointer-identity check: returns true if both sets share the same underlying root.
    pub fn ptrEq(other: *const ImHashSet<A>): bool {
        return _.map.ptrEq(&other.map);
    }

    /// Insert `value` into this set. Returns the previous value if it was already present,
    /// or `null` if newly inserted (`im::ImHashSet::insert`).
    pub fn insert(*_, value: A): !A? {
        const existed = _.map.containsKey(value);
        * = try _.map.insert(value, 0);
        if (existed) return value;
        return null;
    }

    /// Return true if `value` is a member of this set.
    pub fn contains(value: A): bool {
        return _.map.containsKey(value);
    }

    /// Remove `value` from this set, returning the removed value if present.
    pub fn remove(*_, value: A): !A? {
        if (kv := try _.map.removeWithKey(value)) {
            return kv.key;
        }
        return null;
    }

    /// Pop an arbitrary element from this set.
    pub fn pop(*_): !A? {
        if (kv := try _.map.pop()) {
            return kv.key;
        }
        return null;
    }

    /// Return a new set with `value` inserted without mutating `self` (`im::ImHashSet::update`).
    pub fn update(value: A): !ImHashSet<A> {
        let next_set = _.clone();
        * = try next_set.insert(value);
        return next_set;
    }

    /// Return a new set with `value` removed without mutating `self` (`im::ImHashSet::without`).
    pub fn without(value: A): !ImHashSet<A> {
        let next_set = _.clone();
        * = try next_set.remove(value);
        return next_set;
    }

    /// Construct the set union `self ∪ other` (`im::ImHashSet::union`).
    pub fn unionSet(other: *const ImHashSet<A>): !ImHashSet<A> {
        return ImHashSet<A> {
            map: try _.map.unionMap(&other.map),
        };
    }

    /// Construct the union of a slice of `ImHashSet<A>` sets.
    pub static fn unions(sets: []const ImHashSet<A>): !ImHashSet<A> {
        let out = ImHashSet<A>.new();
        let i: usize = 0;
        while (i < sets.len) {
            let it = sets[i].iter();
            while (ptr := it.next()) {
                * = try out.insert(ptr.*);
            }
            i += 1;
        }
        return out;
    }

    /// Construct the set intersection `self ∩ other`.
    pub fn intersection(other: *const ImHashSet<A>): !ImHashSet<A> {
        return ImHashSet<A> {
            map: try _.map.intersection(&other.map),
        };
    }

    /// Construct the set difference `self \ other` (`im::ImHashSet::relative_complement`).
    pub fn difference(other: *const ImHashSet<A>): !ImHashSet<A> {
        return ImHashSet<A> {
            map: try _.map.relativeComplement(&other.map),
        };
    }

    /// Alias for `difference` (`self \ other`).
    pub fn relativeComplement(other: *const ImHashSet<A>): !ImHashSet<A> {
        return _.difference(other);
    }

    /// Construct the symmetric difference `(self \ other) ∪ (other \ self)`.
    pub fn symmetricDifference(other: *const ImHashSet<A>): !ImHashSet<A> {
        return ImHashSet<A> {
            map: try _.map.symmetricDifference(&other.map),
        };
    }

    /// Return true if every element of `self` is in `other` (`self ⊆ other`).
    pub fn isSubset(other: *const ImHashSet<A>): bool {
        return _.map.isSubmap(&other.map);
    }

    /// Return true if `self` is a strict subset of `other` (`self ⊂ other`).
    pub fn isProperSubset(other: *const ImHashSet<A>): bool {
        return _.map.isProperSubmap(&other.map);
    }

    /// Return true if `self` and `other` share no common elements (`self ∩ other == ∅`).
    pub fn isDisjoint(other: *const ImHashSet<A>): bool {
        let it = _.iter();
        while (ptr := it.next()) {
            if (other.contains(ptr.*)) return false;
        }
        return true;
    }

    /// Retain only elements satisfying `pred(value) == true`.
    pub fn retain(*_, pred: fn(A): bool): !void {
        let kept = ImHashSet<A>.withAllocator(_.map.allocator);
        let it = _.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) {
                * = try kept.insert(ptr.*);
            }
        }
        _.deinit();
        _.* = kept;
    }

    /// Return an iterator over all elements in this set.
    pub fn iter(): HashSetIter<A> {
        return HashSetIter<A> {
            inner: _.map.keys(),
        };
    }

    /// Compute the differences needed to transform `self` into `other`.
    pub fn diff(other: *const ImHashSet<A>): !HashSetDiffIter<A> {
        let items: std.ArrayListUnmanaged(HashSetDiffItem<A>) = .empty;
        errdefer items.deinit(_.map.allocator);

        if (!_.ptrEq(other)) {
            let it1 = _.iter();
            while (ptr := it1.next()) {
                if (!other.contains(ptr.*)) {
                    items.append(_.map.allocator, HashSetDiffItem<A> {
                        kind: HashSetDiffKind.Remove,
                        value: ptr.*,
                    }) catch return ImError.OutOfMemory;
                }
            }
            let it2 = other.iter();
            while (ptr := it2.next()) {
                if (!_.contains(ptr.*)) {
                    items.append(_.map.allocator, HashSetDiffItem<A> {
                        kind: HashSetDiffKind.Insert,
                        value: ptr.*,
                    }) catch return ImError.OutOfMemory;
                }
            }
        }

        return HashSetDiffIter<A> {
            items: items,
            index: 0,
            allocator: _.map.allocator,
        };
    }

    /// Structural equality check against `other`.
    pub fn eql(other: *const ImHashSet<A>): bool {
        return _.map.eql(&other.map);
    }
}
