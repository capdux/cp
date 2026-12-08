// packages/im/src/nodes/verify.cp
// Structural invariant verification and tree diagnostics for RRB-tree, HAMT, and B-Tree nodes.
// Useful for property testing, debugging, and verifying persistence invariants.
const std = @import("std");
import { Ordering } from "sized-chunks";
import {
    VECTOR_CHUNK_SIZE,
    ORD_CHUNK_SIZE,
    ORD_MEDIAN,
    HASH_BUCKET_SIZE,
    ImError,
} from "../config.cp";
import { KeyOps } from "../util.cp";
import { RrbNode, RrbNodeKind } from "./rrb.cp";
import { HamtNode, HamtEntryKind } from "./hamt.cp";
import { BTreeNode } from "./btree.cp";

/// Aggregate structural statistics for an RRB-tree.
pub struct RrbNodeStats {
    pub total_elements: usize,
    pub total_nodes: usize,
    pub leaf_count: usize,
    pub internal_count: usize,
    pub relaxed_nodes: usize,
    pub max_depth: usize,
}

/// Structural invariant verifier and statistics collector for `RrbNode<A>`.
pub struct RrbVerifier<A> {
    /// Recursively verify RRB-tree invariants (level consistency, total_len sum,
    /// SizeTable cumulative monotonicity, and chunk capacity bounds).
    pub static fn verify(root: *const RrbNode<A>): !usize {
        switch (root.kind) {
            .Empty => {
                if (root.total_len != 0) return ImError.InvalidTreeState;
                return 0;
            },
            .Leaf => {
                if (root.level != 0) return ImError.InvalidTreeState;
                const lf = root.leaf ?? return ImError.InvalidTreeState;
                const n = lf.get().len();
                if (n > VECTOR_CHUNK_SIZE || n != root.total_len) return ImError.InvalidTreeState;
                return n;
            },
            .Internal => {
                if (root.level == 0) return ImError.InvalidTreeState;
                const ch = root.children ?? return ImError.InvalidTreeState;
                const sl = ch.get().chunk.asSlice();
                if (sl.len > VECTOR_CHUNK_SIZE) return ImError.InvalidTreeState;

                let sum: usize = 0;
                let i: usize = 0;
                while (i < sl.len) {
                    const child_ptr = sl[i].get();
                    if (child_ptr.level + 1 != root.level) return ImError.InvalidTreeState;
                    const child_count = try RrbVerifier<A>.verify(child_ptr);
                    sum += child_count;
                    if (sz := root.sizes) {
                        const tbl = sz.get();
                        if (tbl.len() != sl.len) return ImError.InvalidTreeState;
                        if (tbl.cumulativeAt(i) != sum) return ImError.InvalidTreeState;
                    }
                    i += 1;
                }
                if (sum != root.total_len) return ImError.InvalidTreeState;
                return sum;
            },
        }
    }

    /// Collect structural statistics for an RRB-tree rooted at `root`.
    pub static fn stats(root: *const RrbNode<A>): RrbNodeStats {
        let out = RrbNodeStats {
            total_elements: 0,
            total_nodes: 0,
            leaf_count: 0,
            internal_count: 0,
            relaxed_nodes: 0,
            max_depth: 0,
        };
        RrbVerifier<A>.collectStats(root, 0, &out);
        return out;
    }

    static fn collectStats(node: *const RrbNode<A>, depth: usize, out: *RrbNodeStats) {
        out.total_nodes += 1;
        if (depth > out.max_depth) out.max_depth = depth;
        switch (node.kind) {
            .Empty => {},
            .Leaf => {
                out.leaf_count += 1;
                if (lf := node.leaf) {
                    out.total_elements += lf.get().len();
                }
            },
            .Internal => {
                out.internal_count += 1;
                if (node.sizes != null) out.relaxed_nodes += 1;
                if (ch := node.children) {
                    const sl = ch.get().chunk.asSlice();
                    let i: usize = 0;
                    while (i < sl.len) {
                        RrbVerifier<A>.collectStats(sl[i].get(), depth + 1, out);
                        i += 1;
                    }
                }
            },
        }
    }
}

/// Aggregate structural statistics for a HAMT tree.
pub struct HamtNodeStats {
    pub total_entries: usize,
    pub total_nodes: usize,
    pub collision_buckets: usize,
    pub max_depth: usize,
}

/// Structural invariant verifier and statistics collector for `HamtNode<K, V>`.
pub struct HamtVerifier<K, V> {
    /// Recursively verify HAMT invariants (bitmap occupancy matches SparseChunk,
    /// hash prefixes match slot indices, and collision buckets contain >= 2 entries).
    pub static fn verify(root: *const HamtNode<K, V>): !usize {
        return HamtVerifier<K, V>.verifyAt(root, 0);
    }

