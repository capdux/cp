// Root-to-leaf cursor path for B+-tree traversal, splitting, removal, and rebalancing.
// Ported 1:1 from `cranelift-bforest@0.138.1/src/path.rs`.

const std = @import("std");
import {
    binarySearchWith,
    KeyValue,
    MAX_PATH,
    Node,
    sliceInsert,
    sliceShift,
} from "./common.cp";
import { NodeData, NodeKind, Removed } from "./node.cp";
import { NodePool } from "./pool.cp";

/// Leaf position `(node, entry)` returned by `Path.leafPos`.
pub struct LeafPos {
    pub node: Node,
    pub entry: usize,
}

/// Right sibling descriptor `(crit_key, node)` returned by `Path.rightSibling`.
pub fn RightSibling(comptime K: type): type {
    return struct {
        pub crit_key: K,
        pub node: Node,
    };
}

/// A path from the root of a B+-tree to a leaf node.
/// Mirrors Rust `cranelift_bforest::path::Path<F>`.
pub fn Path(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type {
    return struct {
        const Self = @This();
        pub const Pool = NodePool(K, V, LEAF_CAP);
        pub const Data = NodeData(K, V, LEAF_CAP);
        pub const Entry = KeyValue(K, V);
        pub const Sibling = RightSibling(K);

        /// Number of path entries including the root and leaf nodes (`0` = off-the-end).
        pub size: usize,
        /// Path of node references from root (`0`) to leaf (`size - 1`).
        pub nodes: [MAX_PATH]Node,
        /// Entry index within each node along the path.
        pub entries: [MAX_PATH]u8,

        /// Construct an empty ("off-the-end") `Path`.
        pub static fn defaultValue(): Self {
            let p = Self {
                size: 0,
                nodes: undefined,
                entries: undefined,
            };
            let i: usize = 0;
            while (i < MAX_PATH) {
                p.nodes[i] = Node.fromU32(0);
                p.entries[i] = 0;
                i += 1;
            }
            return p;
        }

        /// Search for `key` starting from `root` using comparator `comp`.
        ///
        /// If `key` is found, returns its value and leaves the path pointing at it.
        /// Otherwise returns `null` and leaves the path at the exact insertion position.
        pub fn find(
            *_,
            comptime C: type,
            key: K,
            root: Node,
            pool: *const Pool,
            comp: *const C,
        ): V? {
            let cur = root;
            let level: usize = 0;
            while (level < MAX_PATH) {
                _.size = level + 1;
                _.nodes[level] = cur;
                const nd = pool.atRef(cur);
                if (nd.kind == NodeKind.Inner) {
                    const view = NodeData(K, V, LEAF_CAP).unwrapInnerRef(nd);
                    const sr = binarySearchWith(K, C, comp, key, view.keys);
                    const child_idx = if (sr.found) sr.idx + 1 else sr.idx;
                    _.entries[level] = @as(u8, @intCast(child_idx));
                    cur = view.tree[child_idx];
                } else if (nd.kind == NodeKind.Leaf) {
                    const view = NodeData(K, V, LEAF_CAP).unwrapLeafRef(nd);
                    const sr = binarySearchWith(K, C, comp, key, view.keys);
                    _.entries[level] = @as(u8, @intCast(sr.idx));
                    if (sr.found) {
                        return view.vals[sr.idx];
                    }
                    return null;
                } else {
                    @panic("Free node reached from root in Path.find");
                }
                level += 1;
            }
            @panic("B+-tree exceeded MAX_PATH");
        }

        /// Move path to the first entry of the tree starting at `root` and return `(key, value)`.
        pub fn first(*_, root: Node, pool: *const Pool): Entry {
            let cur = root;
            let level: usize = 0;
            while (level < MAX_PATH) {
                _.size = level + 1;
                _.nodes[level] = cur;
                _.entries[level] = 0;
                const nd = pool.atRef(cur);
                if (nd.kind == NodeKind.Inner) {
                    cur = nd.inner_tree[0];
                } else if (nd.kind == NodeKind.Leaf) {
                    return Entry {
                        key: nd.leaf_keys[0],
                        value: nd.leaf_vals[0],
                    };
                } else {
                    @panic("Free node reached in Path.first");
                }
                level += 1;
            }
            @panic("B+-tree exceeded MAX_PATH");
        }

        /// Move this path to the next `(key, value)` pair and return it, or `null` at end.
        pub fn next(*_, pool: *const Pool): Entry? {
            if (lp := _.leafPos()) {
                const view = NodeData(K, V, LEAF_CAP).unwrapLeafRef(pool.atRef(lp.node));
                if (lp.entry + 1 < view.keys.len) {
                    _.entries[_.size - 1] += 1;
                    return Entry {
                        key: view.keys[lp.entry + 1],
                        value: view.vals[lp.entry + 1],
                    };
                }
            } else {
                return null;
            }
            const leaf_level = _.size - 1;
            if (n := _.nextNode(leaf_level, pool)) {
                const view = NodeData(K, V, LEAF_CAP).unwrapLeafRef(pool.atRef(n));
                return Entry {
                    key: view.keys[0],
                    value: view.vals[0],
                };
            }
            return null;
        }

        /// Move this path to the previous `(key, value)` pair and return it.
        /// If off-the-end (`size == 0`), moves to the last entry in the tree.
        /// If already at the first entry, leaves it there and returns `null`.
        pub fn prev(*_, root: Node, pool: *const Pool): Entry? {
            if (_.size == 0) {
                * = _.gotoSubtreeLast(0, root, pool);
                const lp = _.leafPos().?;
                const view = NodeData(K, V, LEAF_CAP).unwrapLeafRef(pool.atRef(lp.node));
                return Entry {
                    key: view.keys[lp.entry],
                    value: view.vals[lp.entry],
                };
            }
            if (lp := _.leafPos()) {
                if (lp.entry > 0) {
                    _.entries[_.size - 1] -= 1;
                    const view = NodeData(K, V, LEAF_CAP).unwrapLeafRef(pool.atRef(lp.node));
                    return Entry {
                        key: view.keys[lp.entry - 1],
                        value: view.vals[lp.entry - 1],
                    };
                }
            } else {
                return null;
            }
            if (n := _.prevLeaf(pool)) {
                const view = NodeData(K, V, LEAF_CAP).unwrapLeafRef(pool.atRef(n));
                const e = _.leafEntry();
                return Entry {
                    key: view.keys[e],
                    value: view.vals[e],
                };
            }
            return null;
        }

        /// Move path to the first entry of the next node at `level`, or reset `size = 0` if none.
        pub fn nextNode(*_, level: usize, pool: *const Pool): Node? {
            if (bl := _.rightSiblingBranchLevel(level, pool)) {
                const bview = NodeData(K, V, LEAF_CAP).unwrapInnerRef(pool.atRef(_.nodes[bl]));
                _.entries[bl] += 1;
                let cur = bview.tree[@as(usize, @intCast(_.entries[bl]))];
                let l: usize = bl + 1;
                while (l < level) {
                    _.nodes[l] = cur;
                    _.entries[l] = 0;
                    cur = NodeData(K, V, LEAF_CAP).unwrapInnerRef(pool.atRef(cur)).tree[0];
                    l += 1;
                }
                _.nodes[level] = cur;
                _.entries[level] = 0;
                return cur;
            }
            _.size = 0;
            return null;
        }

        /// Move the path to the last entry of the previous leaf node, or return `null` if at first leaf.
        fn prevLeaf(*_, pool: *const Pool): Node? {
            if (bl := _.leftSiblingBranchLevel(_.size - 1)) {
                const entry = _.entries[bl] - 1;
                _.entries[bl] = entry;
                const bview = NodeData(K, V, LEAF_CAP).unwrapInnerRef(pool.atRef(_.nodes[bl]));
                return _.gotoSubtreeLast(bl + 1, bview.tree[@as(usize, @intCast(entry))], pool);
            }
            return null;
        }

        /// Descend to the rightmost leaf entry of the sub-tree rooted at `(level, root)`.
        fn gotoSubtreeLast(*_, level: usize, root: Node, pool: *const Pool): Node {
            let cur = root;
            let l = level;
            while (l < MAX_PATH) {
                _.nodes[l] = cur;
                const nd = pool.atRef(cur);
                if (nd.kind == NodeKind.Inner) {
                    _.entries[l] = nd.size;
                    cur = nd.inner_tree[@as(usize, @intCast(nd.size))];
                } else if (nd.kind == NodeKind.Leaf) {
                    _.entries[l] = nd.size - 1;
                    _.size = l + 1;
                    return cur;
                } else {
                    @panic("Free node reached in gotoSubtreeLast");
                }
                l += 1;
            }
            @panic("B+-tree exceeded MAX_PATH");
        }

        /// Set a single-node path pointing at entry 0 of `root`.
        pub fn setRootNode(*_, root: Node) {
            _.size = 1;
            _.nodes[0] = root;
            _.entries[0] = 0;
        }

        /// Return the current leaf `(node, entry)`, or `null` if off-the-end.
        pub fn leafPos(): LeafPos? {
            if (_.size == 0) {
                return null;
            }
            const i = _.size - 1;
            return LeafPos {
                node: _.nodes[i],
                entry: @as(usize, @intCast(_.entries[i])),
            };
        }

        /// Return the current leaf node (requires `size > 0`).
        pub fn leafNode(): Node {
            return _.nodes[_.size - 1];
        }

        /// Return the current leaf entry index (requires `size > 0`).
        pub fn leafEntry(): usize {
            return @as(usize, @intCast(_.entries[_.size - 1]));
        }

        /// Return `true` if the path points to the smallest entry in the tree.
        fn atFirstEntry(): bool {
            let i: usize = 0;
            while (i < _.size) {
                if (_.entries[i] != 0) {
                    return false;
                }
                i += 1;
            }
            return true;
        }

        /// Return a mutable pointer to the value at the current leaf position.
        pub fn valueMut(pool: *Pool): *V {
            const view = pool.atMut(_.leafNode()).unwrapLeafMut();
            return &view.vals[_.leafEntry()];
        }

        /// Insert `(key, value)` at the current position and return the new root `Node`.
        pub fn insert(*_, key: K, value: V, pool: *Pool): !Node {
            if (!_.tryLeafInsert(key, value, pool)) {
                try _.splitAndInsert(key, value, pool);
            }
            return _.nodes[0];
        }

        /// Try to insert `(key, value)` into the current leaf without splitting.
        fn tryLeafInsert(key: K, value: V, pool: *Pool): bool {
            const idx = _.leafEntry();
            std.debug.assert(idx > 0 or _.atFirstEntry());
            return pool.atMut(_.leafNode()).tryLeafInsert(idx, key, value);
        }

        /// Split the current leaf (and ancestors as needed) and insert `(key, value)`.
        fn splitAndInsert(*_, initial_key: K, value: V, pool: *Pool): !void {
            const orig_root = _.nodes[0];
            try pool.reserve(_.size + 1);

            let key = initial_key;
            let ins_node: Node? = null;
            let level: usize = _.size;
            while (level > 0) {
                level -= 1;
                let cur_node = _.nodes[level];
                let entry: usize = @as(usize, @intCast(_.entries[level]));
                let split = pool.atMut(cur_node).split(entry);
                const rhs_node = pool.allocNode(split.rhs_data) catch unreachable;

                const move_to_rhs = (entry > split.lhs_entries) or
                    (entry == split.lhs_entries and (split.lhs_entries > split.rhs_entries or ins_node != null));
                if (move_to_rhs) {
                    cur_node = rhs_node;
                    entry -= split.lhs_entries;
                    _.nodes[level] = cur_node;
                    _.entries[level] = @as(u8, @intCast(entry));
                }

                if (n := ins_node) {
                    const ok = pool.atMut(cur_node).tryInnerInsert(entry, key, n);
                    std.debug.assert(ok);
                    if (n.eql(_.nodes[level + 1])) {
                        _.entries[level] += 1;
                    }
                } else {
                    const ok = pool.atMut(cur_node).tryLeafInsert(entry, key, value);
                    std.debug.assert(ok);
                    if (entry == 0 and cur_node.eql(rhs_node)) {
                        split.crit_key = key;
                    }
                }

                key = split.crit_key;
                ins_node = rhs_node;
                if (level > 0) {
                    const pnode = pool.atMut(_.nodes[level - 1]);
                    const pentry = @as(usize, @intCast(_.entries[level - 1]));
                    if (pnode.tryInnerInsert(pentry, key, rhs_node)) {
                        if (cur_node.eql(rhs_node)) {
                            _.entries[level - 1] += 1;
                        }
                        return;
                    }
                }
            }

            // Root split: add a new root level above `orig_root` and `rhs_node`.
            const rhs_node = ins_node.?;
            const new_root = pool.allocNode(Data.inner(orig_root, key, rhs_node)) catch unreachable;
            const root_entry: u8 = if (_.nodes[0].eql(rhs_node)) 1 else 0;
            _.size += 1;
            sliceInsert(Node, _.nodes[0.._.size], 0, new_root);
            sliceInsert(u8, _.entries[0.._.size], 0, root_entry);
        }

        /// Remove the `(key, value)` pair at the current position, advance to the next entry,
        /// and return the new root `Node?` (`null` if the tree became empty).
        pub fn remove(*_, pool: *Pool): Node? {
            const e = _.leafEntry();
            const status = pool.atMut(_.leafNode()).leafRemove(e);
            if (status == Removed.Healthy) {
                if (e == 0) {
                    _.updateCritKey(pool);
                }
                return _.nodes[0];
            }
            return _.balanceNodes(status, pool);
        }

        /// Return the critical key for the current node at `level`, or `null` if leftmost.
        fn currentCritKey(level: usize, pool: *const Pool): K? {
            if (bl := _.leftSiblingBranchLevel(level)) {
                const view = NodeData(K, V, LEAF_CAP).unwrapInnerRef(pool.atRef(_.nodes[bl]));
                return view.keys[@as(usize, @intCast(_.entries[bl])) - 1];
            }
            return null;
        }

        /// Update the critical key in the ancestor inner node after removing entry 0 of the leaf.
        fn updateCritKey(*_, pool: *Pool) {
            if (crit_level := _.leftSiblingBranchLevel(_.size - 1)) {
                const crit_kidx = @as(usize, @intCast(_.entries[crit_level])) - 1;
                const crit_key = pool.atRef(_.leafNode()).leafCritKey();
                const crit_node = pool.atMut(_.nodes[crit_level]);
                std.debug.assert(crit_node.kind == NodeKind.Inner);
                std.debug.assert(crit_kidx < @as(usize, @intCast(crit_node.size)));
                crit_node.inner_keys[crit_kidx] = crit_key;
            }
        }

        /// Rebalance after an unhealthy leaf removal and prune any single-child root nodes.
        fn balanceNodes(*_, status: Removed, pool: *Pool): Node? {
            if (status != Removed.Empty and _.leafEntry() == 0) {
                _.updateCritKey(pool);
            }

            const leaf_level = _.size - 1;
            if (_.healLevel(status, leaf_level, pool)) {
                _.size = 0;
                return null;
            }

            // Prune root inner nodes that have shrunk to a single child (`size == 0`).
            let ns: usize = 0;
            while (true) {
                const nd = pool.atRef(_.nodes[ns]);
                if (nd.kind == NodeKind.Inner and nd.size == 0) {
                    ns += 1;
                    _.nodes[ns] = nd.inner_tree[0];
                } else {
                    break;
                }
            }

            if (ns > 0) {
                let l: usize = 0;
                while (l < ns) {
                    pool.freeNode(_.nodes[l]);
                    l += 1;
                }
                sliceShift(Node, _.nodes[0..], ns);
                sliceShift(u8, _.entries[0..], ns);
                if (_.size > 0) {
                    _.size -= ns;
                }
            }

            return _.nodes[0];
        }

        /// Heal a node at `level` given its `Removed` status. Returns `true` if the tree became empty.
        fn healLevel(*_, status: Removed, level: usize, pool: *Pool): bool {
            if (status == Removed.Healthy) {
                return false;
            } else if (status == Removed.Rightmost) {
                std.debug.assert(@as(usize, @intCast(_.entries[level])) == pool.atRef(_.nodes[level]).entries());
                * = _.nextNode(level, pool);
                return false;
            } else if (status == Removed.Underflow) {
                _.underflowedNode(level, pool);
                return false;
            } else {
                return _.emptyNode(level, pool);
            }
        }

        /// Balance an underflowed node at `level` with its right sibling, if one exists.
        fn underflowedNode(*_, level: usize, pool: *Pool) {
            if (sib := _.rightSibling(level, pool)) {
                let rhs_copy = pool.at(sib.node);
                const bal_res = pool.atMut(_.nodes[level]).balance(sib.crit_key, &rhs_copy);
                pool.set(sib.node, rhs_copy);

                let new_ck: K? = null;
                let became_empty = false;
                if (k := bal_res) {
                    new_ck = k;
                    became_empty = false;
                } else {
                    new_ck = _.currentCritKey(level, pool);
                    became_empty = true;
                }

                if (ck := new_ck) {
                    _.updateRightCritKey(level, ck, pool);
                }
                if (became_empty) {
                    const empty_tree = _.emptyNode(level, pool);
                    std.debug.assert(!empty_tree);
                }
                std.debug.assert(@as(usize, @intCast(_.entries[level])) < pool.atRef(_.nodes[level]).entries());
            } else if (@as(usize, @intCast(_.entries[level])) >= pool.atRef(_.nodes[level]).entries()) {
                _.size = 0;
            }
        }

        /// Free an empty node at `level` and remove it from its parent. Returns `true` if tree is empty.
        fn emptyNode(*_, level: usize, pool: *Pool): bool {
            pool.freeNode(_.nodes[level]);
            if (level == 0) {
                return true;
            }
            const rhs_opt = _.rightSibling(level, pool);
            const pl = level - 1;
            const pe = @as(usize, @intCast(_.entries[pl]));
            const status = pool.atMut(_.nodes[pl]).innerRemove(pe);
            * = _.healLevel(status, pl, pool);

            if (sib := rhs_opt) {
                _.nodes[level] = sib.node;
            } else {
                _.size = 0;
            }
            return false;
        }

        /// Deepest ancestor level `< level` where we can step right to a sibling sub-tree.
        fn rightSiblingBranchLevel(level: usize, pool: *const Pool): usize? {
            let l = level;
            while (l > 0) {
                l -= 1;
                const nd = pool.atRef(_.nodes[l]);
                std.debug.assert(nd.kind == NodeKind.Inner);
                if (_.entries[l] < nd.size) {
                    return l;
                }
            }
            return null;
        }

        /// Deepest ancestor level `< level` where we can step left to a sibling sub-tree.
        fn leftSiblingBranchLevel(level: usize): usize? {
            let l = level;
            while (l > 0) {
                l -= 1;
                if (_.entries[l] != 0) {
                    return l;
                }
            }
            return null;
        }

        /// Find the right sibling node of `nodes[level]` and the critical key separating them.
        fn rightSibling(level: usize, pool: *const Pool): Sibling? {
            if (bl := _.rightSiblingBranchLevel(level, pool)) {
                const be = @as(usize, @intCast(_.entries[bl]));
                const bview = NodeData(K, V, LEAF_CAP).unwrapInnerRef(pool.atRef(_.nodes[bl]));
                const crit_key = bview.keys[be];
                let cur = bview.tree[be + 1];
                let l: usize = bl + 1;
                while (l < level) {
                    cur = NodeData(K, V, LEAF_CAP).unwrapInnerRef(pool.atRef(cur)).tree[0];
                    l += 1;
                }
                return Sibling {
                    crit_key: crit_key,
                    node: cur,
                };
            }
            return null;
        }

        /// Update the critical key separating `nodes[level]` from its right sibling.
        fn updateRightCritKey(level: usize, crit_key: K, pool: *Pool) {
            const bl = _.rightSiblingBranchLevel(level, pool).?;
            const nd = pool.atMut(_.nodes[bl]);
            std.debug.assert(nd.kind == NodeKind.Inner);
            nd.inner_keys[@as(usize, @intCast(_.entries[bl]))] = crit_key;
        }

        /// Normalize the path so it either points at a valid entry or `size == 0` (off-the-end).
        pub fn normalize(*_, pool: *const Pool) {
            if (lp := _.leafPos()) {
                if (lp.entry >= pool.atRef(lp.node).entries()) {
                    const leaf_level = _.size - 1;
                    * = _.nextNode(leaf_level, pool);
                }
            }
        }
    };
}
