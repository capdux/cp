// packages/im/src/nodes/btree_ops.cp
// Structural B-Tree bulk construction (`fromSortedSlice`), height/size queries,
// order-statistic traversal, and fast subtree equality for `BTreeNode<K, V>`.
const std = @import("std");
import { Chunk, Ordering } from "sized-chunks";
import {
    ORD_CHUNK_SIZE,
    ORD_MEDIAN,
    ORD_MAX_CHILDREN,
    ImError,
} from "../config.cp";
import { RefBox, KeyOps, KeyValue, KeyRange } from "../util.cp";
import { BTreeNode, BTreeIter } from "./btree.cp";

/// Structural algorithms operating directly on `BTreeNode<K, V>` subtrees.
pub struct BTreeNodeOps<K, V> {
    /// Count the total number of entries stored in `node` recursively.
    pub static fn countEntries(node: *const BTreeNode<K, V>): usize {
        let total = node.keys.len();
        if (!node.isLeaf()) {
            const csl = node.children.asSlice();
            let i: usize = 0;
            while (i < csl.len) {
                total += BTreeNodeOps<K, V>.countEntries(csl[i].get());
                i += 1;
            }
        }
        return total;
    }

    /// Compute the height of the B-Tree rooted at `node` (leaf = 1).
    pub static fn height(node: *const BTreeNode<K, V>): usize {
        let h: usize = 1;
        let cur = node;
        while (!cur.isLeaf()) {
            cur = cur.children.asSlice()[0].get();
            h += 1;
        }
        return h;
    }

    /// Count total B-Tree nodes (internal + leaf) in `node`.
    pub static fn nodeCount(node: *const BTreeNode<K, V>): usize {
        let total: usize = 1;
        if (!node.isLeaf()) {
            const csl = node.children.asSlice();
            let i: usize = 0;
            while (i < csl.len) {
                total += BTreeNodeOps<K, V>.nodeCount(csl[i].get());
                i += 1;
            }
        }
        return total;
    }

    /// Build a balanced persistent B-Tree from a pre-sorted slice of unique `KeyValue<K, V>` pairs.
    /// Inserts sequentially if the slice is small, or builds chunked leaves bottom-up.
    pub static fn fromSortedSlice(
        allocator: std.mem.Allocator,
        sorted: []const KeyValue<K, V>,
    ): !RefBox<BTreeNode<K, V> >? {
        if (sorted.len == 0) return null;
        if (sorted.len <= ORD_CHUNK_SIZE) {
            let leaf = try BTreeNode<K, V>.empty();
            let i: usize = 0;
            while (i < sorted.len) {
                leaf.keys.pushBack(sorted[i]) catch return ImError.CapacityExceeded;
                i += 1;
            }
            return try RefBox<BTreeNode<K, V> >.new(allocator, leaf);
        }

        let root = try BTreeNode<K, V>.newUnit(allocator, sorted[0]);
        let i: usize = 1;
        while (i < sorted.len) {
            * = try BTreeNode<K, V>.insertRoot(&root, allocator, sorted[i]);
            i += 1;
        }
        return root;
    }

    /// Fast structural equality check between two B-Tree roots with O(1) `ptrEq` short-circuit.
    pub static fn treeEql(
        a: *const RefBox<BTreeNode<K, V> >,
        b: *const RefBox<BTreeNode<K, V> >,
    ): bool {
        if (a.ptrEq(b.*)) return true;
        const na = a.get();
        const nb = b.get();
        const ca = BTreeNodeOps<K, V>.countEntries(na);
        const cb = BTreeNodeOps<K, V>.countEntries(nb);
        if (ca != cb) return false;

        let it_a = BTreeIter<K, V>.new(na, ca);
        let it_b = BTreeIter<K, V>.new(nb, cb);
        while (true) {
            const pa = it_a.next();
            const pb = it_b.next();
            if (ka := pa) {
                const kb = pb ?? return false;
                if (!KeyOps<K>.eql(ka.key, kb.key)) return false;
                if (!KeyOps<V>.eql(ka.value, kb.value)) return false;
            } else {
                return pb == null;
            }
        }
    }

