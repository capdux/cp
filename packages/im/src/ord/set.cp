// packages/im/src/ord/set.cp
// Persistent immutable ordered set `OrdSet<A>` backed by `OrdMap<A, u8>`,
// with O(1) structural-sharing clones, min/max, prev/next, split, range,
// set-algebraic operations, and sorted diff iteration.
// Ported from `im/src/ord/set.rs`.
const std = @import("std");
import { Ordering, SizeHint } from "sized-chunks";
import { POOL_SIZE, ImError } from "../config.cp";
import { KeyOps, KeyRange } from "../util.cp";
import { BTreeRangedIter } from "../nodes/btree.cp";
import { OrdMap, OrdMapKeys, OrdMapPool } from "./map.cp";

/// Memory pool for `OrdSet<A>` B-Tree nodes.
/// Mirrors `im::ordset::Pool<A>`.
pub struct OrdSetPool<A> {
    pub inner: OrdMapPool<A, u8>,

    pub static fn new(size: usize): OrdSetPool<A> {
        return OrdSetPool<A> {
            inner: OrdMapPool<A, u8>.new(size),
        };
    }

    pub static fn default(): OrdSetPool<A> {
        return OrdSetPool<A>.new(POOL_SIZE);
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

/// Tag classifying a difference between two `OrdSet<A>` sets.
pub enum OrdSetDiffKind {
    Insert,
    Remove,
}

/// A single difference item between two `OrdSet<A>` sets, in sorted order.
pub struct OrdSetDiffItem<A> {
    pub kind: OrdSetDiffKind,
    pub value: A,
}

/// Sorted difference iterator between two `OrdSet<A>` sets.
pub struct OrdSetDiffIter<A> {
    pub items: std.ArrayListUnmanaged(OrdSetDiffItem<A>),
    pub index: usize,
    pub allocator: std.mem.Allocator,

    pub fn next(*_): OrdSetDiffItem<A>? {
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

/// Result of `OrdSet.split(pivot)`: `(left (< pivot), right (>= pivot))`.
pub struct OrdSetSplitResult<A> {
    pub left: OrdSet<A>,
    pub right: OrdSet<A>,
}

/// Double-ended in-order iterator over elements of an `OrdSet<A>`.
pub struct OrdSetIter<A> {
    pub inner: OrdMapKeys<A, u8>,

    pub fn next(*_): (*const A)? {
        return _.inner.next();
    }

    pub fn nextBack(*_): (*const A)? {
        return _.inner.nextBack();
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn sizeHint(): SizeHint {
        return _.inner.sizeHint();
    }
}

/// Double-ended range-bounded iterator over elements of an `OrdSet<A>`.
pub struct OrdSetRangedIter<A> {
    pub inner: BTreeRangedIter<A, u8>,

    pub fn next(*_): (*const A)? {
        if (kv := _.inner.next()) {
            return &kv.key;
        }
        return null;
    }

    pub fn nextBack(*_): (*const A)? {
        if (kv := _.inner.nextBack()) {
            return &kv.key;
        }
        return null;
    }
}

/// Persistent immutable ordered set backed by a 64-way B-Tree (`OrdMap<A, u8>`).
///
/// Mirrors `im::OrdSet<A>`.
pub struct OrdSet<A> {
    pub map: OrdMap<A, u8>,

    /// Construct an empty `OrdSet<A>`.
    pub static fn new(): OrdSet<A> {
        return OrdSet<A> {
            map: OrdMap<A, u8>.new(),
        };
    }

    /// Construct an empty `OrdSet<A>` with an explicit allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator): OrdSet<A> {
        return OrdSet<A> {
            map: OrdMap<A, u8>.withAllocator(allocator),
        };
    }

    /// Default empty constructor.
    pub static fn default(): OrdSet<A> {
        return OrdSet<A>.new();
    }

    /// Construct a single-element `OrdSet<A>`.
    pub static fn unit(value: A): !OrdSet<A> {
        return OrdSet<A> {
            map: try OrdMap<A, u8>.unit(value, 0),
        };
    }

    /// Construct an `OrdSet<A>` from a slice of elements.
    pub static fn fromSlice(items: []const A): !OrdSet<A> {
        return OrdSet<A>.fromSliceWithAllocator(std.heap.page_allocator, items);
    }

    /// Construct an `OrdSet<A>` from a slice of elements with a custom allocator.
    pub static fn fromSliceWithAllocator(allocator: std.mem.Allocator, items: []const A): !OrdSet<A> {
        let s = OrdSet<A>.withAllocator(allocator);
        let i: usize = 0;
        while (i < items.len) {
            * = try s.insert(items[i]);
            i += 1;
        }
        return s;
    }

    /// Clone this `OrdSet<A>` in O(1) time via structural sharing.
    pub fn clone(): OrdSet<A> {
        return OrdSet<A> {
            map: _.map.clone(),
        };
    }

    /// Release all heap-allocated nodes owned by this set.
    pub fn deinit(*_) {
        _.map.deinit();
    }

    /// Discard all elements in this set.
    pub fn clear(*_) {
        _.map.clear();
    }

    /// Return the number of elements in this set.
    pub fn len(): usize {
        return _.map.len();
    }

    /// Return true if this set is empty.
    pub fn isEmpty(): bool {
        return _.map.isEmpty();
    }

    /// Pointer-identity check: returns true if both sets share the exact same root node.
    pub fn ptrEq(other: *const OrdSet<A>): bool {
        return _.map.ptrEq(&other.map);
    }

    /// Insert `value` into this set. Returns the previous value if it was already present,
    /// or `null` if newly inserted.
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

    /// Return a new set with `value` inserted without mutating `self`.
    pub fn update(value: A): !OrdSet<A> {
        let next_set = _.clone();
        * = try next_set.insert(value);
        return next_set;
    }

    /// Return a new set with `value` removed without mutating `self`.
    pub fn without(value: A): !OrdSet<A> {
        let next_set = _.clone();
        * = try next_set.remove(value);
        return next_set;
    }

    /// Return a read-only pointer to the smallest element, or `null` if empty.
    pub fn getMin(): (*const A)? {
        if (kv := _.map.getMin()) {
            return &kv.key;
        }
        return null;
    }

    /// Return a read-only pointer to the largest element, or `null` if empty.
    pub fn getMax(): (*const A)? {
        if (kv := _.map.getMax()) {
            return &kv.key;
        }
        return null;
    }

    /// Return a read-only pointer to the greatest element `<= value`.
    pub fn getPrev(value: A): (*const A)? {
        if (kv := _.map.getPrev(value)) {
            return &kv.key;
        }
        return null;
    }

    /// Return a read-only pointer to the smallest element `>= value`.
    pub fn getNext(value: A): (*const A)? {
        if (kv := _.map.getNext(value)) {
            return &kv.key;
        }
        return null;
    }

    /// Remove and return the smallest element, or `null` if empty.
    pub fn removeMin(*_): !A? {
        if (kv := try _.map.removeMinWithKey()) {
            return kv.key;
        }
        return null;
    }

    /// Remove and return the largest element, or `null` if empty.
    pub fn removeMax(*_): !A? {
        if (kv := try _.map.removeMaxWithKey()) {
            return kv.key;
        }
        return null;
    }

    /// Split this set at `pivot` into `(left (< pivot), right (>= pivot))`.
    pub fn split(pivot: A): !OrdSetSplitResult<A> {
        const sp = try _.map.split(pivot);
        return OrdSetSplitResult<A> {
            left: OrdSet<A> { map: sp.left },
            right: OrdSet<A> { map: sp.right },
        };
    }

    /// Return a double-ended range iterator yielding elements inside `bounds`.
    pub fn range(bounds: KeyRange<A>): OrdSetRangedIter<A> {
        return OrdSetRangedIter<A> {
            inner: _.map.range(bounds),
        };
    }

    /// Construct the set union `self ∪ other`.
    pub fn unionSet(other: *const OrdSet<A>): !OrdSet<A> {
        return OrdSet<A> {
            map: try _.map.unionMap(&other.map),
        };
    }

    /// Construct the union of a slice of `OrdSet<A>` sets.
    pub static fn unions(sets: []const OrdSet<A>): !OrdSet<A> {
        let out = OrdSet<A>.new();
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
    pub fn intersection(other: *const OrdSet<A>): !OrdSet<A> {
        return OrdSet<A> {
            map: try _.map.intersection(&other.map),
        };
    }

    /// Construct the set difference `self \ other`.
    pub fn difference(other: *const OrdSet<A>): !OrdSet<A> {
        return OrdSet<A> {
            map: try _.map.relativeComplement(&other.map),
        };
    }

    /// Alias for `difference` (`self \ other`).
    pub fn relativeComplement(other: *const OrdSet<A>): !OrdSet<A> {
        return _.difference(other);
    }

    /// Construct the symmetric difference `(self \ other) ∪ (other \ self)`.
    pub fn symmetricDifference(other: *const OrdSet<A>): !OrdSet<A> {
        return OrdSet<A> {
            map: try _.map.symmetricDifference(&other.map),
        };
    }

    /// Return true if every element of `self` is in `other` (`self ⊆ other`).
    pub fn isSubset(other: *const OrdSet<A>): bool {
        return _.map.isSubmap(&other.map);
    }

    /// Return true if `self` is a strict subset of `other` (`self ⊂ other`).
    pub fn isProperSubset(other: *const OrdSet<A>): bool {
        return _.map.isProperSubmap(&other.map);
    }

    /// Return true if `self` and `other` share no common elements (`self ∩ other == ∅`).
    pub fn isDisjoint(other: *const OrdSet<A>): bool {
        let it = _.iter();
        while (ptr := it.next()) {
            if (other.contains(ptr.*)) return false;
        }
        return true;
    }

    /// Retain only elements satisfying `pred(value) == true`.
    pub fn retain(*_, pred: fn(A): bool): !void {
        let kept = OrdSet<A>.withAllocator(_.map.allocator);
        let it = _.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) {
                * = try kept.insert(ptr.*);
            }
        }
        _.deinit();
        _.* = kept;
    }

    /// Return a double-ended in-order iterator over all elements in this set.
    pub fn iter(): OrdSetIter<A> {
        return OrdSetIter<A> {
            inner: _.map.keys(),
        };
    }

    /// Compute the sorted differences needed to transform `self` into `other`.
    pub fn diff(other: *const OrdSet<A>): !OrdSetDiffIter<A> {
        let items: std.ArrayListUnmanaged(OrdSetDiffItem<A>) = .empty;
        errdefer items.deinit(_.map.allocator);

        if (!_.ptrEq(other)) {
            let it1 = _.iter();
            let it2 = other.iter();
            let cur1 = it1.next();
            let cur2 = it2.next();

            while (cur1 != null || cur2 != null) {
                if (a := cur1) {
                    if (b := cur2) {
                        switch (KeyOps<A>.cmp(a.*, b.*)) {
                            .Less => {
                                items.append(_.map.allocator, OrdSetDiffItem<A> {
                                    kind: OrdSetDiffKind.Remove,
                                    value: a.*,
                                }) catch return ImError.OutOfMemory;
                                cur1 = it1.next();
                            },
                            .Greater => {
                                items.append(_.map.allocator, OrdSetDiffItem<A> {
                                    kind: OrdSetDiffKind.Insert,
                                    value: b.*,
                                }) catch return ImError.OutOfMemory;
                                cur2 = it2.next();
                            },
                            .Equal => {
                                cur1 = it1.next();
                                cur2 = it2.next();
                            },
                        }
                    } else {
                        items.append(_.map.allocator, OrdSetDiffItem<A> {
                            kind: OrdSetDiffKind.Remove,
                            value: a.*,
                        }) catch return ImError.OutOfMemory;
                        cur1 = it1.next();
                    }
                } else if (b := cur2) {
                    items.append(_.map.allocator, OrdSetDiffItem<A> {
                        kind: OrdSetDiffKind.Insert,
                        value: b.*,
                    }) catch return ImError.OutOfMemory;
                    cur2 = it2.next();
                }
            }
        }

        return OrdSetDiffIter<A> {
            items: items,
            index: 0,
            allocator: _.map.allocator,
        };
    }

    /// Structural equality check against `other`.
    pub fn eql(other: *const OrdSet<A>): bool {
        return _.map.eql(&other.map);
    }

    /// Lexicographical comparison against `other` in sorted order.
    pub fn cmp(other: *const OrdSet<A>): Ordering {
        return _.map.cmp(&other.map);
    }
}
