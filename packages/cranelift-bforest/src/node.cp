// B+-tree inner, leaf, and free node data structures and rebalancing operations.
// Ported 1:1 from `cranelift-bforest@0.138.1/src/node.rs`.

const std = @import("std");
import { INNER_KEYS, INNER_SIZE, Node, sliceInsert, sliceShift } from "./common.cp";

/// The health status returned after removing an entry from a B+-tree node.
/// Mirrors Rust `cranelift_bforest::node::Removed`.
pub enum Removed: u8 {
    /// An entry was removed and the node is still at or above half capacity.
    Healthy = 0,
    /// The rightmost entry was removed and the node is still at or above half capacity.
    Rightmost = 1,
    /// The node has fallen below half capacity and should be balanced with its right sibling.
    Underflow = 2,
    /// The last entry was removed (for an inner node, `keys` is empty with a single child left).
    Empty = 3,
}

/// Compute `Removed` health status from the removed index, resulting entry count, and capacity.
pub fn removedStatus(removed_idx: usize, new_size: usize, cap: usize): Removed {
    if (2 * new_size >= cap) {
        if (removed_idx == new_size) {
            return Removed.Rightmost;
        }
        return Removed.Healthy;
    } else if (new_size > 0) {
        return Removed.Underflow;
    }
    return Removed.Empty;
}

/// Find the optimal split position for halving a full node of capacity `cap`
/// to recover from a failed insertion at `ins`.
pub fn splitPos(cap: usize, ins: usize): usize {
    if (ins <= cap / 2) {
        return cap / 2;
    }
    return (cap + 1) / 2;
}

/// Discriminant for `NodeData` variants.
pub enum NodeKind: u8 {
    /// Internal routing node with `size` discriminator keys and `size + 1` child `Node`s.
    Inner = 0,
    /// Leaf node storing `size` sorted `(key, value)` pairs.
    Leaf = 1,
    /// Unused node linked onto the `NodePool` free list.
    Free = 2,
}

/// Slice pair `(keys, tree)` borrowed from an `Inner` node.
pub fn InnerSlices(comptime K: type): type {
    return struct {
        pub keys: []const K,
        pub tree: []const Node,
    };
}

/// Shared slice pair `(keys, vals)` borrowed from a `Leaf` node.
pub fn LeafSlices(comptime K: type, comptime V: type): type {
    return struct {
        pub keys: []const K,
        pub vals: []const V,
    };
}

/// Mutable slice pair `(keys, vals)` borrowed from a `Leaf` node.
pub fn LeafSlicesMut(comptime K: type, comptime V: type): type {
    return struct {
        pub keys: []K,
        pub vals: []V,
    };
}

