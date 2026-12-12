// Implementation of `DisjointSets`, to store disjoint sets and provide efficient operations
// to merge sets and find representative members.
// Ported from `crates.io/cranelift-isle@0.138.1/src/disjointsets.rs`.

const std = @import("std");

/// Node entry in the disjoint-set forest storing `(parent, rank)`.
pub struct DisjointNode<T> {
    pub parent: T;
    pub rank: u8 = 0;
}

/// Stores disjoint sets and provides efficient operations to merge two sets, and to find a
/// representative member of a set given any member of that set. Sets always have at least two
/// members and can only be formed by the `merge` operation.
pub struct DisjointSets<T> {
    pub parent: std.AutoHashMapUnmanaged(T, T) = std.AutoHashMapUnmanaged(T, T).empty;
    pub ranks: std.AutoHashMapUnmanaged(T, u8) = std.AutoHashMapUnmanaged(T, u8).empty;

    /// Construct an empty `DisjointSets`.
    pub static fn empty(): DisjointSets<T> {
        return DisjointSets<T> {};
    }

    /// Free memory owned by the internal maps.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parent.deinit(alloc);
        _.ranks.deinit(alloc);
    }

    /// Clone this disjoint-set structure.
    pub fn clone(alloc: std.mem.Allocator): !DisjointSets<T> {
        let p = try _.parent.clone(alloc);
        errdefer p.deinit(alloc);
        let r = try _.ranks.clone(alloc);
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

        let rx: T = undefined;
        let rx_rank: u8 = 0;
        if (found_x := _.findMut(x_in)) {
            rx = found_x;
            rx_rank = _.ranks.get(rx) orelse 0;
        } else {
            rx = x_in;
            rx_rank = 0;
            try _.parent.put(alloc, x_in, x_in);
            try _.ranks.put(alloc, x_in, 0);
        }

        let ry: T = undefined;
        let ry_rank: u8 = 0;
        if (found_y := _.findMut(y_in)) {
            ry = found_y;
            ry_rank = _.ranks.get(ry) orelse 0;
        } else {
            ry = y_in;
            ry_rank = 0;
            try _.parent.put(alloc, y_in, y_in);
            try _.ranks.put(alloc, y_in, 0);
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
    pub fn removeSetOf(*_, alloc: std.mem.Allocator, x: T): !std.ArrayListUnmanaged(T) {
        let set = std.ArrayListUnmanaged(T).empty;
        errdefer set.deinit(alloc);

        if (root := _.findMut(x)) {
            let all_keys = std.ArrayListUnmanaged(T).empty;
            defer all_keys.deinit(alloc);

            let it = _.parent.keyIterator();
            while (k := it.next()) {
                try all_keys.append(alloc, k.*);
            }

            for (y of all_keys.items) {
                if (ry := _.findMut(y)) {
                    if (ry == root) {
                        try set.append(alloc, y);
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
        return set;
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