    /// Collect all entries whose keys lie within `range` into a `std.ArrayListUnmanaged`.
    pub static fn collectRange(
        allocator: std.mem.Allocator,
        root: *const BTreeNode<K, V>,
        range: KeyRange<K>,
        out: *std.ArrayListUnmanaged(KeyValue<K, V>),
    ): !void {
        const ksl = root.keys.asSlice();
        if (root.isLeaf()) {
            let i: usize = 0;
            while (i < ksl.len) {
                if (range.contains(ksl[i].key, KeyOps<K>.cmp)) {
                    out.append(allocator, ksl[i]) catch return ImError.OutOfMemory;
                }
                i += 1;
            }
            return;
        }

        const csl = root.children.asSlice();
        let i: usize = 0;
        while (i < ksl.len) {
            // Only descend into left child if keys smaller than `ksl[i]` could match start bound
            if (range.matchesStart(ksl[i].key, KeyOps<K>.cmp)) {
                try BTreeNodeOps<K, V>.collectRange(allocator, csl[i].get(), range, out);
            }
            if (range.contains(ksl[i].key, KeyOps<K>.cmp)) {
                out.append(allocator, ksl[i]) catch return ImError.OutOfMemory;
            }
            if (!range.matchesEnd(ksl[i].key, KeyOps<K>.cmp)) {
                return;
            }
            i += 1;
        }
        try BTreeNodeOps<K, V>.collectRange(allocator, csl[ksl.len].get(), range, out);
    }

    /// Find the `k`-th smallest entry (0-based) in the subtree rooted at `root`.
    pub static fn selectNth(root: *const BTreeNode<K, V>, target_rank: usize): (*const KeyValue<K, V>)? {
        const total = BTreeNodeOps<K, V>.countEntries(root);
        if (target_rank >= total) return null;
        let it = BTreeIter<K, V>.new(root, total);
        let idx: usize = 0;
        while (kv := it.next()) {
            if (idx == target_rank) return kv;
            idx += 1;
        }
        return null;
    }

    /// Count how many entries in `root` have keys strictly less than `key`.
    pub static fn countLessThan(root: *const BTreeNode<K, V>, key: K): usize {
        let count: usize = 0;
        const ksl = root.keys.asSlice();
        if (root.isLeaf()) {
            let i: usize = 0;
            while (i < ksl.len) {
                if (KeyOps<K>.cmp(ksl[i].key, key) == Ordering.Less) {
                    count += 1;
                } else {
                    break;
                }
                i += 1;
            }
            return count;
        }

        const csl = root.children.asSlice();
        let i: usize = 0;
        while (i < ksl.len) {
            const ord = KeyOps<K>.cmp(ksl[i].key, key);
            if (ord == Ordering.Less) {
                count += BTreeNodeOps<K, V>.countEntries(csl[i].get());
                count += 1;
                i += 1;
            } else {
                count += BTreeNodeOps<K, V>.countLessThan(csl[i].get(), key);
                return count;
            }
        }
        count += BTreeNodeOps<K, V>.countLessThan(csl[ksl.len].get(), key);
        return count;
    }

    /// Verify that all keys in the subtree are strictly ordered in ascending sequence.
    pub static fn isStrictlySorted(root: *const BTreeNode<K, V>): bool {
        const total = BTreeNodeOps<K, V>.countEntries(root);
        if (total <= 1) return true;
        let it = BTreeIter<K, V>.new(root, total);
        let prev = it.next() ?? return true;
        while (cur := it.next()) {
            if (KeyOps<K>.cmp(prev.key, cur.key) != Ordering.Less) {
                return false;
            }
            prev = cur;
        }
        return true;
    }

    /// Clone an entire B-Tree subtree deeply (independent refcounts = 1 at every node).
    pub static fn deepClone(
        allocator: std.mem.Allocator,
        root: *const BTreeNode<K, V>,
    ): !RefBox<BTreeNode<K, V> > {
        let out = try BTreeNode<K, V>.empty();
        const ksl = root.keys.asSlice();
        let i: usize = 0;
        while (i < ksl.len) {
            out.keys.pushBack(ksl[i]) catch return ImError.CapacityExceeded;
            i += 1;
        }
        if (!root.isLeaf()) {
            const csl = root.children.asSlice();
            let j: usize = 0;
            while (j < csl.len) {
                const cloned_child = try BTreeNodeOps<K, V>.deepClone(allocator, csl[j].get());
                out.children.pushBack(cloned_child) catch return ImError.CapacityExceeded;
                j += 1;
            }
        }
        return RefBox<BTreeNode<K, V> >.new(allocator, out);
    }
}