/// The result of splitting off the second half of a full node.
/// Mirrors Rust `cranelift_bforest::node::SplitOff<F>`.
pub fn SplitOff(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type {
    return struct {
        /// Number of entries remaining in the LHS node.
        pub lhs_entries: usize,
        /// Number of entries moved to the new RHS node.
        pub rhs_entries: usize,
        /// Critical key separating LHS (`< crit_key`) from RHS (`>= crit_key`).
        pub crit_key: K,
        /// Node data for the newly split RHS node.
        pub rhs_data: NodeData(K, V, LEAF_CAP),
    };
}

/// A B+-tree node storing either an `Inner`, `Leaf`, or `Free` variant.
///
/// Mirrors Rust `cranelift_bforest::node::NodeData<F>`.
pub fn NodeData(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type {
    return struct {
        const Self = @This();
        pub const SplitResult = SplitOff(K, V, LEAF_CAP);
        pub const InnerView = InnerSlices(K);
        pub const LeafView = LeafSlices(K, V);
        pub const LeafViewMut = LeafSlicesMut(K, V);

        pub kind: NodeKind,
        pub size: u8,
        pub inner_keys: [INNER_KEYS]K,
        pub inner_tree: [INNER_SIZE]Node,
        pub leaf_keys: [LEAF_CAP]K,
        pub leaf_vals: [LEAF_CAP]V,
        pub free_next: Node?,

        /// Create a `Free` node pointing to `next_free`.
        pub static fn freeNode(next_free: Node?): Self {
            return Self {
                kind: NodeKind.Free,
                size: 0,
                inner_keys: undefined,
                inner_tree: undefined,
                leaf_keys: undefined,
                leaf_vals: undefined,
                free_next: next_free,
            };
        }

        /// Create an `Inner` node with a single discriminator `key` and two sub-trees `(left, right)`.
        pub static fn inner(left: Node, key: K, right: Node): Self {
            let n = Self {
                kind: NodeKind.Inner,
                size: 1,
                inner_keys: undefined,
                inner_tree: undefined,
                leaf_keys: undefined,
                leaf_vals: undefined,
                free_next: null,
            };
            let i: usize = 0;
            while (i < INNER_KEYS) {
                n.inner_keys[i] = key;
                i += 1;
            }
            let j: usize = 0;
            while (j < INNER_SIZE) {
                n.inner_tree[j] = right;
                j += 1;
            }
            n.inner_tree[0] = left;
            return n;
        }

        /// Create a `Leaf` node with a single `(key, value)` pair.
        pub static fn leaf(key: K, value: V): Self {
            let n = Self {
                kind: NodeKind.Leaf,
                size: 1,
                inner_keys: undefined,
                inner_tree: undefined,
                leaf_keys: undefined,
                leaf_vals: undefined,
                free_next: null,
            };
            let i: usize = 0;
            while (i < LEAF_CAP) {
                n.leaf_keys[i] = key;
                n.leaf_vals[i] = value;
                i += 1;
            }
            return n;
        }

        /// Return `true` if this is a free/unused node.
        pub fn isFree(): bool {
            return _.kind == NodeKind.Free;
        }

        /// Get the number of entries in this node (`size + 1` children for `Inner`, `size` pairs for `Leaf`).
        pub fn entries(): usize {
            if (_.kind == NodeKind.Inner) {
                return @as(usize, @intCast(_.size)) + 1;
            } else if (_.kind == NodeKind.Leaf) {
                return @as(usize, @intCast(_.size));
            }
            @panic("freed node");
        }

        /// Unwrap an `Inner` node into `(keys[0..size], tree[0..size+1])`.
        pub static fn unwrapInnerRef(nd: *const Self): InnerView {
            std.debug.assert(nd.kind == NodeKind.Inner);
            const sz = @as(usize, @intCast(nd.size));
            return InnerView {
                keys: nd.inner_keys[0..sz],
                tree: nd.inner_tree[0..(sz + 1)],
            };
        }

        pub static fn unwrapLeafRef(nd: *const Self): LeafView {
            std.debug.assert(nd.kind == NodeKind.Leaf);
            const sz = @as(usize, @intCast(nd.size));
            return LeafView {
                keys: nd.leaf_keys[0..sz],
                vals: nd.leaf_vals[0..sz],
            };
        }

        pub fn unwrapInner(): InnerView {
            std.debug.assert(_.kind == NodeKind.Inner);
            const sz = @as(usize, @intCast(_.size));
            return InnerView {
                keys: _.inner_keys[0..sz],
                tree: _.inner_tree[0 .. sz + 1],
            };
        }

        /// Unwrap a `Leaf` node into read-only `(keys[0..size], vals[0..size])`.
        pub fn unwrapLeaf(): LeafView {
            std.debug.assert(_.kind == NodeKind.Leaf);
            const sz = @as(usize, @intCast(_.size));
            return LeafView {
                keys: _.leaf_keys[0..sz],
                vals: _.leaf_vals[0..sz],
            };
        }

        /// Unwrap a `Leaf` node into mutable `(keys[0..size], vals[0..size])`.
        pub fn unwrapLeafMut(*_): LeafViewMut {
            std.debug.assert(_.kind == NodeKind.Leaf);
            const sz = @as(usize, @intCast(_.size));
            return LeafViewMut {
                keys: _.leaf_keys[0..sz],
                vals: _.leaf_vals[0..sz],
            };
        }

        /// Return the critical key for a non-empty `Leaf` node (its first key).
        pub fn leafCritKey(): K {
            std.debug.assert(_.kind == NodeKind.Leaf);
            std.debug.assert(_.size > 0);
            return _.leaf_keys[0];
        }

        /// Try to insert `(key, child)` at key-position `pos` in an `Inner` node.
        /// Inserts `key` at `inner_keys[pos]` and `child` at `inner_tree[pos + 1]`.
        /// Returns `false` without modifying the node if it is already full.
        pub fn tryInnerInsert(*_, pos: usize, key: K, child: Node): bool {
            std.debug.assert(_.kind == NodeKind.Inner);
            const sz = @as(usize, @intCast(_.size));
            std.debug.assert(sz <= INNER_KEYS);
            std.debug.assert(pos <= sz);
            if (sz >= INNER_KEYS) {
                return false;
            }
            _.size = @as(u8, @intCast(sz + 1));
            sliceInsert(K, _.inner_keys[0 .. sz + 1], pos, key);
            sliceInsert(Node, _.inner_tree[1 .. sz + 2], pos, child);
            return true;
        }

        /// Try to insert `(key, value)` at `pos` in a `Leaf` node.
        /// Returns `false` without modifying the node if it is already full.
        pub fn tryLeafInsert(*_, pos: usize, key: K, value: V): bool {
            std.debug.assert(_.kind == NodeKind.Leaf);
            const sz = @as(usize, @intCast(_.size));
            std.debug.assert(sz <= LEAF_CAP);
            std.debug.assert(pos <= sz);
            if (sz >= LEAF_CAP) {
                return false;
            }
            _.size = @as(u8, @intCast(sz + 1));
            sliceInsert(K, _.leaf_keys[0 .. sz + 1], pos, key);
            sliceInsert(V, _.leaf_vals[0 .. sz + 1], pos, value);
            return true;
        }

        /// Split off the second half of a full `Inner` or `Leaf` node, biased toward an even split
        /// after retrying the failed insertion at `insert_index`.
        pub fn split(*_, insert_index: usize): SplitResult {
            if (_.kind == NodeKind.Inner) {
                std.debug.assert(@as(usize, @intCast(_.size)) == INNER_KEYS);
                const l_ents = splitPos(INNER_SIZE, insert_index + 1);
                const r_ents = INNER_SIZE - l_ents;

                _.size = @as(u8, @intCast(l_ents - 1));

                let rhs = Self {
                    kind: NodeKind.Inner,
                    size: @as(u8, @intCast(r_ents - 1)),
                    inner_keys: _.inner_keys,
                    inner_tree: _.inner_tree,
                    leaf_keys: undefined,
                    leaf_vals: undefined,
                    free_next: null,
                };
                let i: usize = 0;
                while (i < r_ents - 1) {
                    rhs.inner_keys[i] = _.inner_keys[l_ents + i];
                    i += 1;
                }
                let j: usize = 0;
                while (j < r_ents) {
                    rhs.inner_tree[j] = _.inner_tree[l_ents + j];
                    j += 1;
                }
                return SplitResult {
                    lhs_entries: l_ents,
                    rhs_entries: r_ents,
                    crit_key: _.inner_keys[l_ents - 1],
                    rhs_data: rhs,
                };
            } else if (_.kind == NodeKind.Leaf) {
                std.debug.assert(@as(usize, @intCast(_.size)) == LEAF_CAP);
                const l_size = splitPos(LEAF_CAP, insert_index);
                const r_size = LEAF_CAP - l_size;

                _.size = @as(u8, @intCast(l_size));

                let rhs = Self {
                    kind: NodeKind.Leaf,
                    size: @as(u8, @intCast(r_size)),
                    inner_keys: undefined,
                    inner_tree: undefined,
                    leaf_keys: _.leaf_keys,
                    leaf_vals: _.leaf_vals,
                    free_next: null,
                };
                let i: usize = 0;
                while (i < r_size) {
                    rhs.leaf_keys[i] = _.leaf_keys[l_size + i];
                    rhs.leaf_vals[i] = _.leaf_vals[l_size + i];
                    i += 1;
                }
                return SplitResult {
                    lhs_entries: l_size,
                    rhs_entries: r_size,
                    crit_key: _.leaf_keys[l_size],
                    rhs_data: rhs,
                };
            }
            @panic("Expected inner or leaf node");
        }

        /// Remove the sub-tree at `pos` from this `Inner` node and return its health status.
        pub fn innerRemove(*_, pos: usize): Removed {
            std.debug.assert(_.kind == NodeKind.Inner);
            const ents = @as(usize, @intCast(_.size)) + 1;
            std.debug.assert(ents <= INNER_SIZE);
            std.debug.assert(pos < ents);
            _.size = @as(u8, @truncate(ents -% 2));
            if (ents > 1) {
                const kstart = if (pos > 0) pos - 1 else 0;
                sliceShift(K, _.inner_keys[kstart .. ents - 1], 1);
            }
            sliceShift(Node, _.inner_tree[pos..ents], 1);
            return removedStatus(pos, ents - 1, INNER_SIZE);
        }

        /// Remove the key-value pair at `pos` from this `Leaf` node and return its health status.
        pub fn leafRemove(*_, pos: usize): Removed {
            std.debug.assert(_.kind == NodeKind.Leaf);
            const sz = @as(usize, @intCast(_.size));
            std.debug.assert(pos < sz);
            _.size -= 1;
            sliceShift(K, _.leaf_keys[pos..sz], 1);
            sliceShift(V, _.leaf_vals[pos..sz], 1);
            return removedStatus(pos, sz - 1, LEAF_CAP);
        }

        /// Balance this underflowed node with its right sibling `rhs`.
        ///
        /// Either:
        /// 1. Merges all entries into `rhs` (leaving `self` empty) and returns `null`, or
        /// 2. Distributes entries evenly from `rhs` into `self` and returns the new critical key for `rhs`.
        pub fn balance(*_, crit_key: K, rhs: *Self): K? {
            if (_.kind == NodeKind.Inner and rhs.kind == NodeKind.Inner) {
                const l_ents = @as(usize, @intCast(_.size)) + 1;
                const r_ents = @as(usize, @intCast(rhs.size)) + 1;
                const ents = l_ents + r_ents;

                if (ents <= INNER_SIZE) {
                    _.size = 0;
                    _.inner_keys[l_ents - 1] = crit_key;
                    let i: usize = 0;
                    while (i < r_ents - 1) {
                        _.inner_keys[l_ents + i] = rhs.inner_keys[i];
                        i += 1;
                    }
                    let k: usize = 0;
                    while (k < ents - 1) {
                        rhs.inner_keys[k] = _.inner_keys[k];
                        k += 1;
                    }
                    let j: usize = 0;
                    while (j < r_ents) {
                        _.inner_tree[l_ents + j] = rhs.inner_tree[j];
                        j += 1;
                    }
                    let m: usize = 0;
                    while (m < ents) {
                        rhs.inner_tree[m] = _.inner_tree[m];
                        m += 1;
                    }
                    rhs.size = @as(u8, @intCast(ents - 1));
                    return null;
                } else {
                    const r_goal = ents / 2;
                    const l_goal = ents - r_goal;
                    std.debug.assert(l_goal > l_ents);

                    _.inner_keys[l_ents - 1] = crit_key;
                    const move_keys = l_goal - 1 - l_ents;
                    let i: usize = 0;
                    while (i < move_keys) {
                        _.inner_keys[l_ents + i] = rhs.inner_keys[i];
                        i += 1;
                    }
                    const move_trees = l_goal - l_ents;
                    let j: usize = 0;
                    while (j < move_trees) {
                        _.inner_tree[l_ents + j] = rhs.inner_tree[j];
                        j += 1;
                    }
                    _.size = @as(u8, @intCast(l_goal - 1));

                    const shift_n = r_ents - r_goal;
                    const new_crit = rhs.inner_keys[shift_n - 1];
                    sliceShift(K, rhs.inner_keys[0 .. r_ents - 1], shift_n);
                    sliceShift(Node, rhs.inner_tree[0..r_ents], shift_n);
                    rhs.size = @as(u8, @intCast(r_goal - 1));
                    return new_crit;
                }
            } else if (_.kind == NodeKind.Leaf and rhs.kind == NodeKind.Leaf) {
                const l_ents = @as(usize, @intCast(_.size));
                const r_ents = @as(usize, @intCast(rhs.size));
                const ents = l_ents + r_ents;

                if (ents <= LEAF_CAP) {
                    _.size = 0;
                    let i: usize = 0;
                    while (i < r_ents) {
                        _.leaf_keys[l_ents + i] = rhs.leaf_keys[i];
                        _.leaf_vals[l_ents + i] = rhs.leaf_vals[i];
                        i += 1;
                    }
                    let k: usize = 0;
                    while (k < ents) {
                        rhs.leaf_keys[k] = _.leaf_keys[k];
                        rhs.leaf_vals[k] = _.leaf_vals[k];
                        k += 1;
                    }
                    rhs.size = @as(u8, @intCast(ents));
                    return null;
                } else {
                    const r_goal = ents / 2;
                    const l_goal = ents - r_goal;
                    std.debug.assert(l_goal > l_ents);

                    const move_n = l_goal - l_ents;
                    let i: usize = 0;
                    while (i < move_n) {
                        _.leaf_keys[l_ents + i] = rhs.leaf_keys[i];
                        _.leaf_vals[l_ents + i] = rhs.leaf_vals[i];
                        i += 1;
                    }
                    _.size = @as(u8, @intCast(l_goal));

                    const shift_n = r_ents - r_goal;
                    sliceShift(K, rhs.leaf_keys[0..r_ents], shift_n);
                    sliceShift(V, rhs.leaf_vals[0..r_ents], shift_n);
                    rhs.size = @as(u8, @intCast(r_goal));
                    return rhs.leaf_keys[0];
                }
            }
            @panic("Mismatched nodes in balance()");
        }
    };
}