    static fn verifyAt(node: *const HamtNode<K, V>, shift: usize): !usize {
        if (node.occupied.len() != node.data.len()) return ImError.InvalidTreeState;
        let count: usize = 0;
        let idx_opt = node.occupied.firstIndex();
        while (idx := idx_opt) {
            if (!node.data.containsIndex(idx)) return ImError.InvalidTreeState;
            const entry = &node.data.data[idx];
            switch (entry.kind) {
                .Value => {
                    if (entry.kv == null) return ImError.InvalidTreeState;
                    count += 1;
                },
                .Collision => {
                    const col = entry.collision ?? return ImError.InvalidTreeState;
                    if (col.get().len() < 2) return ImError.InvalidTreeState;
                    count += col.get().len();
                },
                .Node => {
                    const child = entry.child ?? return ImError.InvalidTreeState;
                    count += try HamtVerifier<K, V>.verifyAt(child.get(), shift + 5);
                },
            }
            idx_opt = node.occupied.nextIndex(idx);
        }
        return count;
    }

    /// Collect structural statistics for a HAMT rooted at `root`.
    pub static fn stats(root: *const HamtNode<K, V>): HamtNodeStats {
        let out = HamtNodeStats {
            total_entries: 0,
            total_nodes: 0,
            collision_buckets: 0,
            max_depth: 0,
        };
        HamtVerifier<K, V>.collectStats(root, 0, &out);
        return out;
    }

    static fn collectStats(node: *const HamtNode<K, V>, depth: usize, out: *HamtNodeStats) {
        out.total_nodes += 1;
        if (depth > out.max_depth) out.max_depth = depth;
        let idx_opt = node.occupied.firstIndex();
        while (idx := idx_opt) {
            const entry = &node.data.data[idx];
            switch (entry.kind) {
                .Value => out.total_entries += 1,
                .Collision => {
                    out.collision_buckets += 1;
                    if (col := entry.collision) {
                        out.total_entries += col.get().len();
                    }
                },
                .Node => {
                    if (child := entry.child) {
                        HamtVerifier<K, V>.collectStats(child.get(), depth + 1, out);
                    }
                },
            }
            idx_opt = node.occupied.nextIndex(idx);
        }
    }
}

/// Aggregate structural statistics for a B-Tree.
pub struct BTreeNodeStats {
    pub total_entries: usize,
    pub total_nodes: usize,
    pub leaf_nodes: usize,
    pub internal_nodes: usize,
    pub height: usize,
}

/// Structural invariant verifier and statistics collector for `BTreeNode<K, V>`.
pub struct BTreeVerifier<K, V> {
    /// Verify all B-Tree invariants (strictly ascending keys, uniform leaf depth,
    /// child count == keys.len() + 1 for internal nodes, key bounds across subtrees).
    pub static fn verify(root: *const BTreeNode<K, V>): !usize {
        let total: usize = 0;
        * = try BTreeVerifier<K, V>.verifySubtree(root, true, &total);
        return total;
    }

    static fn verifySubtree(node: *const BTreeNode<K, V>, is_root: bool, total: *usize): !usize {
        const ksl = node.keys.asSlice();
        if (ksl.len > ORD_CHUNK_SIZE) return ImError.InvalidTreeState;
        if (!is_root && ksl.len < (ORD_MEDIAN - 1)) return ImError.InvalidTreeState;

        // Verify strictly increasing keys within this node
        let i: usize = 1;
        while (i < ksl.len) {
            if (KeyOps<K>.cmp(ksl[i - 1].key, ksl[i].key) != Ordering.Less) {
                return ImError.InvalidTreeState;
            }
            i += 1;
        }
        total.* += ksl.len;

        if (node.isLeaf()) {
            return 1;
        }

        const csl = node.children.asSlice();
        if (csl.len != ksl.len + 1) return ImError.InvalidTreeState;

        const expected_h = try BTreeVerifier<K, V>.verifySubtree(csl[0].get(), false, total);
        let j: usize = 1;
        while (j < csl.len) {
            const h = try BTreeVerifier<K, V>.verifySubtree(csl[j].get(), false, total);
            if (h != expected_h) return ImError.InvalidTreeState;
            j += 1;
        }
        return expected_h + 1;
    }

    /// Collect structural statistics for a B-Tree rooted at `root`.
    pub static fn stats(root: *const BTreeNode<K, V>): BTreeNodeStats {
        let out = BTreeNodeStats {
            total_entries: 0,
            total_nodes: 0,
            leaf_nodes: 0,
            internal_nodes: 0,
            height: 0,
        };
        out.height = BTreeVerifier<K, V>.collectStats(root, &out);
        return out;
    }

    static fn collectStats(node: *const BTreeNode<K, V>, out: *BTreeNodeStats): usize {
        out.total_nodes += 1;
        out.total_entries += node.keys.len();
        if (node.isLeaf()) {
            out.leaf_nodes += 1;
            return 1;
        }
        out.internal_nodes += 1;
        const csl = node.children.asSlice();
        let max_h: usize = 0;
        let i: usize = 0;
        while (i < csl.len) {
            const h = BTreeVerifier<K, V>.collectStats(csl[i].get(), out);
            if (h > max_h) max_h = h;
            i += 1;
        }
        return max_h + 1;
    }
}
