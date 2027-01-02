// Implementation of `DisjointSets`, to store disjoint sets and provide efficient operations
// to merge sets and find representative members.
// Ported from `crates.io/cranelift-isle@0.138.1/src/disjointsets.rs`.

const std = @import("std");
import { ManagedAutoMap, ManagedVec } from "cap:col";

/// Node entry in the disjoint-set forest storing `(parent, rank)`.
pub struct DisjointNode<T> {
    pub parent: T;
    pub rank: u8 = 0;
}

/// Owned result of `DisjointSets.removeSetOf`, compatible with `removed.items` and `removed.deinit(alloc)`.
pub struct RemovedSet<T> {
    inner: ManagedVec<T>,
    pub items: []T = &.{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.inner.deinit();
        _.items = &.{};
    }
}

/// Stores disjoint sets and provides efficient operations to merge two sets, and to find a
/// representative member of a set given any member of that set. Sets always have at least two
/// members and can only be formed by the `merge` operation.
pub struct DisjointSets<T> {
    pub parent: ManagedAutoMap<T, T> = ManagedAutoMap<T, T>.init(std.heap.page_allocator);
    pub ranks: ManagedAutoMap<T, u8> = ManagedAutoMap<T, u8>.init(std.heap.page_allocator);

    /// Construct an empty `DisjointSets`.
    pub static fn empty(): DisjointSets<T> {
        return DisjointSets<T> {};
    }

    /// Free memory owned by the internal maps.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.parent.deinit();
        _.ranks.deinit();
    }

    /// Clone this disjoint-set structure.
    pub fn clone(alloc: std.mem.Allocator): !DisjointSets<T> {
        let p = ManagedAutoMap<T, T>.init(alloc);
        let slot: usize = 0;
        const pcap = _.parent.slotCount();
        while (slot < pcap) : (slot += 1) {
            if (_.parent.isOccupied(slot)) {
                try p.put(_.parent.keyAt(slot), _.parent.valueAt(slot));
            }
        }
        let r = ManagedAutoMap<T, u8>.init(alloc);
        slot = 0;
        const rcap = _.ranks.slotCount();
        while (slot < rcap) : (slot += 1) {
            if (_.ranks.isOccupied(slot)) {
                try r.put(_.ranks.keyAt(slot), _.ranks.valueAt(slot));
            }
        }
        return DisjointSets<T> {
            parent: p,
            ranks: r,
        };
    }

    /// Find a representative member of the set containing `x`, performing path halving to speed up
    /// future queries. Returns `null` if `x` has not been merged with any other item.
    pub fn findMut(*_, x_in: T): T? {
        let x = x_in;
        while (p := _.parent.get(x)) {
            if (p == x) {
                return x;
            }
            const grandparent = _.parent.get(p) orelse return p;
            if (entry := _.parent.getPtr(x)) {
                entry.* = grandparent;
            }
            x = grandparent;
        }
        return null;
    }

    /// Find a representative member of the set containing `x` without mutating the structure.
    /// Returns `null` if `x` has not been merged with any other item.
    pub fn find(x_in: T): T? {
        let x = x_in;
        while (p := _.parent.get(x)) {
            if (p == x) {
                return x;
            }
            x = p;
        }
        return null;
    }

    /// Merge the set containing `x` with the set containing `y`.
    /// Asserts that `x != y`.
    pub fn merge(*_, alloc: std.mem.Allocator, x_in: T, y_in: T): !void {
        std.debug.assert(x_in != y_in);
        if (_.parent.capacity() == 0) {
            _.parent.alloc = alloc;
        }
        if (_.ranks.capacity() == 0) {
            _.ranks.alloc = alloc;
        }

        let rx: T = undefined;
        let rx_rank: u8 = 0;
        if (found_x := _.findMut(x_in)) {
            rx = found_x;
            rx_rank = _.ranks.get(rx) orelse 0;
        } else {
            rx = x_in;
            rx_rank = 0;
            try _.parent.put(x_in, x_in);
            try _.ranks.put(x_in, 0);
        }

        let ry: T = undefined;
        let ry_rank: u8 = 0;
        if (found_y := _.findMut(y_in)) {
            ry = found_y;
            ry_rank = _.ranks.get(ry) orelse 0;
        } else {
            ry = y_in;
            ry_rank = 0;
            try _.parent.put(y_in, y_in);
            try _.ranks.put(y_in, 0);
        }

        if (rx == ry) {
            return;
        }

        if (rx_rank < ry_rank) {
            const tmp_r = rx;
            rx = ry;
            ry = tmp_r;
            const tmp_k = rx_rank;
            rx_rank = ry_rank;
            ry_rank = tmp_k;
        }

        if (y_ptr := _.parent.getPtr(ry)) {
            y_ptr.* = rx;
        }
        if (rx_rank == ry_rank) {
            if (r_ptr := _.ranks.getPtr(rx)) {
                r_ptr.* = r_ptr.* +| 1;
            }
        }
    }

    /// Returns whether `x` and `y` have been merged into the same set.
    /// If either is not part of any set, returns `false`.
    pub fn inSameSet(x: T, y: T): bool {
        const rx = _.find(x) orelse return false;
        const ry = _.find(y) orelse return false;
        return rx == ry;
    }

    /// Remove the set containing `x` and return all members of that set in ascending order.
    pub fn removeSetOf(*_, alloc: std.mem.Allocator, x: T): !RemovedSet<T> {
        let set = ManagedVec<T>.init(alloc);

        if (root := _.findMut(x)) {
            let all_keys = ManagedVec<T>.init(alloc);
            let slot: usize = 0;
            const cap = _.parent.slotCount();
            while (slot < cap) : (slot += 1) {
                if (_.parent.isOccupied(slot)) {
                    try all_keys.push(_.parent.keyAt(slot));
                }
            }

            for (y of all_keys.items) {
                if (ry := _.findMut(y)) {
                    if (ry == root) {
                        try set.push(y);
                    }
                }
            }

            for (y of set.items) {
                * = _.parent.remove(y);
                * = _.ranks.remove(y);
            }

            // Insertion sort in ascending order.
            let i: usize = 1;
            while (i < set.items.len) {
                const key = set.items[i];
                let j = i;
                while (j > 0 and set.items[j - 1] > key) {
                    set.items[j] = set.items[j - 1];
                    j -= 1;
                }
                set.items[j] = key;
                i += 1;
            }
        }
        let out = RemovedSet<T> { inner: set };
        out.items = out.inner.items;
        return out;
    }

    /// Returns true if there are no sets.
    pub fn isEmpty(): bool {
        return _.parent.count() == 0;
    }

    /// Returns the total number of elements in all sets.
    pub fn len(): usize {
        return _.parent.count();
    }
}
